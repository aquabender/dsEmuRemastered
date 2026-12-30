#include "GameFonts.h"

#include <algorithm>
#include <chrono>
#include <map>
#include <string>
#include <string.h>

namespace Twinleaf
{

namespace
{
// Far above what a game needs, and low enough that a damaged file cannot fill the memory.
constexpr size_t MostUnpacked = 64 * 1024 * 1024;
constexpr size_t MostPixels = 16 * 1024 * 1024;
/// Archives can be in archives, and in a damaged file all of them can be the same one.
constexpr size_t MostPieces = 1024 * 1024;
constexpr size_t MostBlocks = 1024, MostNumbers = 256 * 1024;
constexpr size_t MostFonts = 32;
constexpr int DeepestPiece = 4;
}

bool FontReader::Bytes::Starts(const char* name) const
{
    return Size >= 4 && !memcmp(Data, name, 4);
}

FontReader::Bytes FontReader::Bytes::Part(size_t at, size_t length) const
{
    return at <= Size && length <= Size - at ? Bytes{Data + at, length} : Bytes();
}

FontReader::FontReader(const u8* rom, size_t size) : Rom{rom, size}, PiecesLeft(MostPieces), UnpackLeft(MostUnpacked), PixelsLeft(MostPixels) {}

FontReader::~FontReader() = default;

bool FontReader::Continue(int microseconds)
{
    const auto until = std::chrono::steady_clock::now() + std::chrono::microseconds(microseconds);
    if (!Listed)
    {
        Listed = true;
        ListFiles();
    }
    while (!Pieces.empty())
    {
        // Looking at the clock costs more than looking at most files.
        for (int i = 0; i < 64 && !Pieces.empty(); i++)
        {
            const Piece piece = std::move(Pieces.back());
            Pieces.pop_back();
            Look(piece);
            if (piece.Owner) break;
        }
        if (std::chrono::steady_clock::now() >= until) break;
    }
    return Pieces.empty();
}

void FontReader::ListFiles()
{
    // Where the header of a DS game has the names of the files and the places of the files.
    const Bytes names = Rom.Part(Rom.U32(0x40), Rom.U32(0x44)), files = Rom.Part(Rom.U32(0x48), Rom.U32(0x4C));
    const size_t count = std::min<size_t>(files.Size / 8, 0xF000);
    Pieces.reserve(count);
    // The last piece is looked at first.
    for (size_t i = count; i-- > 0;)
    {
        const u32 start = files.U32(i * 8), end = files.U32(i * 8 + 4);
        if (end > start) Pieces.push_back({Rom.Part(start, end - start), nullptr, 0});
    }
    ListPlainFonts(names, files);
}

/// Three files side by side: one with the size of the font, one with the widths of the letters and one with the pictures.
void FontReader::ListPlainFonts(Bytes names, Bytes files)
{
    static const std::string endings[] = {"_head.bin", "_attr.bin", "_img.bin"};
    const size_t folders = std::min<u32>(names.U16(6), 0x1000);
    // In a damaged list, many folders could share the same long list of names.
    size_t left = names.Size;
    for (size_t folder = 0; folder < folders; folder++)
    {
        std::map<std::string, std::vector<Bytes>> found;
        size_t at = names.U32(folder * 8);
        u32 file = names.U16(folder * 8 + 4);
        while (at < names.Size && left > 0)
        {
            left--;
            const u32 kind = names.U8(at++);
            if (kind == 0) break;
            const size_t length = kind & 0x7F;
            const Bytes name = names.Part(at, length);
            at += length;
            // Folders have their number after the name.
            if (kind & 0x80) { at += 2; continue; }
            const u32 number = file++;
            for (int i = 0; i < 3; i++)
            {
                const std::string& ending = endings[i];
                if (name.Size <= ending.size() || memcmp(name.Data + name.Size - ending.size(), ending.data(), ending.size()) != 0) continue;
                const u32 start = files.U32(size_t(number) * 8), end = files.U32(size_t(number) * 8 + 4);
                if (end <= start) continue;
                auto& parts = found[std::string(reinterpret_cast<const char*>(name.Data), name.Size - ending.size())];
                parts.resize(3);
                parts[i] = Rom.Part(start, end - start);
            }
        }
        for (const auto& [name, parts] : found) ReadPlainFont(parts[0], parts[1], parts[2]);
    }
}

void FontReader::Look(const Piece& piece)
{
    if (!PiecesLeft) return Pieces.clear();
    PiecesLeft--;
    if (piece.Content.Starts("RTFN")) return ReadNitroFont(piece.Content);
    if (piece.Depth >= DeepestPiece) return;
    if (piece.Content.Starts("NARC")) return OpenArchive(piece);

    // Most packed files are no fonts. The first letters are enough to tell.
    const Bytes packed = WithoutLabel(piece.Content);
    const size_t size = UnpackedSize(packed);
    if (size < 16 || size > UnpackLeft) return;
    const std::vector<u8> start = Unpack(packed, 4);
    if (start.size() < 4 || (memcmp(start.data(), "RTFN", 4) != 0 && memcmp(start.data(), "NARC", 4) != 0)) return;
    UnpackLeft -= size;
    const auto whole = std::make_shared<std::vector<u8>>(Unpack(packed, size));
    if (whole->size() == size) Look({{whole->data(), whole->size()}, whole, piece.Depth + 1});
}

void FontReader::OpenArchive(const Piece& archive)
{
    const Bytes& all = archive.Content;
    const size_t table = all.U16(12);
    if (!all.From(table).Starts("BTAF")) return;
    const size_t count = all.U16(table + 8);
    const size_t names = table + all.U32(table + 4);
    const size_t content = names + all.U32(names + 4) + 8;
    for (size_t i = count; i-- > 0;)
    {
        const u32 start = all.U32(table + 12 + i * 8), end = all.U32(table + 16 + i * 8);
        if (end > start) Pieces.push_back({all.Part(content + start, end - start), archive.Owner, archive.Depth + 1});
    }
}

void FontReader::ReadNitroFont(Bytes file)
{
    Bytes facts, letters;
    std::vector<Bytes> maps;
    size_t at = file.U16(12);
    for (size_t i = 0; i < MostBlocks; i++)
    {
        const Bytes block = file.From(at);
        const size_t size = std::min<size_t>(block.U32(4), block.Size);
        if (size < 16) break;
        if (block.Starts("FNIF")) facts = block.Part(0, size);
        else if (block.Starts("PLGC") && !letters.Size) letters = block.Part(0, size);
        else if (block.Starts("PAMC")) maps.push_back(block.Part(0, size));
        at += size;
    }
    // Letters that are stored lying on their side are left out.
    const size_t cellBytes = letters.U16(10);
    if (!cellBytes || (letters.U8(15) & 3) != 0) return;
    GameFont font;
    font.Width = int(letters.U8(8)), font.Height = int(letters.U8(9));
    font.Count = int(std::min<size_t>((letters.Size - 16) / cellBytes, 0xFFFF));
    font.Numbers = GameFont::Encoding(facts.U8(15) & 3);
    font.Characters = ReadCharacters(maps, font.Count);
    Add(std::move(font), int(letters.U8(14)), cellBytes, letters.From(16));
}

/// The maps say in one of three ways which characters have which cells: all in a row, one by one, or as pairs.
std::vector<u16> FontReader::ReadCharacters(const std::vector<Bytes>& maps, int count)
{
    std::vector<u16> characters(count);
    size_t left = MostNumbers;
    const auto add = [&](u32 character, u32 cell) {
        // Where several characters share a cell, the first one stands for it.
        if (cell < characters.size() && !characters[cell]) characters[cell] = u16(character);
    };
    for (const Bytes& map : maps)
    {
        const u32 first = map.U16(8), last = map.U16(10), kind = map.U16(12);
        const size_t entries = kind == 2 ? map.U16(20) : last >= first ? last - first + 1 : 0;
        for (size_t i = 0; i < entries && left > 0; i++, left--)
            if (kind == 0) add(first + u32(i), map.U16(20) + u32(i));
            else if (kind == 1 && 22 + i * 2 <= map.Size) add(first + u32(i), map.U16(20 + i * 2));
            else if (kind == 2 && 26 + i * 4 <= map.Size) add(map.U16(22 + i * 4), map.U16(24 + i * 4));
    }
    return characters;
}

void FontReader::ReadPlainFont(Bytes head, Bytes widths, Bytes pictures)
{
    std::vector<u8> open[3];
    Bytes* const parts[3] = {&head, &widths, &pictures};
    for (int i = 0; i < 3; i++)
    {
        const Bytes packed = WithoutLabel(*parts[i]);
        if (packed.Data == parts[i]->Data) continue;
        const size_t size = UnpackedSize(packed);
        if (!size || size > 1024 * 1024) return;
        open[i] = Unpack(packed, size);
        *parts[i] = {open[i].data(), open[i].size()};
    }
    GameFont font;
    font.Count = int(head.U16(0)), font.Width = int(head.U16(4)), font.Height = int(head.U16(6));
    if (head.Size != 8 || head.U16(2) != 0 || font.Width % 8 != 0) return;
    const size_t cellBytes = size_t(font.Width) / 8 * font.Height;
    if (widths.Size != size_t(font.Count) * 4 || pictures.Size != cellBytes * font.Count) return;
    font.Numbers = GameFont::Windows1252;
    for (int i = 0; i < font.Count; i++) font.Characters.push_back(u16(widths.U16(size_t(i) * 4)));
    Add(std::move(font), 1, cellBytes, pictures);
}

/// The first pixel of a cell is in the highest bits of its first byte. Lines follow each other without a gap.
void FontReader::Add(GameFont font, int bits, size_t cellBytes, Bytes pictures)
{
    const auto fits = [](int side) { return side >= 3 && side <= GameFont::MaxSide; };
    const size_t pixels = size_t(font.Width) * font.Height, all = pixels * font.Count;
    if (!fits(font.Width) || !fits(font.Height) || bits < 1 || bits > 8) return;
    if ((pixels * bits + 7) / 8 > cellBytes || cellBytes * font.Count > pictures.Size) return;
    if (font.Count < 8 || all > PixelsLeft || Fonts.size() >= MostFonts) return;

    font.Shades.resize(all);
    u8* out = font.Shades.data();
    for (int cell = 0; cell < font.Count; cell++)
    {
        const u8* in = pictures.Data + cellBytes * cell;
        u32 held = 0;
        int ready = 0;
        for (size_t i = 0; i < pixels; i++)
        {
            while (ready < bits) held = held << 8 | *in++, ready += 8;
            ready -= bits;
            *out++ = u8(held >> ready & ((1u << bits) - 1));
        }
    }
    for (const GameFont& other : Fonts)
        if (other.Width == font.Width && other.Height == font.Height && other.Shades == font.Shades) return;
    PixelsLeft -= all;
    Fonts.push_back(std::move(font));
}

/// Some games write what kind of packing it is before the packed bytes.
FontReader::Bytes FontReader::WithoutLabel(Bytes file)
{
    return file.Starts("LZ77") ? file.From(4) : file;
}

size_t FontReader::UnpackedSize(Bytes packed)
{
    const u32 kind = packed.U8(0);
    return kind == 0x10 || kind == 0x11 ? packed.U32(0) >> 8 : 0;
}

/// The two kinds of packing that the DS and its tools know as LZ77. Stops after `most` bytes, or at the first mistake.
std::vector<u8> FontReader::Unpack(Bytes packed, size_t most)
{
    const bool longer = packed.U8(0) == 0x11;
    const size_t size = std::min(UnpackedSize(packed), most);
    std::vector<u8> out;
    out.reserve(size);
    size_t at = 4;
    while (out.size() < size && at < packed.Size)
    {
        const u32 kinds = packed.U8(at++);
        for (u32 bit = 0x80; bit && out.size() < size; bit >>= 1)
        {
            if (at >= packed.Size) return out;
            if (!(kinds & bit))
            {
                out.push_back(packed.Data[at++]);
                continue;
            }
            // A piece that was there before: how long it is, and how far back.
            const u32 first = packed.U8(at++);
            size_t length = (first >> 4) + (longer ? 1 : 3);
            u32 low = first;
            if (longer && first >> 4 == 0)
            {
                low = packed.U8(at++);
                length = ((first & 0xF) << 4 | low >> 4) + 0x11;
            }
            else if (longer && first >> 4 == 1)
            {
                const u32 middle = packed.U8(at++);
                low = packed.U8(at++);
                length = ((first & 0xF) << 12 | middle << 4 | low >> 4) + 0x111;
            }
            const size_t back = ((low & 0xF) << 8 | packed.U8(at++)) + 1;
            if (back > out.size()) return out;
            for (length = std::min(length, size - out.size()); length; length--) out.push_back(out[out.size() - back]);
        }
    }
    return out;
}

}

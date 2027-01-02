// Checks how the app reads the fonts of a game, sorts them out and draws them again. Run it with test_letters.py.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <functional>
#include <iterator>
#include <numeric>
#include <random>
#include <set>
#include <stdio.h>
#include <string.h>
#include <string>
#include <sys/mman.h>
#include <tuple>
#include <unistd.h>

#include "GameFonts.h"
#include "GameLetters.h"
#include "GlyphFinder.h"
#include "LetterPen.h"
#include "SoftPen.h"
#include "TypefacePen.h"

using namespace Twinleaf;

namespace
{
int failures = 0;

#define CHECK(condition, ...) \
    do { if (!(condition)) { failures++; printf("FAILED line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

std::vector<u8> Load(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

double Now()
{
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

/// A copy of a file that ends where the memory of the process ends, so that reading one byte too far is a crash.
class Fenced
{
public:
    explicit Fenced(size_t most)
    {
        const size_t page = size_t(sysconf(_SC_PAGESIZE));
        Room = (most + page - 1) / page * page;
        Start = static_cast<u8*>(mmap(nullptr, Room + page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0));
        mprotect(Start + Room, page, PROT_NONE);
    }
    u8* Put(const u8* data, size_t size)
    {
        u8* at = Start + Room - size;
        memcpy(at, data, size);
        return at;
    }

private:
    u8* Start;
    size_t Room;
};

std::vector<GameFont> ReadAll(const u8* rom, size_t size, int slice = 1000000)
{
    FontReader reader(rom, size);
    while (!reader.Continue(slice)) {}
    return std::move(reader.Fonts);
}

/// The fonts that the script wrote down beside the game file.
std::vector<GameFont> Expected(const std::vector<u8>& data)
{
    std::vector<GameFont> fonts;
    size_t at = 0;
    const auto number = [&] { u32 value; memcpy(&value, &data[at], 4); at += 4; return int(value); };
    const int count = number();
    for (int i = 0; i < count; i++)
    {
        GameFont font;
        font.Width = number(), font.Height = number(), font.Count = number();
        for (int cell = 0; cell < font.Count; cell++, at += 2) font.Characters.push_back(u16(data[at] | data[at + 1] << 8));
        const size_t size = size_t(font.Width) * font.Height * font.Count;
        font.Shades.assign(data.begin() + ptrdiff_t(at), data.begin() + ptrdiff_t(at + size));
        at += size;
        fonts.push_back(std::move(font));
    }
    return fonts;
}

bool Same(const GameFont& a, const GameFont& b)
{
    return a.Width == b.Width && a.Height == b.Height && a.Count == b.Count && a.Shades == b.Shades && a.Characters == b.Characters;
}

/// Draws a cell from digits, where a dot is clear.
std::vector<u8> Draw(LetterPen& pen, int width, const std::string& cell, int scale, int top = 1)
{
    std::vector<u8> cover;
    for (const char c : cell) cover.push_back(c == '.' ? 0 : u8((c - '0') * 255 / top));
    return pen.Draw(cover.data(), width, int(cell.size()) / width, scale);
}

void ReadGoodFile(const std::vector<u8>& rom, const std::vector<GameFont>& expected)
{
    for (const int slice : {1000000, 1})
    {
        const auto fonts = ReadAll(rom.data(), rom.size(), slice);
        CHECK(fonts.size() == expected.size(), "found %zu fonts instead of %zu", fonts.size(), expected.size());
        for (size_t i = 0; i < expected.size(); i++)
            CHECK(std::any_of(fonts.begin(), fonts.end(), [&](const GameFont& font) { return Same(font, expected[i]); }), "font %zu is missing or wrong", i);
    }
    CHECK(ReadAll(nullptr, 0).empty(), "found a font in nothing");
}

void Put(std::vector<u8>& file, size_t at, u32 value)
{
    for (int i = 0; i < 4; i++) file[at + i] = u8(value >> (i * 8));
}

/// A game with nothing but these files, all in its main folder.
std::vector<u8> MakeGame(const std::vector<std::pair<std::string, std::vector<u8>>>& files)
{
    std::vector<u8> names = {8, 0, 0, 0, 0, 0, 1, 0};
    for (const auto& [name, data] : files)
    {
        names.push_back(u8(name.size()));
        names.insert(names.end(), name.begin(), name.end());
    }
    names.push_back(0);
    std::vector<u8> rom(0x200);
    Put(rom, 0x40, u32(rom.size())), Put(rom, 0x44, u32(names.size()));
    rom.insert(rom.end(), names.begin(), names.end());
    const size_t places = rom.size();
    Put(rom, 0x48, u32(places)), Put(rom, 0x4C, u32(files.size() * 8));
    rom.resize(places + files.size() * 8);
    for (size_t i = 0; i < files.size(); i++)
    {
        Put(rom, places + i * 8, u32(rom.size())), Put(rom, places + i * 8 + 4, u32(rom.size() + files[i].second.size()));
        rom.insert(rom.end(), files[i].second.begin(), files[i].second.end());
    }
    return rom;
}

/// Eight square letters in one color, in the format of Nintendo's own tools. The bytes of a cell can be too few.
std::vector<u8> MakeFont(int side, size_t cellBytes, const std::vector<u8>& pictures)
{
    std::vector<u8> file(32);
    memcpy(&file[0], "RTFN", 4), memcpy(&file[16], "PLGC", 4);
    file[12] = 16, file[24] = file[25] = u8(side), file[26] = u8(cellBytes), file[30] = 1;
    Put(file, 20, u32(16 + cellBytes * 8));
    file.insert(file.end(), pictures.begin(), pictures.end());
    file.resize(32 + cellBytes * 8);
    return file;
}

/// Puts a file into an archive, where it is alone. The archive can say that it has it many times.
std::vector<u8> MakeArchive(const std::vector<u8>& file, int copies = 1)
{
    const size_t names = 28 + size_t(copies) * 8, data = names + 8;
    std::vector<u8> all(data + 8);
    memcpy(&all[0], "NARC", 4), memcpy(&all[16], "BTAF", 4), memcpy(&all[names], "BTNF", 4), memcpy(&all[data], "GMIF", 4);
    all[12] = 16, all[names + 4] = 8;
    Put(all, 20, u32(names - 16)), Put(all, 24, u32(copies));
    for (int i = 0; i < copies; i++) Put(all, 32 + size_t(i) * 8, u32(file.size()));
    all.insert(all.end(), file.begin(), file.end());
    return all;
}

/// Packs a file so that only repeated bytes become shorter, in each of the three ways to write down how many there are.
std::vector<u8> PackRepeats(const std::vector<u8>& file)
{
    std::vector<u8> out(4);
    Put(out, 0, u32(file.size()) << 8 | 0x11);
    size_t kinds = 0;
    for (size_t at = 0, piece = 0; at < file.size(); piece++)
    {
        if (piece % 8 == 0) kinds = out.size(), out.push_back(0);
        size_t length = 0;
        while (at && at + length < file.size() && length < 0x10110 && file[at + length] == file[at - 1]) length++;
        if (length < 3)
        {
            out.push_back(file[at++]);
            continue;
        }
        out[kinds] |= 0x80 >> piece % 8;
        at += length;
        if (length <= 0x10) out.insert(out.end(), {u8((length - 1) << 4), 0});
        else if (length <= 0x110) length -= 0x11, out.insert(out.end(), {u8(length >> 4), u8(length << 4), 0});
        else length -= 0x111, out.insert(out.end(), {u8(0x10 | length >> 12), u8(length >> 4), u8(length << 4), 0});
    }
    return out;
}

/// Files made for one question each, most of them about a limit.
void ReadMadeFiles()
{
    const auto count = [](const std::vector<u8>& file) {
        const auto rom = MakeGame({{"file", file}});
        return ReadAll(rom.data(), rom.size()).size();
    };
    const std::vector<u8> some = {0x10, 0x35, 0x5A, 0x7C, 0x18, 0x24, 0x42, 0x81, 0x66, 0x3C, 0x99, 0xDB, 0x11, 0x22, 0x44, 0x88};
    const std::vector<u8> small = MakeFont(4, 2, some);
    CHECK(count(small) == 1, "the smallest font was not found");

    // Repeats of every length say the same as the bytes themselves.
    {
        std::vector<u8> pictures(576);
        std::copy(some.begin(), some.end(), pictures.begin() + 20);
        std::copy(some.begin(), some.end(), pictures.begin() + 240);
        std::copy(some.begin(), some.end(), pictures.begin() + 550);
        const auto file = MakeFont(24, 72, pictures), shorter = PackRepeats(file);
        const auto plain = MakeGame({{"plain", file}}), packed = MakeGame({{"packed", shorter}});
        const auto a = ReadAll(plain.data(), plain.size()), b = ReadAll(packed.data(), packed.size());
        CHECK(shorter.size() < 150 && a.size() == 1 && b.size() == 1 && Same(a[0], b[0]), "a font with long repeats was not unpacked");
    }
    // The three files of a simple font only belong together if the first one is nothing but the size.
    for (const size_t extra : {0, 2})
    {
        std::vector<u8> head = {8, 0, 0, 0, 8, 0, 8, 0}, pictures = some;
        head.resize(8 + extra);
        for (int i = 0; i < 2; i++) pictures.insert(pictures.end(), pictures.begin(), pictures.end());
        const auto rom = MakeGame({{"a_head.bin", head}, {"a_attr.bin", std::vector<u8>(32)}, {"a_img.bin", pictures}});
        CHECK(ReadAll(rom.data(), rom.size()).size() == (extra ? 0 : 1), "a simple font with %zu more bytes", extra);
    }
    // Cells that are too small for their letters. The last one would go past the end of the file.
    {
        std::vector<u8> pictures = some;
        for (int i = 0; i < 2; i++) pictures.insert(pictures.end(), pictures.begin(), pictures.end());
        CHECK(count(MakeFont(8, 8, pictures)) == 1, "a font of 8x8 was not found");
        pictures.resize(32);
        const auto rom = MakeGame({{"file", MakeFont(8, 4, pictures)}});
        Fenced fenced(rom.size());
        CHECK(ReadAll(fenced.Put(rom.data(), rom.size()), rom.size()).empty(), "a font with too few bytes was read");
    }
    // Four files around a font are opened, but not five.
    {
        std::vector<u8> file = small;
        for (int depth = 1; depth <= 5; depth++)
        {
            file = depth % 2 ? MakeArchive(file) : PackRepeats(file);
            CHECK(count(file) == (depth < 5 ? 1 : 0), "a font inside %d other files", depth);
        }
    }
    // Small files that become large ones: once 64 MB are unpacked, the others stay closed.
    {
        std::vector<std::pair<std::string, std::vector<u8>>> files;
        for (int i = 0; i < 12; i++)
        {
            std::vector<u8> pictures = some;
            pictures[5] = u8(i);
            std::vector<u8> large = MakeFont(4, 2, pictures);
            large.resize(10 * 1024 * 1024);
            files.push_back({"large", PackRepeats(large)});
        }
        const auto rom = MakeGame(files);
        const size_t found = ReadAll(rom.data(), rom.size()).size();
        CHECK(rom.size() < 20000 && found == 6, "%zu of 12 large files were unpacked", found);
    }
    // Many folders with the same long list of names.
    {
        std::vector<u8> rom(0x200), names(0x8000);
        for (size_t folder = 0; folder < 0x1000; folder++) Put(names, folder * 8, u32(names.size()));
        names[6] = 0, names[7] = 0x10;
        for (int i = 0; i < 200000; i++) names.push_back(1), names.push_back('a');
        names.push_back(0);
        Put(rom, 0x40, u32(rom.size())), Put(rom, 0x44, u32(names.size()));
        rom.insert(rom.end(), names.begin(), names.end());
        const double start = Now();
        CHECK(ReadAll(rom.data(), rom.size()).empty(), "found a font in a list of names");
        CHECK(Now() - start < 400, "a list of names took %.0f ms", Now() - start);
    }
}

/// Every number in the file can be wrong. The reader must come to an end, inside the file and in a reasonable time.
void ReadBrokenFiles(const std::vector<u8>& rom, const std::vector<GameFont>& expected)
{
    Fenced fenced(rom.size());
    std::mt19937 random(5);
    // Everything but the noise at the end of the file is worth breaking.
    const size_t interesting = rom.size();
    double longest = 0;
    int found = 0;
    const int rounds = 6000;
    std::vector<u8> copy;
    for (int round = 0; round < rounds; round++)
    {
        copy = rom;
        const int changes = 1 + int(random() % 6);
        for (int i = 0; i < changes; i++)
        {
            // Half of them in the header and the lists at the beginning.
            const size_t at = random() % 2 ? random() % std::min<size_t>(interesting, 0x1400) : random() % interesting;
            const u8 values[] = {0, 1, 0x7F, 0x80, 0xFF, u8(random())};
            copy[at] = values[random() % 6];
        }
        // The places that decide the most, one after the other.
        if (round % 4 == 0) copy[0x40 + round / 4 % 16] = u8(random());
        const size_t size = round % 3 ? copy.size() : random() % (copy.size() + 1);
        const double start = Now();
        const auto fonts = ReadAll(fenced.Put(copy.data(), size), size);
        longest = std::max(longest, Now() - start);
        for (const GameFont& font : fonts)
        {
            CHECK(font.Width >= 3 && font.Width <= GameFont::MaxSide && font.Height >= 3 && font.Height <= GameFont::MaxSide
                && font.Shades.size() == size_t(font.Width) * font.Height * font.Count, "a broken file gave a broken font");
            found += std::any_of(expected.begin(), expected.end(), [&](const GameFont& other) { return Same(font, other); });
        }
        // What came out has to be good enough for the next steps.
        if (round % 16 == 0) GameLetters letters(fonts);
    }
    printf("%d broken files read, the longest in %.1f ms, %d fonts still whole\n", rounds, longest, found);
    CHECK(longest < 400, "a broken file took %.0f ms", longest);
}

void AddBlock(std::vector<u8>& file, const char* name, const std::vector<u16>& values)
{
    const size_t at = file.size();
    file.resize(at + 8 + values.size() * 2);
    memcpy(&file[at], name, 4), memcpy(&file[at + 8], values.data(), values.size() * 2);
    Put(file, at + 4, u32(8 + values.size() * 2));
}

void ReadCharacters(const std::vector<u8>& rom)
{
    for (const GameFont& font : ReadAll(rom.data(), rom.size()))
        CHECK(font.Numbers == (font.Count == 40 ? GameFont::Windows1252 : GameFont::Utf16), "the numbers of %d letters mean %d", font.Count, font.Numbers);

    // Every kind of map in one font, with entries that lead nowhere.
    std::vector<u8> file = MakeFont(8, 8, std::vector<u8>(64, 0x5A));
    AddBlock(file, "FNIF", {0, 0, 0, 2 << 8});
    AddBlock(file, "PAMC", {'A', 'B', 0, 0, 0, 0, 2});
    AddBlock(file, "PAMC", {0x3040, 0x3043, 1, 0, 0, 0, 0xFFFF, 0, 2, 9});
    AddBlock(file, "PAMC", {0, 0xFFFF, 2, 0, 0, 0, 3, 'x', 5, 'y', 5, 'z', 7});
    AddBlock(file, "PAMC", {0, 0xFFFF, 2, 0, 0, 0, 100, 'q', 6});
    AddBlock(file, "PAMC", {9, 3, 0, 0, 0, 0, 1});
    AddBlock(file, "PAMC", {'n', 'o', 3, 0, 0, 0, 1});
    AddBlock(file, "PAMC", {'c'});
    const auto game = [](const std::vector<u8>& font) { return MakeGame({{"font", font}}); };
    auto fonts = ReadAll(game(file).data(), game(file).size());
    const std::vector<u16> right = {0x3041, 0, 'A', 'B', 0, 'x', 'q', 'z'};
    CHECK(fonts.size() == 1 && fonts[0].Characters == right && fonts[0].Numbers == GameFont::ShiftJis, "the maps were not understood");

    // Without a map there are letters, but nobody knows which ones.
    fonts = ReadAll(game(MakeFont(8, 8, std::vector<u8>(64, 0x5A))).data(), game(MakeFont(8, 8, std::vector<u8>(64, 0x5A))).size());
    CHECK(fonts.size() == 1 && fonts[0].Characters == std::vector<u16>(8), "characters came from nowhere");

    // A table that ends too early says nothing about the rest, and nothing about the first letter.
    std::vector<u8> cut = MakeFont(8, 8, std::vector<u8>(64, 0x5A));
    AddBlock(cut, "FNIF", {0, 0, 0, 1 << 8});
    AddBlock(cut, "PAMC", {'a', 'z', 1, 0, 0, 0, 3});
    fonts = ReadAll(game(cut).data(), game(cut).size());
    CHECK(fonts.size() == 1 && fonts[0].Characters == std::vector<u16>({0, 0, 0, 'a', 0, 0, 0, 0}), "a table that ends too early gave names to other letters");

    // Damaged files can have much more to read than there is.
    for (int i = 0; i < 900; i++) AddBlock(file, "PAMC", {0, 0xFFFF, 0, 0, 0, 0, 0});
    std::vector<u8> nested(100, 7);
    for (int depth = 0; depth < 4; depth++) nested = MakeArchive(nested, 3000);
    for (const auto& large : {file, nested})
    {
        const auto all = game(large);
        const double start = Now();
        ReadAll(all.data(), all.size());
        CHECK(Now() - start < 3000, "a damaged file took %.0f ms", Now() - start);
    }
}

/// A typeface with the strokes of a font, as thin lines from pixel to pixel. `cellOf` can say that a character looks like
/// another cell than its own one, or like none with -1.
GameLetters::Typeface TypefaceOf(const GameFont& font, const std::function<int(int character, int cell)>& cellOf = {})
{
    return [&font, cellOf](u16 character, GameFont::Encoding) {
        TypefacePen::Outline outline;
        int cell = int(std::find(font.Characters.begin(), font.Characters.end(), character) - font.Characters.begin());
        if (cellOf) cell = cellOf(character, cell);
        if (cell < 0 || cell >= font.Count) return outline;
        const auto ink = [&](int x, int y) { return x >= 0 && y >= 0 && x < font.Width && y < font.Height && font.Cell(cell)[y * font.Width + x] == 1; };
        for (int y = 0; y < font.Height; y++)
            for (int x = 0; x < font.Width; x++)
            {
                if (!ink(x, y)) continue;
                // Ten pixels are one unit.
                const float cx = float(x) / 10, cy = float(y) / 10, half = 0.01f;
                outline.push_back({{cx - half, cy - half}, {cx + half, cy - half}, {cx + half, cy + half}, {cx - half, cy + half}});
                if (ink(x + 1, y)) outline.push_back({{cx, cy - half}, {cx + 0.1f, cy - half}, {cx + 0.1f, cy + half}, {cx, cy + half}});
                if (ink(x, y + 1)) outline.push_back({{cx - half, cy}, {cx + half, cy}, {cx + half, cy + 0.1f}, {cx - half, cy + 0.1f}});
                for (const int side : {-1, 1})
                    if (ink(x + side, y + 1) && !ink(x + side, y) && !ink(x, y + 1))
                    {
                        const float to = cx + float(side) / 10;
                        outline.push_back({{cx - half, cy}, {cx + half, cy}, {to + half, cy + 0.1f}, {to - half, cy + 0.1f}});
                    }
            }
        return outline;
    };
}

/// How much of each pixel of the cell a picture covers, without the margin.
std::vector<double> CoverOf(const std::vector<u8>& picture, int bytes, int first, const LetterFont::Cell& cell, int scale)
{
    std::vector<double> cover(size_t(cell.Width) * cell.Height);
    const int across = (cell.Width + LetterPen::Margin * 2) * scale;
    for (int y = 0; y < cell.Height * scale; y++)
        for (int x = 0; x < cell.Width * scale; x++)
            cover[size_t(y / scale) * cell.Width + x / scale] += picture[(size_t(y + LetterPen::Margin * scale) * across + x + LetterPen::Margin * scale) * bytes + first] / 255. / (scale * scale);
    return cover;
}

/// The covers of strokes from digits, as the pen gets them.
std::vector<u8> Cover(const std::string& cell)
{
    std::vector<u8> cover;
    for (const char c : cell) cover.push_back(c == '.' ? 0 : 255);
    return cover;
}

void FitTypeface()
{
    using Point = TypefacePen::Point;
    const auto line = [](float x0, float y0, float x1, float y1) {
        const bool upright = std::abs(y1 - y0) > std::abs(x1 - x0);
        const float w = upright ? 0.01f : 0, h = upright ? 0 : 0.01f;
        std::vector<Point> points = {{x0 - w, y0 - h}, {x1 - w, y1 - h}, {x1 + w, y1 + h}, {x0 + w, y0 + h}};
        float area = 0;
        for (int i = 0; i < 4; i++) area += points[i].X * points[(i + 1) % 4].Y - points[(i + 1) % 4].X * points[i].Y;
        if (area < 0) std::reverse(points.begin(), points.end());
        return points;
    };
    constexpr int S = 20;
    /// The runs of ink in a row or a column of a picture, in DS pixels without the margin.
    const auto runs = [](const std::vector<u8>& picture, int width, int height, bool row, float where) {
        const int across = (width + 2) * S, lines = (height + 2) * S, at = int((where + 1) * S);
        std::vector<std::pair<double, double>> found;
        for (int i = 0, inside = 0; i < (row ? across : lines); i++)
        {
            const bool ink = picture[row ? size_t(at) * across + i : size_t(i) * across + at] >= 128;
            if (ink && !inside) found.push_back({double(i) / S - 1, 0});
            if (ink) found.back().second = double(i + 1) / S - 1;
            inside = ink;
        }
        return found;
    };
    const auto near = [](double a, double b, double most = 0.12) { return std::abs(a - b) <= most; };

    // An H with thick strokes. It fills the box of the letter, its strokes are as thick as they should be, and round.
    std::string h;
    for (int y = 0; y < 14; y++) h += y == 6 || y == 7 ? "############" : "##........##";
    TypefacePen thick;
    for (int i = 0; i < 5; i++) thick.Learn(Cover(h).data(), 12, 14);
    const TypefacePen::Outline shapeOfH = {line(0, 0, 0, 0.7f), line(0.5f, 0, 0.5f, 0.7f), line(0, 0.33f, 0.5f, 0.33f)};
    auto picture = TypefacePen::Paint(thick.Fit(shapeOfH, Cover(h).data(), 12, 14), 12, 14, S);
    CHECK(picture.size() == size_t(14 * S) * 16 * S, "the picture has %zu bytes", picture.size());
    auto row = runs(picture, 12, 14, true, 3), column = runs(picture, 12, 14, false, 0.95f);
    CHECK(row.size() == 2 && near(row[0].first, 0) && near(row[0].second, 1.55) && near(row[1].first, 10.45) && near(row[1].second, 12), "the strokes of H are at the wrong places");
    CHECK(column.size() == 1 && near(column[0].first, 0) && near(column[0].second, 14), "H is not as high as it should be");
    CHECK(runs(picture, 12, 14, true, 0.1f).size() == 2 && runs(picture, 12, 14, true, 0.1f)[0].first > 0.15 && runs(picture, 12, 14, true, 0.1f)[0].second < 1.4, "the ends of H are not round");

    // The same letter in thin strokes, and with soft edges that end in the middle of a pixel.
    std::string thinH;
    for (int y = 0; y < 14; y++) thinH += y == 6 ? "############" : "#..........#";
    TypefacePen thin;
    for (int i = 0; i < 5; i++) thin.Learn(Cover(thinH).data(), 12, 14);
    row = runs(TypefacePen::Paint(thin.Fit(shapeOfH, Cover(thinH).data(), 12, 14), 12, 14, S), 12, 14, true, 3);
    CHECK(row.size() == 2 && near(row[0].second - row[0].first, 0.9), "thin strokes are not thin");
    std::vector<u8> soft = Cover(h);
    for (int y = 0; y < 14; y++) soft[size_t(y) * 12] = 128;
    row = runs(TypefacePen::Paint(thick.Fit(shapeOfH, soft.data(), 12, 14), 12, 14, S), 12, 14, true, 3);
    CHECK(row.size() == 2 && near(row[0].first, 0.5), "the soft edge of H was not seen");

    // Many strokes one above the other in a font with thick ones. There has to be something left between them.
    const std::string close = "########" "########" "##......" "########" "##......" "########" "##......" "########" "########";
    TypefacePen::Outline comb = {line(0, 0, 0, 0.45f)};
    for (int i = 0; i < 5; i++) comb.push_back(line(0, 0.1125f * i, 0.4f, 0.1125f * i));
    column = runs(TypefacePen::Paint(thick.Fit(comb, Cover(close).data(), 8, 9), 8, 9, S), 8, 9, false, 5);
    CHECK(column.size() == 5, "strokes that are close to each other became %zu", column.size());
    for (size_t i = 0; i + 1 < column.size(); i++) CHECK(column[i + 1].first - column[i].second > 0.6, "only %.2f is left between two strokes", column[i + 1].first - column[i].second);

    // The same with strokes beside each other, as in a small m.
    std::string upright;
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 9; x++) upright += close[x * 8 + y];
    TypefacePen::Outline turned = comb;
    for (auto& points : turned)
    {
        for (Point& point : points) std::swap(point.X, point.Y);
        std::reverse(points.begin(), points.end());
    }
    row = runs(TypefacePen::Paint(thick.Fit(turned, Cover(upright).data(), 9, 8), 9, 8, S), 9, 8, true, 5);
    CHECK(row.size() == 5, "strokes that are close beside each other became %zu", row.size());
    for (size_t i = 0; i + 1 < row.size(); i++) CHECK(row[i + 1].first - row[i].second > 0.6, "only %.2f is left beside a stroke", row[i + 1].first - row[i].second);
    // A short stroke beside a long one, as in a 1, does not make the letter thinner.
    std::string one;
    for (int y = 0; y < 14; y++) one += y < 3 ? "###" : ".##";
    row = runs(TypefacePen::Paint(thick.Fit({line(0.1f, 0, 0.1f, 0.7f), line(0, 0, 0, 0.1f)}, Cover(one).data(), 3, 14), 3, 14, S), 3, 14, true, 10);
    CHECK(row.size() == 1 && near(row[0].second - row[0].first, 1.55), "a short stroke made a long one %.2f thick", row.empty() ? 0 : row[0].second - row[0].first);

    // Two short strokes stay apart, and a narrow letter does not become a wide one.
    const TypefacePen::Outline marks = {line(0, 0, 0, 0.2f), line(0.2f, 0, 0.2f, 0.2f)};
    row = runs(TypefacePen::Paint(thin.Fit(marks, Cover("#..#" "#..#" "#..#").data(), 4, 3), 4, 3, S), 4, 3, true, 1.5f);
    CHECK(row.size() == 2 && row[1].first - row[0].second > 1.2, "two short strokes are too close to each other");
    const TypefacePen::Outline narrow = {line(0, 0, 0, 0.7f), line(0.2f, 0, 0.2f, 0.7f), line(0, 0, 0.2f, 0), line(0, 0.7f, 0.2f, 0.7f)};
    row = runs(TypefacePen::Paint(thin.Fit(narrow, Cover(thinH).data(), 12, 14), 12, 14, S), 12, 14, true, 7);
    CHECK(row.size() == 2 && row[1].second - row[0].first < 8 && near(row[0].first + row[1].second, 12), "a narrow letter became %.1f wide", row.empty() ? 0 : row.back().second - row[0].first);
    // A single stroke stays one, wherever the box ends.
    row = runs(TypefacePen::Paint(thin.Fit({line(0, 0, 0, 0.7f)}, Cover(thinH).data(), 12, 14), 12, 14, S), 12, 14, true, 7);
    CHECK(row.size() == 1 && near(row[0].second - row[0].first, 0.9) && near(row[0].first + row[0].second, 12), "a single stroke did not stay one");

    column = runs(TypefacePen::Paint(thin.Fit({line(0, 0, 0.5f, 0)}, Cover(thinH).data(), 12, 14), 12, 14, S), 12, 14, false, 6);
    CHECK(column.size() == 1 && near(column[0].second - column[0].first, 0.9) && near(column[0].first + column[0].second, 14), "a level stroke did not stay one");
    // A low sign is as wide as in the game.
    row = runs(TypefacePen::Paint(thin.Fit({line(0, 0, 0.4f, 0), line(0, 0.2f, 0.4f, 0.2f)}, Cover("########" "........" "########").data(), 8, 3), 8, 3, S), 8, 3, true, 0.55f);
    CHECK(row.size() == 1 && near(row[0].first, 0) && near(row[0].second, 8), "a low sign is %.1f wide", row.empty() ? 0 : row[0].second - row[0].first);

    // Nothing can be said about these.
    CHECK(thin.Fit({}, Cover(h).data(), 12, 14).Lines.empty() && thin.Fit(shapeOfH, Cover(std::string(168, '.')).data(), 12, 14).Lines.empty()
        && thin.Fit({{{0, 0}, {1, 0}}}, Cover(h).data(), 12, 14).Lines.empty(), "a letter came from nothing");
    CHECK(thin.Fit(shapeOfH, Cover(std::string(168, '#')).data(), 12, 14).Lines.empty(), "a filled box became a letter");

    // A flat pen, a larger one, and lines around a hole.
    const auto area = [](const std::vector<u8>& ink) { return std::accumulate(ink.begin(), ink.end(), 0.) / 255 / S / S; };
    const TypefacePen::Letter dot = {{{{5, 5}, {5.01f, 5}, {5.01f, 5.01f}, {5, 5.01f}}}, {2, 1}};
    CHECK(near(area(TypefacePen::Paint(dot, 10, 10, S)), M_PI * 2, 0.1) && near(area(TypefacePen::Paint(dot, 10, 10, S, 1)), M_PI * 6, 0.2), "a flat pen has %.2f and %.2f", area(TypefacePen::Paint(dot, 10, 10, S)), area(TypefacePen::Paint(dot, 10, 10, S, 1)));
    // Its borders are as soft as those of a round one. Here they lie a quarter of a pixel away from the middle of one.
    const float quarter = 5 + 0.25f / S;
    const auto level = TypefacePen::Paint({{{{2, quarter}, {8, quarter}, {8, quarter}, {2, quarter}}}, {2, 1}}, 10, 10, S);
    const int upper = level[size_t(100) * 12 * S + 6 * S], lower = level[size_t(140) * 12 * S + 6 * S];
    CHECK(std::abs(upper - 191) < 6 && std::abs(lower - 64) < 6, "the borders of a flat pen have %d and %d", upper, lower);
    std::vector<Point> outside = {{1, 1}, {9, 1}, {9, 9}, {1, 9}}, inside = {{3, 3}, {3, 7}, {7, 7}, {7, 3}};
    CHECK(near(area(TypefacePen::Paint({{outside, inside}, {}}, 10, 10, S)), 48, 0.4), "the hole has the wrong size");
    std::reverse(inside.begin(), inside.end());
    CHECK(near(area(TypefacePen::Paint({{outside, inside}, {}}, 10, 10, S)), 64, 0.4), "a line in the ink made a hole");
}

/// The thin font with a frame around each letter, in the color `frame`.
GameFont Framed(const GameFont& font, u8 ink, u8 frame)
{
    GameFont framed;
    framed.Width = font.Width + 2, framed.Height = font.Height + 2, framed.Count = font.Count, framed.Characters = font.Characters;
    for (int cell = 0; cell < font.Count; cell++)
        for (int y = -1; y <= font.Height; y++)
            for (int x = -1; x <= font.Width; x++)
            {
                const auto at = [&](int atX, int atY) { return atX >= 0 && atY >= 0 && atX < font.Width && atY < font.Height && font.Cell(cell)[atY * font.Width + atX]; };
                bool beside = false;
                for (int i = 0; i < 9; i++) beside |= at(x - 1 + i % 3, y - 1 + i / 3);
                framed.Shades.push_back(at(x, y) ? ink : beside ? frame : 0);
            }
    return framed;
}

void DrawTypeface(const std::vector<GameFont>& expected)
{
    constexpr int S = 8;
    const GameFont& thin = expected[0];
    const auto draw = [&](const std::vector<GameFont>& fonts, const GameLetters::Typeface& typeface) {
        GameLetters letters(fonts, typeface);
        std::vector<std::vector<u8>> pictures;
        for (int font = 0; font < int(letters.GetFonts().size()); font++)
            for (int cell = 0; cell < int(letters.GetFonts()[font].Cells.size()); cell++) pictures.push_back(letters.Draw(font, cell, S));
        return pictures;
    };
    const auto count = [](const auto& a, const auto& b) { int differ = 0; for (size_t i = 0; i < a.size(); i++) differ += a[i] != b[i]; return differ; };

    // The letters of the typeface lie where the pixels of the game are, in all kinds of fonts.
    for (const GameFont& font : {thin, expected[1], expected[2], Framed(thin, 1, 2), Framed(thin, 2, 1)})
    {
        GameLetters letters({font}, TypefaceOf(thin));
        CHECK(letters.GetFonts().size() == 1, "%zu fonts from one", letters.GetFonts().size());
        if (letters.GetFonts().empty()) continue;
        const LetterFont& look = letters.GetFonts()[0];
        const auto before = draw({font}, {}), now = draw({font}, TypefaceOf(thin));
        CHECK(count(before, now) * 10 >= int(now.size()) * 9, "only %d of %zu letters are from the typeface", count(before, now), now.size());
        size_t at = 0;
        double wrong = 0, all = 0;
        for (size_t cell = 0; cell < look.Cells.size(); cell++)
        {
            const auto& size = look.Cells[cell];
            const auto ink = CoverOf(now[cell], 2, 0, size, S), shadow = CoverOf(now[cell], 2, 1, size, S);
            for (size_t i = 0; i < ink.size(); i++)
            {
                const u8 pixel = look.Pixels[at + i];
                const bool shade = look.Cover == std::vector<float>{0} && pixel == 2;
                const double cover = pixel == 1 ? 1 : pixel && !shade ? look.Cover[pixel - 2] : 0;
                wrong += std::abs(ink[i] - cover), all++;
                CHECK(pixel != 1 || ink[i] > 0.4, "letter %zu has %.2f where it should have ink", cell, ink[i]);
                if (shade) CHECK(shadow[i] > 0.3, "letter %zu has %.2f where it should have a shadow", cell, shadow[i]);
                if (!pixel) CHECK(shadow[i] < 0.65, "letter %zu has %.2f of a shadow where it should have none", cell, shadow[i]);
            }
            at += ink.size();
        }
        CHECK(wrong / all < 0.1, "the letters are %.3f away from the ones of the game", wrong / all);
    }

    // A shadow to one side still is the letter once more.
    for (const auto& picture : draw({expected[2]}, TypefaceOf(thin)))
    {
        const int across = int(picture.size() / 2) / ((10 + 2) * S);
        for (int y = S; y < 12 * S; y++)
            for (int x = S; x < across; x++)
            {
                const int ink = picture[size_t(y * across + x) * 2], moved = picture[size_t((y - S) * across + x - S) * 2];
                CHECK(picture[size_t(y * across + x) * 2 + 1] == moved * (255 - ink) / 255, "the shadow is another letter");
            }
    }

    // Fonts whose numbers mean something else keep their look, and so do fonts of which the typeface has too little.
    for (const int moved : {1, 7, 20})
        CHECK(count(draw({thin}, {}), draw({thin}, TypefaceOf(thin, [&](int, int cell) { return (cell + moved) % thin.Count; }))) == 0, "letters moved by %d were taken", moved);
    CHECK(count(draw({thin}, {}), draw({thin}, TypefaceOf(thin, [](int character, int cell) { return character >= 'a' && character < 'a' + 20 ? cell : -1; }))) == 0, "20 letters were enough");
    CHECK(count(draw({thin}, {}), draw({thin}, TypefaceOf(thin, [](int character, int cell) { return character >= 'A' && character <= 'Z' ? cell : -1; }))) >= 24, "26 letters were not enough");
    // Right punctuation does not help letters that are wrong.
    CHECK(count(draw({thin}, {}), draw({thin}, TypefaceOf(thin, [](int character, int cell) { return isalnum(character) ? (cell + 5) % 62 : cell; }))) == 0, "the punctuation was enough");
    // A single sign that is something else keeps its look too.
    const auto one = draw({thin}, TypefaceOf(thin, [](int character, int cell) { return character == 'L' ? cell - 'L' + 'P' : cell; }));
    const auto all = draw({thin}, TypefaceOf(thin)), none = draw({thin}, {});
    // The punctuation does not decide about a font, however many of its letters are wrong. Here it comes first, three times.
    GameFont mixed = thin;
    mixed.Characters.clear(), mixed.Shades.clear();
    for (const int copies : {3, 0})
        for (int cell = 0; cell < thin.Count; cell++)
            for (int i = 0; i < (isalnum(thin.Characters[cell]) ? !copies : copies); i++)
            {
                mixed.Characters.push_back(thin.Characters[cell]);
                mixed.Shades.insert(mixed.Shades.end(), thin.Cell(cell), thin.Cell(cell) + thin.Width * thin.Height);
            }
    mixed.Count = int(mixed.Characters.size());
    const auto plain = draw({mixed}, {});
    int accepted = 0;
    for (int wrong = 0; wrong < 62; wrong += 3)
    {
        const auto taken = [&](bool right) {
            return count(plain, draw({mixed}, TypefaceOf(thin, [&](int character, int cell) {
                if (!isalnum(character)) return right ? cell : 0;
                return character * 37 % 62 < wrong ? (cell + 5) % 62 : cell;
            }))) > 0;
        };
        const bool now = taken(true);
        CHECK(now == taken(false), "with %d wrong letters the punctuation decided", wrong);
        accepted += now;
    }
    CHECK(accepted > 3 && accepted < 15, "the font was taken with %d of 21 numbers of wrong letters", accepted);
    CHECK(count(one, all) == 1 && count(one, none) == count(all, none) - 1, "a wrong sign was taken, or changed others: %d, %d, %d", count(one, all), count(one, none), count(all, none));

    // The second of two fonts can know what the first one does not say.
    GameFont silent = thin;
    std::fill(silent.Characters.begin(), silent.Characters.end(), 0);
    CHECK(count(draw({silent}, TypefaceOf(thin)), none) == 0, "letters without a number were taken");
    CHECK(count(draw({silent, thin}, TypefaceOf(thin)), all) == 0, "the numbers of the second font were not used");
    // The typeface has to know what the numbers mean.
    GameFont other = thin;
    other.Numbers = GameFont::ShiftJis;
    std::set<int> asked;
    draw({other}, [&](u16, GameFont::Encoding numbers) { asked.insert(numbers); return TypefacePen::Outline(); });
    CHECK(asked == std::set<int>{GameFont::ShiftJis}, "the typeface was asked for other numbers");
}

/// The alphabet of the app. Its letters stand where those of the game stand, as high and about as wide as they are.
void DrawAlphabet(const std::vector<GameFont>& expected)
{
    constexpr int S = 8;
    for (const char16_t c : std::u16string_view(u"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.,:;…·•!?¡¿'’‘”“‚„\"-–—_~+×÷=<>/\\|()[]%&*#$€£°«»"
            u"ßæœøÆŒØçÇÀÁÂÃÄÅÈÉÊËÌÍÎÏÑÒÓÔÕÖÙÚÛÜÝŸàáâãäåèéêëìíîïñòóôõöùúûüýÿ"))
        CHECK(Alphabet::CharacterOf(c, GameFont::Utf16), "there is no drawing of %04x", c);
    // Each way to number characters has its own numbers for them.
    constexpr struct { u16 Number; GameFont::Encoding Numbers; u16 Character; } meant[] = {
        {0xFF21, GameFont::Utf16, 'A'}, {0xFF1F, GameFont::Utf16, '?'}, {0x3042, GameFont::Utf16, 0}, {0, GameFont::Utf16, 0}, {0x92, GameFont::Utf16, 0},
        {0x8260, GameFont::ShiftJis, 'A'}, {0x829A, GameFont::ShiftJis, 'z'}, {0x8258, GameFont::ShiftJis, '9'}, {0x8144, GameFont::ShiftJis, '.'},
        {0x8149, GameFont::ShiftJis, '!'}, {'k', GameFont::ShiftJis, 'k'}, {0x889F, GameFont::ShiftJis, 0}, {0xE9, GameFont::ShiftJis, 0},
        {0x92, GameFont::Windows1252, 0x2019}, {0x80, GameFont::Windows1252, 0x20AC}, {0x81, GameFont::Windows1252, 0}, {0xE9, GameFont::Windows1252, 0xE9},
    };
    for (const auto& [number, numbers, character] : meant)
        CHECK(Alphabet::CharacterOf(number, numbers) == character, "%04x in numbers %d is %04x", number, numbers, Alphabet::CharacterOf(number, numbers));

    const GameFont& thin = expected[0];
    for (const GameFont& font : {thin, expected[1], expected[2], Framed(thin, 1, 2), Framed(thin, 2, 1)})
    {
        // One sign is a picture of the game and no letter.
        const int picture = int(std::find(thin.Characters.begin(), thin.Characters.end(), 'L') - thin.Characters.begin());
        GameLetters letters({font}, TypefaceOf(thin, [&](int, int cell) { return cell == picture ? -1 : cell; }));
        const LetterFont& look = letters.GetFonts().at(0);
        double inks[4] = {}, time = 0;
        int own = 0;
        for (int cell = 0; cell < int(look.Cells.size()); cell++)
        {
            const auto& size = look.Cells[cell];
            const int across = (size.Width + LetterPen::Margin * 2) * S, lines = (size.Height + LetterPen::Margin * 2) * S;
            const auto smooth = letters.Draw(0, cell, S);
            const double start = Now();
            const std::vector<u8> drawn[] = {letters.Draw(0, cell, S, LetterLook::Remastered), letters.Draw(0, cell, S, LetterLook::ReGame)};
            time += Now() - start;
            if (cell == picture)
            {
                CHECK(drawn[0] == smooth && drawn[1] == smooth, "a picture became a letter");
                continue;
            }
            // Where the ink of the game and of both looks starts and ends.
            size_t at = 0;
            for (int i = 0; i < cell; i++) at += size_t(look.Cells[i].Width) * look.Cells[i].Height;
            struct { double Left = 1e9, Top = 1e9, Right = -1e9, Bottom = -1e9; } box[3];
            // A soft edge only fills a part of its pixel.
            const auto add = [](auto& box, double x, double y, double step, double full) {
                box.Left = std::min(box.Left, x + step - full), box.Top = std::min(box.Top, y + step - full);
                box.Right = std::max(box.Right, x + full), box.Bottom = std::max(box.Bottom, y + full);
            };
            for (int y = 0; y < size.Height; y++)
                for (int x = 0; x < size.Width; x++)
                {
                    const u8 pixel = look.Pixels[at + y * size.Width + x];
                    const double full = pixel == 1 ? 1 : pixel ? look.Cover[pixel - 2] : 0;
                    if (full > 0) add(box[2], x, y, 1, full), inks[2] += full;
                }
            for (int i = 0; i < 2; i++)
            {
                CHECK(drawn[i].size() == smooth.size(), "the size is another one");
                for (int y = 0; y < lines; y++)
                    for (int x = 0; x < across; x++)
                    {
                        const u8 ink = drawn[i][size_t(y * across + x) * 2];
                        inks[i] += ink / 255. / S / S;
                        if (ink > 127) add(box[i], double(x) / S - LetterPen::Margin, double(y) / S - LetterPen::Margin, 1. / S, 1. / S);
                    }
                const int character = thin.Characters[cell];
                if (!isalnum(character)) continue;
                own += drawn[i] != smooth;
                CHECK(std::abs(box[i].Top - box[2].Top) < 0.45 && std::abs(box[i].Bottom - box[2].Bottom) < 0.45, "look %d: %c goes from %.2f to %.2f and not from %.2f to %.2f",
                    i, character, box[i].Top, box[i].Bottom, box[2].Top, box[2].Bottom);
                CHECK(box[i].Left > box[2].Left - 0.9 && box[i].Right < box[2].Right + 0.9, "look %d: %c goes from %.2f to %.2f and not from %.2f to %.2f",
                    i, character, box[i].Left, box[i].Right, box[2].Left, box[2].Right);
            }
        }
        CHECK(own == 61 * 2, "only %d letters are the app's own", own);
        CHECK(inks[1] / inks[2] > 0.75 && inks[1] / inks[2] < 1.15, "Re-Game has %.2f times the ink of the game", inks[1] / inks[2]);
        printf("the alphabet has %.2f and %.2f times the ink of the game, %.1f ms for all\n", inks[0] / inks[2], inks[1] / inks[2], time);
    }

    // Fonts can have anything in the place of letters.
    std::mt19937 random(7);
    const auto below = [&](int limit) { return int(random() % unsigned(limit)); };
    int fitted = 0;
    for (int i = 0; i < 400; i++)
    {
        const int width = 1 + below(16), height = 1 + below(20), full = below(101);
        std::vector<std::vector<u8>> covers(96);
        Alphabet alphabet;
        for (auto& cover : covers)
        {
            cover.resize(size_t(width) * height);
            for (u8& pixel : cover) pixel = below(100) < full ? u8(below(2) ? 255 : below(256)) : 0;
            if (below(4)) alphabet.Learn(Alphabet::CharacterOf(u16(33 + below(94)), GameFont::Utf16), cover.data(), width, height);
        }
        alphabet.Finish();
        for (int j = 0; j < 96; j++)
        {
            const auto letter = alphabet.Fit(j < 94 ? u16(33 + j) : j == 94 ? 0xC5 : 0xE7, covers[j].data(), width, height, i % 2 ? 0 : float(1 + below(40)) / 10);
            fitted += !letter.Lines.empty();
            for (const auto& line : letter.Lines)
                for (const auto& [x, y] : line)
                    CHECK(x > -6 && y > -6 && x < width + 6 && y < height + 6, "a point at %.1f, %.1f in %d x %d", x, y, width, height);
            if (j % 16 == 0 && !letter.Lines.empty()) TypefacePen::Paint(letter, width, height, 3);
        }
    }
    printf("%d letters in the places of random pictures\n", fitted);
}

void SortOut(const std::vector<GameFont>& expected)
{
    // The three kinds of fonts, in the order in which the script writes them.
    const GameLetters thin({expected[0]}), soft({expected[1]}), shadowed({expected[2]});
    CHECK(thin.GetFonts().size() == 1 && thin.GetFonts()[0].Cover.empty(), "the thin font has shades");
    CHECK(soft.GetFonts().size() == 1 && soft.GetFonts()[0].Cover.size() == 2
        && std::abs(soft.GetFonts()[0].Cover[0] - 1.f / 3) < 0.01f && std::abs(soft.GetFonts()[0].Cover[1] - 2.f / 3) < 0.01f, "the shades of the soft font are wrong");
    CHECK(shadowed.GetFonts().size() == 1 && shadowed.GetFonts()[0].Cover == std::vector<float>{0}, "the shadow was not understood");

    // Letters without ink are no letters, and cells are as wide as the ink.
    for (const LetterFont& font : thin.GetFonts())
    {
        size_t at = 0;
        for (const auto& cell : font.Cells)
        {
            CHECK(cell.Width > 0 && cell.Height == expected[0].Height, "a cell is %dx%d", cell.Width, cell.Height);
            bool left = false, right = false;
            for (int y = 0; y < cell.Height; y++) left |= font.Pixels[at + y * cell.Width] > 0, right |= font.Pixels[at + y * cell.Width + cell.Width - 1] > 0;
            CHECK(left && right, "a cell has an empty side");
            at += size_t(cell.Width) * cell.Height;
        }
        CHECK(at == font.Pixels.size(), "the cells do not fill the font");
    }

    // The same font once more, with one letter changed, is still one font. A different one is not.
    GameFont twin = expected[0];
    twin.Shades[0] ^= 1;
    const GameLetters both({expected[0], twin}), three({expected[0], twin, expected[1], expected[2]});
    CHECK(both.GetFonts().size() == 1 && both.Count() == thin.Count() + 1, "twins: %zu fonts, %d letters", both.GetFonts().size(), both.Count());
    CHECK(three.GetFonts().size() == 3, "three kinds became %zu", three.GetFonts().size());

    // The same letters upside down are other letters, so they stay a font of their own.
    GameFont turned = expected[0];
    for (int index = 0; index < turned.Count; index++)
    {
        const auto cell = turned.Shades.begin() + index * turned.Width * turned.Height;
        std::reverse(cell, cell + turned.Width * turned.Height);
    }
    const GameLetters apart({expected[0], turned});
    CHECK(apart.GetFonts().size() == 2, "letters that are upside down became one font with the others");

    // Strokes with so much of an edge that full ink is not the most frequent shade.
    GameFont faint;
    faint.Width = 7, faint.Height = 12, faint.Count = 8;
    for (int index = 0; index < faint.Count; index++)
        for (int y = 0; y < faint.Height; y++)
            for (const int shade : {0, 1, 2, 3, 2, 1, 0}) faint.Shades.push_back(y < 4 + index ? u8(shade) : 0);
    CHECK(GameLetters({faint}).GetFonts().empty(), "a font with more edge than ink was taken");

    // Shades that say nothing clear. Here the most frequent one is neither the strongest nor the only other one.
    GameFont odd = expected[1];
    for (u8& shade : odd.Shades) shade = shade == 3 ? 1 : shade == 1 ? 3 : shade;
    CHECK(GameLetters({odd}).GetFonts().empty(), "an unclear font was taken");
    // Two colors without any order are neither a shadow nor an edge.
    GameFont mixed = expected[0];
    std::mt19937 random(3);
    for (u8& shade : mixed.Shades) if (shade && random() % 3 == 0) shade = 2;
    for (size_t i = 0; i < mixed.Shades.size(); i += 7) if (!mixed.Shades[i]) mixed.Shades[i] = 2;
    CHECK(GameLetters({mixed}).GetFonts().empty(), "a font in two mixed colors was taken");
    GameFont empty = expected[0];
    std::fill(empty.Shades.begin(), empty.Shades.end(), 0);
    CHECK(GameLetters({empty}).GetFonts().empty(), "an empty font was taken");
}

void DrawLetters(const std::vector<GameFont>& expected)
{
    LetterPen pen;
    constexpr int M = LetterPen::Margin;
    // A straight stroke and a frame stay exactly where they are.
    for (int scale = 2; scale <= 8; scale++)
    {
        const auto line = Draw(pen, 3, ".1..1..1..1..1..1..1.", scale);
        const int across = (3 + 2 * M) * scale;
        for (int x = 0; x < across; x++)
        {
            const bool inside = x >= (M + 1) * scale && x < (M + 2) * scale;
            const int value = line[size_t(4 * scale) * across + x];
            CHECK(inside ? value > 250 : value < 5, "scale %d: a straight line has %d at %d", scale, value, x);
        }
    }
    // Nothing gives nothing.
    for (const u8 value : Draw(pen, 4, "................", 4)) CHECK(value == 0, "an empty cell has ink");
    // An area has no holes, whatever its shade is.
    for (const char* shade : {"9", "7", "5", "2"})
    {
        std::string cell;
        for (int i = 0; i < 36; i++) cell += shade;
        const auto picture = Draw(pen, 6, cell, 8, 9);
        const int across = (6 + 2 * M) * 8;
        int least = 255;
        for (int y = (M + 1) * 8; y < (M + 5) * 8; y++)
            for (int x = (M + 1) * 8; x < (M + 5) * 8; x++) least = std::min<int>(least, picture[y * across + x]);
        CHECK(least > 250, "an area in shade %s of 9 has only %d of 255 at one place", shade, least);
    }
    // A slanted line has the same width everywhere: no stairs are left.
    {
        const int scale = 8, side = 8, across = (side + 2 * M) * scale;
        std::string cell(side * side, '.');
        for (int i = 0; i < side; i++) cell[i * side + i] = '1';
        const auto picture = Draw(pen, side, cell, scale);
        int least = 1000, most = 0;
        for (int y = (M + 2) * scale; y < (M + 6) * scale; y++)
        {
            int sum = 0;
            for (int x = 0; x < across; x++) sum += picture[y * across + x];
            least = std::min(least, sum / 255), most = std::max(most, sum / 255);
        }
        CHECK(most - least <= 1 && least >= 9 && most <= 13, "a slanted line is %d to %d wide", least, most);
    }

    // The end of a hook points to the side. A V keeps its point, but the same step in an s belongs to a curve.
    {
        const int scale = 8;
        // The outermost ink of a stroke on one line or column of the cell, in DS pixels.
        const auto first = [&](const std::vector<u8>& picture, int width, int cell, bool down, bool fromEnd) {
            const int across = (width + 2 * M) * scale, lines = int(picture.size()) / across, end = down ? lines : across;
            for (int i = 0; i < end; i++)
            {
                const int at = fromEnd ? end - 1 - i : i;
                for (int side = (M + cell) * scale; side < (M + cell + 1) * scale; side++)
                    if (picture[size_t(down ? at : side) * across + (down ? side : at)] > 127) return float(at + fromEnd) / float(scale) - M;
            }
            return -1.f;
        };
        const auto hook = Draw(pen, 5, "...11" "..1.." "11111" "..1.." "..1.." "..1..", scale);
        CHECK(first(hook, 5, 4, true, false) > -0.1f, "the hook of an f reaches up to %.2f", first(hook, 5, 4, true, false));
        const auto pointed = Draw(pen, 5, "1...1" ".1.1." "..1..", scale);
        CHECK(std::abs(first(pointed, 5, 2, true, true) - 3) < 0.1f, "the point of a V is at %.2f", first(pointed, 5, 2, true, true));
        const auto curved = Draw(pen, 5, "..11." ".1..." "..1.." "...1." ".11..", scale);
        const float left = first(curved, 5, 1, false, false), right = first(curved, 5, 3, false, true);
        CHECK(left > 1.1f && right < 3.9f, "the curves of an s reach from %.2f to %.2f", left, right);
        printf("the hook of an f starts at %.2f, a V ends at %.2f, an s goes from %.2f to %.2f\n",
               first(hook, 5, 4, true, false), first(pointed, 5, 2, true, true), left, right);
    }

    // For all letters: the same ink in about the same place, whatever the scale, and mirrored letters look mirrored.
    double worst = 0, sum = 0;
    int count = 0, worstLetter = 0, worstFont = 0;
    for (int f = 0; f < 2; f++)
    {
        const GameFont& font = expected[f];
        const int top = *std::max_element(font.Shades.begin(), font.Shades.end());
        for (int index = 0; index < font.Count; index++)
        {
            std::vector<u8> cover(size_t(font.Width) * font.Height), mirrored = cover;
            for (int y = 0; y < font.Height; y++)
                for (int x = 0; x < font.Width; x++)
                {
                    cover[y * font.Width + x] = u8(font.Cell(index)[y * font.Width + x] * 255 / top);
                    mirrored[y * font.Width + font.Width - 1 - x] = cover[y * font.Width + x];
                }
            for (const int scale : {2, 3, 4, 8})
            {
                const auto picture = pen.Draw(cover.data(), font.Width, font.Height, scale);
                const int across = (font.Width + 2 * M) * scale, lines = (font.Height + 2 * M) * scale;
                CHECK(picture.size() == size_t(across) * lines, "wrong size");
                double difference = 0, ink = 0;
                for (int y = 0; y < font.Height + 2 * M; y++)
                    for (int x = 0; x < font.Width + 2 * M; x++)
                    {
                        int all = 0;
                        for (int i = 0; i < scale * scale; i++) all += picture[size_t(y * scale + i / scale) * across + x * scale + i % scale];
                        const bool inside = x >= M && y >= M && x < font.Width + M && y < font.Height + M;
                        const double was = inside ? cover[(y - M) * font.Width + x - M] / 255. : 0;
                        difference += std::abs(double(all) / (255 * scale * scale) - was);
                        ink += was;
                    }
                if (ink > 0) sum += difference / ink, count++;
                if (ink > 0 && difference / ink > worst) worst = difference / ink, worstLetter = index, worstFont = f;
                if (scale != 4) continue;
                const auto other = pen.Draw(mirrored.data(), font.Width, font.Height, scale);
                double apart = 0;
                for (int y = 0; y < lines; y++)
                    for (int x = 0; x < across; x++) apart += std::abs(picture[y * across + x] - other[y * across + across - 1 - x]) / 255.;
                CHECK(apart / (scale * scale) <= std::max(1., ink * 0.05), "font %d letter %d: mirrored it differs by %.2f of %.1f pixels", f, index, apart / (scale * scale), ink);
            }
        }
    }
    printf("ink that moved: %.0f%% on average, %.0f%% at most, in letter %d of font %d\n", sum / count * 100, worst * 100, worstLetter, worstFont);
    CHECK(sum / count < 0.35, "the letters changed their shape");

    // The shadow is the letter once more, one DS pixel to the lower right and behind the ink.
    GameLetters shadowed({expected[2]});
    const LetterFont& font = shadowed.GetFonts()[0];
    for (int index = 0; index < int(font.Cells.size()); index++)
    {
        const int scale = 4, across = (font.Cells[index].Width + 2 * M) * scale, lines = (font.Cells[index].Height + 2 * M) * scale;
        const auto picture = shadowed.Draw(0, index, scale);
        CHECK(picture.size() == size_t(across) * lines * 2, "wrong size with a shadow");
        for (int y = scale; y < lines; y++)
            for (int x = scale; x < across; x++)
            {
                const int ink = picture[(size_t(y) * across + x) * 2], shadow = picture[(size_t(y) * across + x) * 2 + 1];
                const int from = picture[(size_t(y - scale) * across + x - scale) * 2];
                if (std::abs(shadow - from * (255 - ink) / 255) > 1) { CHECK(false, "the shadow of letter %d is not where it belongs", index); y = lines; break; }
            }
    }
}

/// How much ink the drawn letter has on every DS pixel, with the margin around it.
std::vector<double> Shrink(const std::vector<u8>& picture, int bytes, int width, int height, int scale)
{
    std::vector<double> small(size_t(width) * height);
    for (int y = 0; y < height * scale; y++)
        for (int x = 0; x < width * scale; x++) small[y / scale * width + x / scale] += picture[(size_t(y) * width * scale + x) * bytes] / 255. / (scale * scale);
    return small;
}

std::vector<u8> Draw(SoftPen& pen, const u8* cover, int width, int height, int scale, SoftPen::Size usual, float step)
{
    const auto parts = pen.Fit(cover, width, height, usual, step);
    return parts.empty() ? std::vector<u8>() : SoftPen::Paint(parts, width, height, scale);
}

using Points = std::vector<SoftPen::Point>;

std::vector<SoftPen::Part> Strokes(const std::vector<Points>& lines, float pen)
{
    std::vector<SoftPen::Part> parts;
    for (const Points& line : lines)
        for (size_t i = 0; i + 1 < line.size(); i++) parts.push_back({line[i], line[i + 1], {pen / 2, pen / 2}});
    return parts;
}

/// Letters whose strokes are known, in the shades of a DS font. The pen has to find the same strokes again.
void FindStrokes()
{
    constexpr int M = LetterPen::Margin, Width = 13, Height = 14;
    SoftPen pen;
    const auto find = [&](const std::vector<SoftPen::Part>& strokes, float size, int shades) {
        const auto small = Shrink(SoftPen::Paint(strokes, Width, Height, 8), 1, Width + 2 * M, Height + 2 * M, 8);
        std::vector<u8> cover;
        for (int y = 0; y < Height; y++)
            for (int x = 0; x < Width; x++) cover.push_back(u8(std::floor(small[(y + M) * (Width + 2 * M) + x + M] * shades + 0.5) * 255 / shades));
        return pen.Fit(cover.data(), Width, Height, {size, size}, 1.f / float(shades));
    };
    const auto circle = [](SoftPen::Point middle, float radius) {
        Points points;
        for (int i = 0; i <= 48; i++) points.push_back({middle.X + radius * cosf(float(i) * 0.1309f), middle.Y + radius * sinf(float(i) * 0.1309f)});
        return points;
    };
    Points curve;
    for (int i = 0; i <= 24; i++) curve.push_back({4.5f + 2.5f * sinf(float(i) * 0.2618f), 1.5f + float(i) * 0.375f});

    const std::vector<std::pair<const char*, std::vector<Points>>> letters = {
        {"slash", {{{1.5f, 10.5f}, {6.5f, 1.5f}}}}, {"flat line", {{{1.2f, 3.f}, {9.8f, 5.6f}}}}, {"steep line", {{{3.2f, 1.5f}, {5.1f, 10.5f}}}},
        {"N", {{{1.5f, 10.5f}, {1.5f, 1.5f}, {7.5f, 10.5f}, {7.5f, 1.5f}}}}, {"V", {{{1.2f, 1.5f}, {4.7f, 10.5f}, {8.2f, 1.5f}}}},
        {"M", {{{1.2f, 10.5f}, {1.2f, 1.5f}, {5.f, 8.f}, {8.8f, 1.5f}, {8.8f, 10.5f}}}},
        // The bar of a t only just sticks out to the left.
        {"t", {{{4.f, 1.5f}, {4.f, 10.5f}}, {{2.2f, 4.f}, {6.5f, 4.f}}}}, {"narrow t", {{{4.f, 1.5f}, {4.f, 10.5f}}, {{2.9f, 4.f}, {6.5f, 4.f}}}},
        {"k", {{{1.5f, 1.5f}, {1.5f, 10.5f}}, {{1.5f, 7.5f}, {6.5f, 3.5f}}, {{3.2f, 6.2f}, {6.8f, 10.5f}}}},
        {"y", {{{1.5f, 3.5f}, {4.5f, 9.f}}, {{7.5f, 3.5f}, {3.f, 11.5f}}}}, {"4", {{{6.f, 10.5f}, {6.f, 1.5f}, {1.5f, 7.5f}, {8.5f, 7.5f}}}},
        {"7", {{{1.5f, 1.5f}, {7.5f, 1.5f}, {3.5f, 10.5f}}}}, {"z", {{{1.5f, 3.5f}, {6.5f, 3.5f}, {1.5f, 10.5f}, {6.5f, 10.5f}}}},
        {"T", {{{1.5f, 1.5f}, {8.5f, 1.5f}}, {{5.f, 1.5f}, {5.f, 10.5f}}}}, {"o", {circle({5, 6}, 3.5f)}}, {"s", {curve}}};
    // How much of the ink is at another place in the letter that comes out.
    const auto moved = [&](const std::vector<Points>& lines, float size, int shades) {
        const auto strokes = Strokes(lines, size);
        const auto was = SoftPen::Paint(strokes, Width, Height, 8), is = SoftPen::Paint(find(strokes, size, shades), Width, Height, 8);
        double sum = 0, ink = 0;
        for (size_t i = 0; i < was.size(); i++) sum += std::abs(was[i] - is[i]), ink += was[i];
        return sum / ink * 100;
    };
    double worst[2] = {};
    for (const int shades : {3, 7})
        for (const float size : {1.2f, 1.6f, 2.f})
            for (const auto& [name, lines] : letters)
            {
                const double part = moved(lines, size, shades);
                worst[shades == 7] = std::max(worst[shades == 7], part);
                CHECK(part < (shades == 3 ? 16.5 : 10), "%s with a pen of %.1f in %d shades: %.1f%% of the ink moved", name, size, shades, part);
            }

    // Strokes that meet at a sharp corner. The ink between them belongs to both, so single ones can come out worse.
    std::mt19937 random(4);
    const auto between = [&](float from, float to) { return from + (to - from) * float(random() % 1000) / 1000; };
    double corners = 0;
    for (int i = 0; i < 120; i++)
    {
        const float x = between(1.3f, 2.3f), top = between(1.3f, 2.3f), low = between(9.5f, 11.5f), away = between(2, 5);
        const SoftPen::Point from = {x, i % 2 ? top : top + between(1, 3)};
        corners += moved({{{x, low}, {x, top}}, {from, {x + away, low}}}, 1.2f, 7) / 120;
    }
    CHECK(corners < 8.4, "%.1f%% of the ink moved in sharp corners", corners);

    // Rings stay round: how far the found strokes are off the circle.
    double off[2] = {};
    for (const int shades : {3, 7})
    {
        for (int i = 0; i < 36; i++)
        {
            const float size = 1.2f + float(i % 3) * 0.4f, radius = 3 + float(i) * 0.043f;
            const SoftPen::Point middle = {6 + float(i % 4) * 0.25f, 6.5f + float(i % 5) * 0.2f};
            double most = 0;
            for (const auto& part : find(Strokes({circle(middle, radius)}, size), size, shades))
                most = std::max<double>(most, std::abs(std::hypot(part.To.X - middle.X, part.To.Y - middle.Y) - radius));
            off[shades == 7] += most / 36;
        }
        CHECK(off[shades == 7] < (shades == 3 ? 0.125 : 0.063), "rings in %d shades are %.3f pixels off", shades, off[shades == 7]);
    }
    printf("known strokes: at most %.1f%% of the ink moved in 3 shades, %.1f%% in 7, %.1f%% in sharp corners, rings %.3f and %.3f pixels off\n",
           worst[0], worst[1], corners, off[0], off[1]);
}

void DrawSoftLetters(const std::vector<GameFont>& expected)
{
    constexpr int M = LetterPen::Margin;
    // The shades of the letters come back when the new letters are made small again. A font with more shades says more.
    for (const auto& [index, most] : {std::pair<int, double>{1, 0.24}, {3, 0.16}})
    {
        GameLetters letters({expected[index]});
        CHECK(letters.GetFonts().size() == 1, "soft font %d was not understood", index);
        if (letters.GetFonts().empty()) continue;
        const LetterFont& font = letters.GetFonts()[0];
        double sum = 0, worst = 0;
        int worstCell = 0;
        size_t start = 0;
        for (int cell = 0; cell < int(font.Cells.size()); cell++)
        {
            const int width = font.Cells[cell].Width, height = font.Cells[cell].Height;
            const auto small = Shrink(letters.Draw(0, cell, 4), 2, width + 2 * M, height + 2 * M, 4);
            double apart = 0, ink = 0;
            for (int y = 0; y < height + 2 * M; y++)
                for (int x = 0; x < width + 2 * M; x++)
                {
                    const bool inside = x >= M && y >= M && x < width + M && y < height + M;
                    const u8 pixel = inside ? font.Pixels[start + (y - M) * width + x - M] : 0;
                    const double was = pixel == 0 ? 0 : pixel == 1 ? 1 : font.Cover[pixel - 2];
                    apart += std::abs(small[y * (width + 2 * M) + x] - was), ink += was;
                }
            sum += apart / ink;
            if (apart / ink > worst) worst = apart / ink, worstCell = cell;
            start += size_t(width) * height;
        }
        printf("soft font %d: the shades are %.0f%% off on average, %.0f%% at most, in letter %d\n", index, sum / double(font.Cells.size()) * 100, worst * 100, worstCell);
        CHECK(sum / double(font.Cells.size()) < most && worst < 0.6, "the soft letters changed their shape");
    }

    SoftPen pen;
    // An upright stroke between two pixels: its edges are straight, and it is as wide as its shades say.
    {
        std::vector<u8> cover;
        for (int y = 0; y < 12; y++) cover.insert(cover.end(), {0, 85, 255, 85, 0});
        pen.Learn(cover.data(), 5, 12);
        CHECK(std::abs(pen.Usual().Width - 1.667f) < 0.01f, "the pen is %.2f wide", pen.Usual().Width);
        const int scale = 8, across = (5 + 2 * M) * scale;
        const auto picture = Draw(pen, cover.data(), 5, 12, scale, pen.Usual(), 1 / 3.f);
        CHECK(!picture.empty(), "a stroke was not drawn");
        for (int y = (M + 3) * scale; y < (M + 9) * scale && !picture.empty(); y++)
        {
            double sum = 0, middle = 0;
            for (int x = 0; x < across; x++) sum += picture[y * across + x] / 255. / scale, middle += picture[y * across + x] / 255. / scale * (x + 0.5) / scale;
            CHECK(std::abs(sum - 1.667) < 0.1 && std::abs(middle / sum - 2.5 - M) < 0.03, "line %d of a stroke is %.2f wide at %.2f", y, sum, middle / sum);
        }
    }
    // A round dot stays round. A filled sign is nothing for this pen.
    {
        const u8 dot[] = {0, 85, 85, 0, 85, 255, 255, 85, 85, 255, 255, 85, 0, 85, 85, 0};
        const auto picture = Draw(pen, dot, 4, 4, 8, pen.Usual(), 1 / 3.f);
        CHECK(!picture.empty(), "a dot was not drawn");
        int least = 1000, most = 0;
        for (int y = 0; y < 48 && !picture.empty(); y++)
            for (int x = 0; x < 48; x++)
            {
                const int away = int(std::hypot(x - 23.5, y - 23.5) * 10);
                if (picture[y * 48 + x] < 128) least = std::min(least, away);
                else most = std::max(most, away);
            }
        CHECK(most - least < 12 && most > 60, "the dot reaches from %d to %d", least, most);
        std::vector<u8> filled(12 * 12, 255);
        for (int i = 0; i < 12; i++) filled[i * 12] = filled[i * 12 + 11] = 85;
        CHECK(pen.Fit(filled.data(), 12, 12, pen.Usual(), 1 / 3.f).empty(), "a filled sign was drawn with strokes");
    }
    // A button with a cut out letter: the letter stays clear, whatever is around it. The same with a soft edge.
    for (const bool softEdge : {false, true})
    {
        GameFont font;
        font.Width = font.Height = 13;
        font.Count = 1;
        const char* rows[] = {"...#######...", "..#########..", ".####...####.", "####.###.####", "###.#####.###", "###.#####.###", "###.......###",
            "###.#####.###", "###.#####.###", "###.#####.###", ".###########.", "..#########..", "...#######..."};
        for (const char* row : rows) for (int x = 0; x < 13; x++) font.Shades.push_back(row[x] == '#');
        if (softEdge)
        {
            // Only at the outside, as if the sign was a little larger.
            for (u8& shade : font.Shades) shade *= 3;
            for (int i = 0; i < 13; i++)
                for (const int at : {i, 12 * 13 + i, i * 13, i * 13 + 12})
                    if (!font.Shades[at] && i > 0 && i < 12) font.Shades[at] = 1;
        }
        GameLetters letters({font});
        CHECK(letters.Count() == 1, "the button was not understood");
        if (letters.Count() != 1) continue;
        const auto small = Shrink(letters.Draw(0, 0, 4), 2, 13 + 2 * M, 13 + 2 * M, 4);
        for (int y = 4; y < 9; y++) CHECK(small[(y + M) * (13 + 2 * M) + 3 + M] < 0.45 && small[(y + M) * (13 + 2 * M) + 9 + M] < 0.45, "the letter in the button is gone in line %d", y);
        CHECK(small[(8 + M) * (13 + 2 * M) + 6 + M] > 0.9 && small[(4 + M) * (13 + 2 * M) + 6 + M] > 0.9, "the button has a hole");
        // The cut is as smooth as the letter alone.
        std::string inside;
        for (int y = 2; y < 10; y++) for (int x = 3; x < 10; x++) inside += rows[y][x] == '#' ? '.' : '1';
        LetterPen thin;
        const auto letter = Draw(thin, 7, inside, 4), button = letters.Draw(0, 0, 4);
        int most = 0;
        for (int y = M * 4; y < (8 + M) * 4; y++)
            for (int x = M * 4; x < (7 + M) * 4; x++)
                most = std::max(most, std::abs(255 - letter[y * (7 + 2 * M) * 4 + x] - button[((y + 8) * (13 + 2 * M) * 4 + x + 12) * 2]));
        CHECK(most <= 2, "the letter in the button is %d of 255 off", most);
    }

    // Any picture at all, however strange, comes to an end inside its memory. Both pens take the same.
    std::mt19937 random(9);
    LetterPen plain;
    double longest = 0, worst = 0;
    int drawn = 0;
    for (int round = 0; round < 3000; round++)
    {
        const int width = 1 + int(random() % (round % 10 ? 16 : 40)), height = 1 + int(random() % (round % 10 ? 16 : 40));
        const u32 clear = random() % 100, full = random() % 100;
        std::vector<u8> cover(size_t(width) * height);
        for (u8& shade : cover) shade = random() % 100 < clear ? 0 : random() % 100 < full ? 255 : u8(random());
        // Some with long strokes.
        for (int i = 0; i < round % 4; i++)
        {
            const int line = int(random() % (round % 2 ? width : height));
            for (int j = 0; j < (round % 2 ? height : width); j++) cover[round % 2 ? j * width + line : line * width + j] = 255;
        }
        const int scale = 2 + int(random() % 7);
        const size_t size = size_t(width + 2 * M) * (height + 2 * M) * scale * scale;
        const SoftPen::Size usual = {0.2f + float(random() % 40) / 10, 0.2f + float(random() % 40) / 10};
        const double start = Now();
        const auto parts = pen.Fit(cover.data(), width, height, usual, 1.f / float(1 + random() % 15));
        const auto picture = parts.empty() ? std::vector<u8>() : SoftPen::Paint(parts, width, height, scale);
        longest = std::max(longest, Now() - start);
        CHECK(picture.empty() || picture.size() == size, "wrong size");
        CHECK(plain.Draw(cover.data(), width, height, scale).size() == size, "wrong size");
        if (picture.empty()) continue;
        drawn++;
        // Whatever has nothing to do with strokes has to be refused, so what is drawn still looks like the picture.
        const auto small = Shrink(SoftPen::Paint(parts, width, height, 4), 1, width + 2 * M, height + 2 * M, 4);
        double wrong = 0, all = 0;
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++)
            {
                const double was = cover[y * width + x] / 255.;
                wrong += std::pow(small[(y + M) * (width + 2 * M) + x + M] - was, 2), all += was;
            }
        worst = std::max(worst, std::sqrt(wrong / (all + 4)));
    }
    printf("3000 random pictures, %d of them drawn with strokes, at most %.2f off, the longest in %.1f ms\n", drawn, worst, longest);
    CHECK(worst < 0.6, "a picture was drawn that is %.2f off", worst);
}

/// The letters look the same whether a thread has prepared them or not, and nobody waits for that thread.
void DrawBesideThread(const std::vector<GameFont>& expected)
{
    // The typeface has two thirds of the letters. For the others the strokes have to be found.
    const std::vector<GameFont> soft = {expected[1], expected[3]};
    const auto typeface = TypefaceOf(expected[0], [](int character, int cell) { return character % 3 ? cell : -1; });
    GameLetters alone(soft, typeface);
    std::vector<std::vector<u8>> pictures;
    for (int font = 0; font < int(alone.GetFonts().size()); font++)
        for (int cell = 0; cell < int(alone.GetFonts()[font].Cells.size()); cell++) pictures.push_back(alone.Draw(font, cell, 3));

    int waited = 0;
    double left = 0;
    for (int round = 0; round < 40; round++)
    {
        GameLetters letters(soft, typeface);
        letters.Prepare();
        letters.Prepare();
        size_t index = 0;
        // Every other time from the other end, which the thread reaches last. Sometimes the letters go away early.
        std::vector<std::pair<int, int>> order;
        for (int font = 0; font < int(letters.GetFonts().size()); font++)
            for (int cell = 0; cell < int(letters.GetFonts()[font].Cells.size()); cell++) order.push_back({font, cell});
        for (; index < order.size() / size_t(round % 4 + 1); index++)
        {
            const size_t at = round % 2 ? order.size() - 1 - index : index;
            std::vector<u8> picture = letters.Draw(order[at].first, order[at].second, 3);
            waited += picture.empty();
            while (picture.empty()) std::this_thread::yield(), picture = letters.Draw(order[at].first, order[at].second, 3);
            CHECK(picture == pictures[at], "letter %zu changed beside the thread", at);
        }
        const double start = Now();
        if (round % 4 == 3) { GameLetters gone(soft, typeface); gone.Prepare(); }
        left = std::max(left, Now() - start);
    }
    printf("beside the thread: %d letters came one moment later, %.1f ms to end it\n", waited, left);
}

struct Screen
{
    std::vector<u32> Planes = std::vector<u32>(GlyphFinder::Stride * GlyphFinder::Height);

    explicit Screen(u32 paper)
    {
        for (int y = 0; y < GlyphFinder::Height; y++)
        {
            for (int x = 0; x < GlyphFinder::Width; x++) Dot(x, y, paper);
            Planes[y * GlyphFinder::Stride + GlyphFinder::Width * 3] = 1 << 16;
        }
    }
    void Dot(int x, int y, u32 color)
    {
        if (x < 0 || y < 0 || x >= GlyphFinder::Width || y >= GlyphFinder::Height) return;
        Planes[y * GlyphFinder::Stride + x] = 0x01000000 | color;
        // The other two planes belong to the pixel as well, so they have to go with it.
        Planes[y * GlyphFinder::Stride + x + GlyphFinder::Width] = 0x20000000 | (color ^ 0x2A1503);
        Planes[y * GlyphFinder::Stride + x + GlyphFinder::Width * 2] = 0x07000000 | (color & 0x0F0F0F);
    }
    /// Writes cells of a font side by side. The colors are for the shades from 1 on. Returns how many letters have ink.
    int Write(const GameFont& font, int first, int count, int x, int y, const std::vector<u32>& colors)
    {
        int written = 0;
        for (int index = first; index < std::min(first + count, font.Count); index++)
        {
            int width = 0;
            for (int i = 0; i < font.Width * font.Height; i++)
                if (const u8 shade = font.Cell(index)[i])
                {
                    Dot(x + i % font.Width, y + i / font.Width, colors[shade - 1]);
                    width = std::max(width, i % font.Width + 1);
                }
            written += width > 0;
            x += width + 2;
        }
        return written;
    }
};

void FindOnScreens(const std::vector<GameFont>& expected)
{
    const GameLetters letters(expected);
    GlyphFinder finder(letters.GetFonts());
    std::vector<GlyphFinder::Letter> found;
    const auto look = [&](Screen& screen) {
        finder.Search(screen.Planes.data(), found);
        for (size_t i = 0; i < found.size(); i++) finder.Erase(screen.Planes.data(), i);
        return int(found.size());
    };

    // The colors of thin, soft and shadowed letters on light and on dark paper.
    const u32 light = 0x3E3E3E, dark = 0x100804;
    for (const bool night : {false, true})
    {
        const u32 paper = night ? dark : light, ink = night ? light : 0;
        const auto between = [&](int third) {
            u32 color = 0;
            for (int shift = 0; shift < 24; shift += 8)
            {
                const int from = int(paper >> shift & 63), to = int(ink >> shift & 63);
                color |= u32(from + (to - from) * third / 3) << shift;
            }
            return color;
        };
        const std::vector<u32> colors[] = {{ink}, {between(1), between(2), ink}, {ink, 0x202020}};
        for (int f = 0; f < 3; f++)
        {
            Screen page(paper), blank(paper);
            int written = 0, y = 4;
            // The first line starts with letters, so that every sign has a neighbor to belong to.
            for (int first = 0; first < expected[f].Count; first += 12, y += expected[f].Height + 3)
            {
                written += page.Write(expected[f], 0, 2, 4, y, colors[f]);
                written += page.Write(expected[f], first, 12, 40, y, colors[f]);
            }
            const int seen = look(page);
            CHECK(seen == written, "font %d on %s paper: %d of %d letters", f, night ? "dark" : "light", seen, written);
            CHECK(page.Planes == blank.Planes, "font %d: something of the letters stayed", f);
        }
    }
    {
        // Busy pictures are full of small shapes. One letter alone has to be a large one, and two of them help each other.
        const LetterFont font = GameLetters({expected[0]}).GetFonts()[0];
        GlyphFinder thin({font});
        int large = 0, small = 0;
        for (int index = 0; index < expected[0].Count; index++)
        {
            const u8* cell = expected[0].Cell(index);
            int ink = 0, left = 99, right = 0, top = 99, bottom = 0;
            for (int i = 0; i < expected[0].Width * expected[0].Height; i++)
                if (cell[i])
                {
                    const int x = i % expected[0].Width, y = i / expected[0].Width;
                    ink++, left = std::min(left, x), right = std::max(right, x), top = std::min(top, y), bottom = std::max(bottom, y);
                }
            if (ink < 8 || ink == (right - left + 1) * (bottom - top + 1)) continue;
            for (const int times : {1, 2})
            {
                Screen page(light);
                for (int i = 0; i < times; i++) page.Write(expected[0], index, 1, 40 + i * 9, 60, {0});
                thin.Search(page.Planes.data(), found);
                const size_t wanted = times == 1 && ink < 12 ? 0 : times;
                CHECK(found.size() == wanted, "%zu instead of %zu letters for %d times letter %d with %d pixels", found.size(), wanted, times, index, ink);
            }
            (ink < 12 ? small : large)++;
        }
        CHECK(small > 5 && large > 5, "only %d small and %d large letters", small, large);
    }
    {
        // A sign of another font that looks like two letters side by side. It is larger, so it takes their pixels first,
        // but has no neighbor of its own font. Then the letters get their turn, with help from those around them.
        const auto inked = [&](int index) { return std::count(expected[0].Cell(index), expected[0].Cell(index) + expected[0].Width * expected[0].Height, 1); };
        int first = 4;
        while (inked(first) + inked(first + 1) < 8 || inked(first) + inked(first + 1) > 11 || !inked(first) || !inked(first + 1)) first++;
        Screen sign(light);
        sign.Write(expected[0], first, 2, 0, 0, {0});
        LetterFont other;
        other.Cells = {{20, expected[0].Height}};
        for (int y = 0; y < expected[0].Height; y++)
            for (int x = 0; x < 20; x++) other.Pixels.push_back((sign.Planes[y * GlyphFinder::Stride + x] & 0xFFFFFF) == 0);
        GlyphFinder both({GameLetters({expected[0]}).GetFonts()[0], other});
        Screen page(light);
        const int written = page.Write(expected[0], first - 4, 10, 40, 20, {0});
        both.Search(page.Planes.data(), found);
        CHECK(int(found.size()) == written, "%zu of %d letters beside a sign that looks like two of them", found.size(), written);
        for (const auto& letter : found) CHECK(letter.Font == 0, "the sign was taken for a letter");
    }
    {
        // A faint pixel that no stroke touches is a part of the letter too. In the color of the ink it is something else.
        const std::string cell = "11111.." "1......" "111..2." "1......" "11111..";
        LetterFont font;
        font.Cells = {{7, 5}};
        font.Cover = {0.5f};
        for (const char pixel : cell) font.Pixels.push_back(pixel == '.' ? 0 : u8(pixel - '0'));
        GlyphFinder faint({font});
        for (const bool same : {false, true})
        {
            Screen page(light);
            for (int i = 0; i < 35; i++) if (cell[i] != '.') page.Dot(40 + i % 7, 60 + i / 7, cell[i] == '1' || same ? 0 : 0x1F1F1F);
            faint.Search(page.Planes.data(), found);
            CHECK(found.size() == (same ? 0 : 1), "%zu letters with a pixel in %s", found.size(), same ? "the color of the ink" : "its own color");
        }
    }
    {
        // Master brightness, as the DS applies it to every line. Red is the lowest byte before and the highest one after.
        const u32 ink = 0x003F10;
        const std::tuple<u32, u32, const char*> controls[] = {{0, 0x41FF00, "no"}, {1 << 14 | 8, 0x9EFF7D, "half more"},
            {1 << 14 | 31, 0xFFFFFF, "full"}, {2 << 14 | 8, 0x207D00, "half less"}, {2 << 14 | 16, 0x000000, "no light"}};
        for (const auto& [control, wanted, name] : controls)
        {
            Screen page(light);
            page.Write(expected[0], 0, 10, 4, 20, {ink});
            for (int y = 0; y < GlyphFinder::Height; y++) page.Planes[y * GlyphFinder::Stride + GlyphFinder::Width * 3] |= control;
            finder.Search(page.Planes.data(), found);
            CHECK(found.size() == 10 && found[0].Ink == wanted, "%s brightness: %zu letters in color %06X", name, found.size(), found.empty() ? 0 : found[0].Ink);
        }
    }
    {
        // The middle shades must lie between ink and paper. Three colors that have nothing to do with each other are a picture.
        Screen page(light);
        page.Write(expected[1], 0, 10, 4, 20, {0x00003F, 0x3F0000, 0x000000});
        CHECK(look(page) == 0, "a colorful letter was taken for a soft one");
    }
    {
        // Two fonts fit the same pixels. The one with the lower rank wins, whatever comes first.
        LetterFont first = GameLetters({expected[0]}).GetFonts()[0], second = first;
        first.Rank = 1;
        GlyphFinder ranked({first, second});
        Screen page(light);
        page.Write(expected[0], 0, 10, 4, 20, {0});
        ranked.Search(page.Planes.data(), found);
        CHECK(found.size() == 10, "%zu letters with two fonts", found.size());
        for (const auto& letter : found) CHECK(letter.Font == 1, "the font with the higher rank won");
    }
    {
        // On plain paper, a letter with a shadow also fits one without. Still the font with the lower rank wins.
        std::vector<LetterFont> fonts = GameLetters({expected[2], expected[0]}).GetFonts();
        for (LetterFont& font : fonts) font.Rank = 1;
        fonts.push_back(GameLetters({expected[0]}).GetFonts()[0]);
        GlyphFinder ranked(fonts), own({fonts[0], fonts[1]});
        for (const int written : {0, 2})
        {
            Screen page(light);
            page.Write(expected[written], 0, 10, 4, 20, {0, 0x202020});
            ranked.Search(page.Planes.data(), found);
            CHECK(found.size() == 10, "%zu letters with a pack", found.size());
            for (const auto& letter : found) CHECK(letter.Font == 2, "font %d took a letter of the pack", letter.Font);
            // Without a pack, the largest one wins, so that nothing of a shadow stays.
            own.Search(page.Planes.data(), found);
            CHECK(found.size() == 10, "%zu letters without a pack", found.size());
            for (const auto& letter : found) CHECK(letter.Font == 0, "a letter lost its shadow");
        }
    }
}

/// A search after a small change finds the same as one that looks at everything.
void FindAgain(const std::vector<GameFont>& expected)
{
    std::mt19937 random(5);
    const std::vector<LetterFont> fonts = GameLetters(expected).GetFonts();
    GlyphFinder finder(fonts);
    Screen page(0x3E3E3E), blank(0);
    std::vector<GlyphFinder::Letter> found, all;
    // The colors of thin, soft and shadowed letters on the paper, and of soft ones with many shades, which reach up most.
    const std::vector<u32> colors[] = {{0}, {0x292929, 0x151515, 0}, {0, 0x202020},
        {0x353535, 0x2C2C2C, 0x232323, 0x1B1B1B, 0x121212, 0x090909, 0}};
    size_t most = 0, least = 1000;
    const auto same = [&](const Screen& screen) {
        // The first screen only sees the changes. The second one was empty before.
        finder.Search(screen.Planes.data(), found, 0);
        finder.Search(blank.Planes.data(), all, 1);
        finder.Search(screen.Planes.data(), all, 1);
        return std::equal(found.begin(), found.end(), all.begin(), all.end(), [](const auto& a, const auto& b) {
            return std::tie(a.Font, a.Cell, a.X, a.Y, a.Ink, a.Shadow) == std::tie(b.Font, b.Cell, b.X, b.Y, b.Ink, b.Shadow);
        });
    };
    for (int index = 0; index < expected[3].Count; index++)
    {
        // The line below a letter counts too, because nothing of its ink may touch it.
        const GameFont& font = expected[3];
        const u8* cell = font.Cell(index);
        int last = font.Width * font.Height - 1;
        while (last >= 0 && cell[last] < 7) last--;
        if (last < 0) continue;
        Screen line(0x3E3E3E);
        line.Write(font, index, 1, 4, 60, colors[3]);
        line.Write(font, 0, 4, 6 + font.Width, 60, colors[3]);
        CHECK(same(line), "letter %d is not the same after a change", index);
        const size_t before = found.size();
        line.Dot(4 + last % font.Width, 61 + last / font.Width, 0);
        CHECK(same(line) && found.size() < before, "nobody saw the dot below letter %d", index);
    }
    for (int round = 0; round < 1500; round++)
    {
        const int x = int(random() % 230), y = int(random() % 200) - 8, font = int(random() % 4);
        const u32 color = random() % 4 ? 0x3E3E3E : 0;
        if (round % 4 == 0) page.Write(expected[font], int(random() % 60), 2 + int(random() % 8), x, y, colors[font]);
        else if (round % 4 == 1)
        {
            const int wide = 1 + int(random() % 60), high = 1 + int(random() % 12);
            for (int i = 0; i < wide * high; i++) page.Dot(x + i % wide, y + i / wide, color);
        }
        else if (!found.empty())
        {
            // A single pixel of a letter, or right beside it.
            const auto& letter = found[random() % found.size()];
            const auto& cell = fonts[letter.Font].Cells[letter.Cell];
            page.Dot(letter.X - 1 + int(random() % (cell.Width + 2)), letter.Y - 1 + int(random() % (cell.Height + 2)), color);
        }

        const bool right = same(page);
        CHECK(right, "round %d: %zu letters after a change, %zu in all", round, found.size(), all.size());
        if (!right) return;
        most = std::max(most, found.size()), least = std::min(least, found.size());
    }
    printf("1500 changes with %zu to %zu letters on the screen\n", least, most);
    CHECK(most > 30, "there were hardly any letters");
}

/// How long the parts take with a font as large as those of Japanese games.
void Measure()
{
    std::mt19937 random(11);
    GameFont font;
    font.Width = font.Height = 12;
    font.Count = 7000;
    font.Shades.resize(size_t(font.Count) * 144);
    // Random strokes: each letter has a few straight ones.
    for (int index = 0; index < font.Count; index++)
        for (int stroke = 0; stroke < 7; stroke++)
        {
            const bool upright = random() % 2;
            const int at = int(random() % 11), from = int(random() % 6), to = from + 3 + int(random() % 6);
            for (int i = from; i < std::min(to, 11); i++) font.Shades[size_t(index) * 144 + (upright ? i * 12 + at : at * 12 + i)] = 1;
        }
    double start = Now();
    GameLetters letters({font});
    const double sorting = Now() - start;
    start = Now();
    GlyphFinder finder(letters.GetFonts());
    const double preparing = Now() - start;
    printf("%d letters: sorted out in %.1f ms, finder ready in %.1f ms\n", letters.Count(), sorting, preparing);

    Screen text(0x3E3E3E), noise(0);
    for (int y = 2, first = 0; y < 180; y += 14, first += 18) text.Write(font, first, 18, 2, y, {0});
    for (int y = 0; y < GlyphFinder::Height; y++) for (int x = 0; x < GlyphFinder::Width; x++) noise.Dot(x, y, 0x030303 * (random() % 8));
    std::vector<GlyphFinder::Letter> found;
    const std::pair<const char*, Screen*> screens[] = {{"a page of text", &text}, {"noise in 8 colors", &noise}};
    const Screen blank(1);
    for (const auto& [name, screen] : screens)
    {
        double whole = 0, again = 0;
        for (int i = 0; i < 50; i++)
        {
            finder.Search(blank.Planes.data(), found);
            start = Now();
            finder.Search(screen->Planes.data(), found);
            whole += Now() - start;
            // A number on one line runs on.
            for (int x = 100; x < 140; x++) screen->Dot(x, 100 + i % 8, 0x010101 * (i % 60));
            start = Now();
            finder.Search(screen->Planes.data(), found);
            again += Now() - start;
        }
        printf("search in %s: %.2f ms, %zu letters, and %.2f ms after a small change\n", name, whole / 50, found.size(), again / 50);
    }
    start = Now();
    for (int i = 0; i < 200; i++) letters.Draw(0, i, 4);
    printf("one letter drawn: %.3f ms at 4x", (Now() - start) / 200);
    start = Now();
    for (int i = 0; i < 200; i++) letters.Draw(0, i, 8);
    printf(", %.3f ms at 8x\n", (Now() - start) / 200);
}
}

/// With the name of a part after the folder, only that part runs. test_letters.py runs several at the same time.
int main(int argc, char** argv)
{
    if (argc < 2) return 2;
    const std::string folder = argv[1], only = argc > 2 ? argv[2] : "";
    const auto rom = Load(folder + "/letters.rom"), facts = Load(folder + "/letters.txt");
    CHECK(rom.size() > 0x200 && !facts.empty(), "the files are missing");
    if (failures) return 1;
    const auto expected = Expected(facts);
    const auto part = [&](const char* name, const auto& run) {
        if (!only.empty() && only != name) return;
        const double start = Now();
        run();
        printf("%s: %s after %.1f s\n", name, failures ? "FAILED" : "passed", (Now() - start) / 1000);
    };
    part("read", [&] { ReadGoodFile(rom, expected); ReadMadeFiles(); });
    part("broken", [&] { ReadBrokenFiles(rom, expected); });
    part("sort", [&] { SortOut(expected); });
    part("draw", [&] { DrawLetters(expected); });
    part("typeface", [&] { ReadCharacters(rom); FitTypeface(); DrawTypeface(expected); });
    part("alphabet", [&] { DrawAlphabet(expected); });
    part("soft", [&] { FindStrokes(); DrawSoftLetters(expected); });
    part("thread", [&] { DrawBesideThread(expected); });
    part("find", [&] { FindOnScreens(expected); });
    part("again", [&] { FindAgain(expected); });
    part("measure", [&] { Measure(); });
    if (failures) printf("%d checks failed\n", failures);
    return failures != 0;
}

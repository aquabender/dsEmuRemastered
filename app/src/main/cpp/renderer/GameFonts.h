// Reads the fonts of a game from its file.
//
// DS games keep their letters as small pictures. Many use the format of Nintendo's own tools, NFTR. Animal
// Crossing has a simpler one in three files, which are recognized by how their sizes fit together. Both can be
// packed. Nothing here trusts a number from the file. No OpenGL and no emulator either.
#pragma once

#include <memory>
#include <stddef.h>
#include <vector>

#include "types.h"

namespace Twinleaf
{

using melonDS::u8;
using melonDS::u16;
using melonDS::u32;
using melonDS::u64;

struct GameFont
{
    /// The largest cell that counts as a letter, in DS pixels.
    static constexpr int MaxSide = 40;

    /// How a game numbers its characters. The values are those of NFTR.
    enum Encoding : u8 { Utf8, Utf16, ShiftJis, Windows1252 };

    /// The size of every cell in DS pixels.
    int Width = 0, Height = 0;
    int Count = 0;
    Encoding Numbers = Utf16;
    /// Which character each cell shows, or 0 if the file does not say.
    std::vector<u16> Characters;
    /// One byte for each pixel, line by line and cell by cell. 0 is clear, the others stand for a color each.
    std::vector<u8> Shades;

    [[nodiscard]] const u8* Cell(int index) const { return &Shades[size_t(index) * Width * Height]; }
};

/// Goes through a game file a few pieces at a time, so that no frame has to wait for it.
class FontReader
{
public:
    /// The file has to stay where it is until the reader is done or gone.
    FontReader(const u8* rom, size_t size);
    ~FontReader();

    /// Goes on for about this long. Returns true once there is nothing left to read.
    bool Continue(int microseconds);

    /// All fonts so far. The same font under another name counts once.
    std::vector<GameFont> Fonts;

private:
    struct Bytes
    {
        const u8* Data = nullptr;
        size_t Size = 0;

        [[nodiscard]] u32 U8(size_t at) const { return at < Size ? Data[at] : 0; }
        [[nodiscard]] u32 U16(size_t at) const { return U8(at) | U8(at + 1) << 8; }
        [[nodiscard]] u32 U32(size_t at) const { return U16(at) | U16(at + 2) << 16; }
        [[nodiscard]] bool Starts(const char* name) const;
        /// Empty if it is not completely inside.
        [[nodiscard]] Bytes Part(size_t at, size_t length) const;
        [[nodiscard]] Bytes From(size_t at) const { return at < Size ? Bytes{Data + at, Size - at} : Bytes(); }
    };

    using Memory = std::shared_ptr<std::vector<u8>>;

    /// Something that may be a font or hold some.
    struct Piece
    {
        Bytes Content;
        /// Keeps unpacked content alive.
        Memory Owner;
        int Depth = 0;
    };

    void ListFiles();
    void ListPlainFonts(Bytes names, Bytes files);
    void Look(const Piece& piece);
    void OpenArchive(const Piece& archive);
    void ReadNitroFont(Bytes file);
    [[nodiscard]] static std::vector<u16> ReadCharacters(const std::vector<Bytes>& maps, int count);
    void ReadPlainFont(Bytes head, Bytes widths, Bytes pictures);
    void Add(GameFont font, int bits, size_t cellBytes, Bytes pictures);
    [[nodiscard]] static std::vector<u8> Unpack(Bytes packed, size_t most);
    [[nodiscard]] static size_t UnpackedSize(Bytes packed);
    [[nodiscard]] static Bytes WithoutLabel(Bytes file);

    Bytes Rom;
    std::vector<Piece> Pieces;
    size_t PiecesLeft;
    bool Listed = false;
    /// How much may still be unpacked, and how many pixels of letters may still be kept.
    size_t UnpackLeft, PixelsLeft;
};

}

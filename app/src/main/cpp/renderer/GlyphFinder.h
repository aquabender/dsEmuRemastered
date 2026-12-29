// Finds the letters of known fonts on finished DS screens.
//
// Games draw text into tiles in many ways, but on screen a letter always has the same pixels.
// A letter counts only if every pixel of it has the expected color and nothing of the color of
// the ink touches it, so anything unusual keeps its original look. No OpenGL here.
#pragma once

#include <map>
#include <tuple>
#include <vector>

#include "types.h"

namespace Twinleaf
{

using melonDS::u8;
using melonDS::u16;
using melonDS::u32;
using melonDS::u64;

struct PackFont;

/// A font the way the finder sees it: which pixels of a letter have the same color.
struct LetterFont
{
    struct Cell { int Width, Height; };

    /// The letters of a pack are white, and their shadows are black.
    [[nodiscard]] static LetterFont From(const PackFont& font);

    std::vector<Cell> Cells;
    /// All cells one after the other, line by line. 0 is clear, 1 is ink, and every other color has a number from 2 on.
    std::vector<u8> Pixels;
    /// How much ink each of the other colors has, starting with number 2. They have to lie between the ink and
    /// whatever is behind the letter. 0 is for a color of its own, such as a shadow.
    std::vector<float> Cover;
    /// Where two fonts fit the same pixels, the lower one wins.
    int Rank = 0;
};

class GlyphFinder
{
public:
    /// One screen as the 2D engines hand it to the compositor: three planes of 256 pixels and a
    /// control word on each of 192 lines.
    static constexpr int Width = 256, Height = 192, Stride = Width * 3 + 1;

    struct Letter
    {
        int Font, Cell;
        /// Where the top left corner of its cell lies on the screen.
        int X, Y;
        /// Screen colors with master brightness applied, eight bits each, red lowest.
        /// The shadow is the first other color that is one of its own.
        u32 Ink, Shadow;
    };

    explicit GlyphFinder(const std::vector<LetterFont>& fonts);

    /// Lists the letters on one of the two screens. What the last search saw there is remembered, and only the lines
    /// around a change are searched again.
    void Search(const u32* planes, std::vector<Letter>& letters, int screen = 0);
    /// Paints a letter of the last search over with the background around it.
    void Erase(u32* planes, size_t letter);

private:
    struct Offset { signed char X, Y; };

    /// The shapes that start in the same way, and which pixels close below the anchor have to be ink or must not be.
    /// Most of them fail there. The last entries only fill the lists up to a multiple of Lanes.
    struct Bucket
    {
        static constexpr size_t Lanes = 8;

        std::vector<int> Shapes;
        std::vector<u32> Near, Known;
    };

    /// A glyph prepared for matching. Offsets and rows are relative to its anchor, the first
    /// pixel of its top row. Bit 31 of a row is the anchor column.
    struct Shape
    {
        int Font, Cell;
        int AnchorX, AnchorY;
        /// Rows start one above the anchor. Known covers the ink and everything touching it.
        std::vector<u64> Ink, Known;
        /// The columns that Known covers.
        int Left, Right;
        /// The other pixels are sorted by the number of their color, which is in Colors.
        std::vector<Offset> InkPixels, OtherPixels;
        std::vector<u8> Colors;
        /// Every pixel touching the letter, and for each ink and then other pixel the best of them.
        /// The second list is made when it is first needed.
        std::vector<Offset> Around, Background;
        /// Whether it can start a line of text, and whether it is distinctive enough alone.
        bool Strong, Distinct;

        [[nodiscard]] int Size() const { return int(InkPixels.size() + OtherPixels.size()); }
    };

    struct Match
    {
        int Shape, X, Y;
        u32 Ink, Shadow;
        int Slot = -1;
        /// Distance to the nearest strong letter on the same line, or -1 if it stands alone.
        int Support = -1;
    };

    /// The last picture of a screen and everything that looked like a letter there, line by line.
    struct View
    {
        std::vector<u32> Colors;
        std::vector<Match> Matches;
    };

    bool Prepare(const LetterFont& font, size_t firstPixel, int fontIndex, int cellIndex);
    void ReadColors(const u32* planes);
    void FindMatches();
    void SearchLine(int y);
    void TryShapes(const Bucket& bucket, int x, int y, u32 color);
    void TryShape(int index, int x, int y, u32 color);
    void Settle();
    size_t FillSlots();
    void FindSupport();
    /// Letters of the same line have the same font, height and color.
    [[nodiscard]] std::tuple<int, int, u32> LineOf(const Match& match) const;
    [[nodiscard]] bool Between(int font, u32 ink, const u32* others, const bool* present) const;

    /// The color of a pixel. All around the screen there is space enough for every letter, which is no ink.
    [[nodiscard]] const u32* At(int x, int y) const { return Corner + y * Across + x; }

    static constexpr int Side = 64, Ends = 80, Across = Width + Side * 2;

    std::vector<Shape> Shapes;
    /// For each font, see LetterFont::Cover and LetterFont::Rank.
    std::vector<std::vector<float>> Covers;
    std::vector<int> Ranks;
    std::vector<int> CellWidths, LineHeights, FirstCells;
    /// Shapes by the length of their first run and the pixels under it. Nearly every run on a
    /// screen is no letter, so a table answers for the short ones.
    std::map<u32, Bucket> Runs;
    std::vector<const Bucket*> ShortRuns;
    int LongestRun = 0;
    /// How many lines a letter reaches up and down from the one of its anchor.
    int Above = 1, Below = 1;

    View Views[2];
    /// The screen of the last search, its first pixel, and which of its lines had changed.
    View* Current = Views;
    u32* Corner = nullptr;
    bool Changed[Height] = {};
    std::vector<int> Owners;
    std::vector<Match> Matches;
};

}

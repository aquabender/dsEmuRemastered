// Finds the letters of a pack's fonts on finished DS screens.
//
// Games draw text into tiles in many ways, but on screen a letter always has the same pixels.
// A letter counts only if every pixel of it has one color and nothing of that color touches it,
// so anything unusual keeps its original look. No OpenGL here.
#pragma once

#include <map>
#include <vector>

#include "TexturePack.h"

namespace Twinleaf
{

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
        u32 Ink, Shadow;
    };

    explicit GlyphFinder(const std::vector<PackFont>& fonts);

    /// Lists the letters on a screen and paints them over with the background around them.
    void Search(u32* planes, std::vector<Letter>& letters);

private:
    struct Offset { signed char X, Y; };

    /// A glyph prepared for matching. Offsets and rows are relative to its anchor, the first
    /// pixel of its top row. Bit 31 of a row is the anchor column.
    struct Shape
    {
        int Font, Cell;
        int AnchorX, AnchorY;
        /// Rows start one above the anchor. Known covers the ink and everything touching it.
        std::vector<u64> Ink, Known;
        std::vector<Offset> InkPixels, ShadowPixels;
        /// Every pixel touching the letter, and for each ink and then shadow pixel the best of them.
        std::vector<Offset> Around, Background;
        /// Whether it can start a line of text, and whether it is distinctive enough alone.
        bool Strong, Distinct;

        [[nodiscard]] int Size() const { return int(InkPixels.size() + ShadowPixels.size()); }
    };

    struct Match
    {
        int Shape, X, Y;
        u32 Ink, Shadow;
        int Slot = -1;
        /// Distance to the nearest strong letter on the same line, or -1 if it stands alone.
        int Support = -1;
    };

    bool Prepare(const PackFont& font, int fontIndex, int cellIndex);
    void ReadColors(const u32* planes);
    void FindMatches();
    void TryShapes(const std::vector<int>& shapes, int x, int y, u32 color);
    void Settle();
    void PaintOver(u32* planes, const Match& match);

    std::vector<Shape> Shapes;
    std::vector<int> CellWidths, LineHeights, FirstCells;
    /// Shapes by the length of their first run and the pixels under it. Nearly every run on a
    /// screen is no letter, so a table answers for the short ones.
    std::map<u32, std::vector<int>> Runs;
    std::vector<const std::vector<int>*> ShortRuns;
    int LongestRun = 0;
    /// How far shapes reach from their anchors, including the pixels around them.
    int ReachLeft = 1, ReachRight = 1;

    std::vector<u32> Colors;
    std::vector<int> Owners;
    std::vector<Match> Matches;
};

}

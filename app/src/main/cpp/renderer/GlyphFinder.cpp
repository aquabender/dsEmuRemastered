#include "GlyphFinder.h"

#include <algorithm>
#include <stdlib.h>
#include <tuple>

namespace Twinleaf
{

namespace
{
/// Marks pixels that 3D takes part in, which cannot be plain text.
constexpr u32 NotInk = 0xFFFFFFFF;

/// Columns of a row window left and right of the anchor.
constexpr int Before = 31, After = 32;
constexpr int MaxRun = 24, ShortRun = 8;

u32 RunKey(int length, u32 below) { return u32(length) << 26 | below; }
u32 ShortKey(int length, u32 below) { return u32(length) << (ShortRun + 2) | below; }

/// Master brightness as the compositor applies it, then six bits to eight.
u32 Shown(u32 color, u32 control)
{
    const u32 mode = (control >> 14) & 3;
    const int amount = std::min<int>(control & 0x1F, 16);
    // The compositor writes red from the highest byte.
    u32 result = 0;
    for (int shift = 0; shift < 24; shift += 8)
    {
        int value = (color >> shift) & 0x3F;
        if (mode == 1) value += ((63 - value) * amount) >> 4;
        else if (mode == 2) value -= (value * amount + 15) >> 4;
        result |= u32(value << 2 | value >> 4) << (16 - shift);
    }
    return result;
}
}

GlyphFinder::GlyphFinder(const std::vector<PackFont>& fonts)
    : Colors(Width * Height), Owners(Width * Height)
{
    for (int font = 0; font < int(fonts.size()); font++)
    {
        FirstCells.push_back(int(CellWidths.size()));
        int height = 0;
        for (int cell = 0; cell < int(fonts[font].Cells.size()); cell++)
        {
            CellWidths.push_back(fonts[font].Cells[cell].Width);
            height = std::max(height, fonts[font].Cells[cell].Height);
            Prepare(fonts[font], font, cell);
        }
        LineHeights.push_back(height);
    }
    ShortRuns.resize(size_t(ShortRun + 1) << (ShortRun + 2));
    for (const auto& [key, shapes] : Runs)
        if (const int length = int(key >> 26); length <= ShortRun)
            ShortRuns[ShortKey(length, key & 0x3FFFFFF)] = &shapes;
}

bool GlyphFinder::Prepare(const PackFont& font, int fontIndex, int cellIndex)
{
    enum : u8 { Clear, Ink, Dark };
    const auto& cell = font.Cells[cellIndex];
    const int across = cell.Width + 2, down = cell.Height + 2;

    // The cell with a clear border, so neighbors can be looked at without checks.
    std::vector<u8> pixels(across * down, Clear);
    int left = -1, top = -1;
    for (int y = 0; y < cell.Height; y++)
        for (int x = 0; x < cell.Width; x++)
        {
            const u8* source = &font.Source.Pixels[((cell.Y + y) * font.Source.Width + cell.X + x) * 4];
            if (source[3] < 128) continue;
            const bool ink = source[0] >= 128;
            pixels[(y + 1) * across + x + 1] = ink ? Ink : Dark;
            if (ink && top < 0) left = x, top = y;
        }
    if (top < 0) return false;

    Shape shape;
    shape.Font = fontIndex;
    shape.Cell = cellIndex;
    shape.AnchorX = left;
    shape.AnchorY = top;
    const auto at = [&](int x, int y) -> u8 {
        x += left + 1;
        y += top + 1;
        return x < 0 || y < 0 || x >= across || y >= down ? u8(Clear) : pixels[y * across + x];
    };
    const auto touches = [&](int x, int y, bool any) {
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
                if (any ? at(x + dx, y + dy) != Clear : at(x + dx, y + dy) == Ink) return true;
        return false;
    };

    int last = 0, right = 0, leftmost = 0;
    for (int y = -top - 1; y <= cell.Height - top; y++)
        for (int x = -left - 1; x <= cell.Width - left; x++)
        {
            const Offset offset = {static_cast<signed char>(x), static_cast<signed char>(y)};
            if (at(x, y) == Ink)
            {
                shape.InkPixels.push_back(offset);
                last = y;
                leftmost = std::min(leftmost, x);
                right = std::max(right, x);
            }
            else if (at(x, y) == Dark) shape.ShadowPixels.push_back(offset);
            else if (touches(x, y, true)) shape.Around.push_back(offset);
        }
    // Too wide for the row window. No DS font comes close.
    if (leftmost <= -Before || right >= After) return false;

    for (int y = -1; y <= last + 1; y++)
    {
        u64 ink = 0, known = 0;
        for (int x = leftmost - 1; x <= right + 1; x++)
        {
            if (at(x, y) == Ink) ink |= 1ull << (x + Before);
            if (touches(x, y, false)) known |= 1ull << (x + Before);
        }
        shape.Ink.push_back(ink);
        shape.Known.push_back(known);
    }

    // Gradients usually run down the screen, so the best stand-in lies on the same line.
    const auto cost = [](Offset from, Offset to) { return abs(from.X - to.X) + abs(from.Y - to.Y) * 6; };
    for (const auto* list : {&shape.InkPixels, &shape.ShadowPixels})
        for (const Offset pixel : *list)
            shape.Background.push_back(*std::min_element(shape.Around.begin(), shape.Around.end(),
                [&](Offset a, Offset b) { return cost(pixel, a) < cost(pixel, b); }));

    const bool block = int(shape.InkPixels.size()) == (right - leftmost + 1) * (last + 1);
    shape.Strong = !block && shape.InkPixels.size() >= 8;
    shape.Distinct = !block && shape.InkPixels.size() >= 12;

    int length = 1;
    while (at(length, 0) == Ink) length++;
    if (length > MaxRun) return false;
    u32 below = 0;
    for (int x = -1; x <= length; x++) below |= u32(at(x, 1) == Ink) << (x + 1);

    auto& bucket = Runs[RunKey(length, below)];
    for (const int other : bucket)
    {
        // A look-alike such as O and 0. The same shape at another height in its cell is
        // kept, because the line it stands on tells a comma from an apostrophe.
        const Shape& known = Shapes[other];
        if (known.Font == fontIndex && known.AnchorX == shape.AnchorX && known.AnchorY == shape.AnchorY
            && known.Ink == shape.Ink && known.ShadowPixels.size() == shape.ShadowPixels.size())
            return false;
    }
    LongestRun = std::max(LongestRun, length);
    ReachLeft = std::max(ReachLeft, 1 - leftmost);
    ReachRight = std::max(ReachRight, right + 1);
    bucket.push_back(int(Shapes.size()));
    Shapes.push_back(std::move(shape));
    return true;
}

void GlyphFinder::ReadColors(const u32* planes)
{
    u32* out = Colors.data();
    for (int y = 0; y < Height; y++, planes += Stride)
    {
        const u32 display = (planes[Width * 3] >> 16) & 3;
        for (int x = 0; x < Width; x++)
        {
            const bool flat = display == 1 ? ((planes[Width * 2 + x] >> 24) & 0xF) == 7 : display != 0;
            *out++ = flat ? planes[x] & 0xFFFFFF : NotInk;
        }
    }
}

void GlyphFinder::FindMatches()
{
    Matches.clear();
    // Lines above and below the screen hold no ink.
    static const std::vector<u32> outside(Width, NotInk);
    for (int y = 0; y < Height; y++)
    {
        const u32* row = &Colors[y * Width];
        const u32* above = y ? row - Width : outside.data();
        const u32* under = y + 1 < Height ? row + Width : outside.data();
        for (int x = 0, end; x < Width; x = end)
        {
            const u32 color = row[x];
            end = x + 1;
            while (end < Width && row[end] == color) end++;
            const int length = end - x;
            if (color == NotInk || length > LongestRun) continue;

            const int from = std::max(x - 1, 0), to = std::min(end, Width - 1);
            bool top = true;
            for (int i = from; i <= to && top; i++) top = above[i] != color;
            if (!top) continue;

            u32 below = 0;
            for (int i = from; i <= to; i++) below |= u32(under[i] == color) << (i - x + 1);
            if (length <= ShortRun)
            {
                if (const auto* shapes = ShortRuns[ShortKey(length, below)]) TryShapes(*shapes, x, y, color);
            }
            else if (const auto found = Runs.find(RunKey(length, below)); found != Runs.end())
                TryShapes(found->second, x, y, color);
        }
    }
}

void GlyphFinder::TryShapes(const std::vector<int>& shapes, int x, int y, u32 color)
{
    // Which pixels around the anchor have its color, worked out one row at a time as needed.
    u64 window[80];
    int ready = 0;
    const auto row = [&](int index) {
        for (; ready <= index; ready++)
        {
            u64 bits = 0;
            const int line = y + ready - 1;
            if (line >= 0 && line < Height)
            {
                const u32* pixels = &Colors[line * Width];
                for (int i = std::max(x - ReachLeft, 0); i <= std::min(x + ReachRight, Width - 1); i++)
                    bits |= u64(pixels[i] == color) << (i - x + Before);
            }
            window[ready] = bits;
        }
        return window[index];
    };

    for (const int index : shapes)
    {
        const Shape& shape = Shapes[index];
        // The last pixel rules out most lookalikes, such as anything that starts like an i.
        const int lastX = x + shape.InkPixels.back().X, lastY = y + shape.InkPixels.back().Y;
        if (lastX < 0 || lastX >= Width || lastY >= Height || Colors[lastY * Width + lastX] != color) continue;
        bool same = true;
        for (int i = 0; i < int(shape.Ink.size()) && same; i++)
            same = (row(i) & shape.Known[i]) == shape.Ink[i];
        if (!same) continue;

        u32 shadow = 0;
        for (size_t i = 0; i < shape.ShadowPixels.size() && same; i++)
        {
            const int sx = x + shape.ShadowPixels[i].X, sy = y + shape.ShadowPixels[i].Y;
            const u32 found = sx < 0 || sy < 0 || sx >= Width || sy >= Height ? NotInk : Colors[sy * Width + sx];
            if (!i) shadow = found;
            same = found == shadow && found != NotInk && found != color;
        }
        if (same) Matches.push_back({index, x, y, color, shadow});
    }
}

/// Decides which matches are letters. Larger glyphs come first, so the dot of an i is no period.
void GlyphFinder::Settle()
{
    const auto lineOf = [this](const Match& match) {
        const Shape& shape = Shapes[match.Shape];
        return std::make_tuple(shape.Font, match.Y - shape.AnchorY, match.Ink);
    };

    // A period is one dot, which busy pictures are full of. Only lines with a real letter matter.
    std::vector<std::tuple<int, int, u32>> lines;
    for (const Match& match : Matches)
        if (Shapes[match.Shape].Strong) lines.push_back(lineOf(match));
    std::sort(lines.begin(), lines.end());
    Matches.erase(std::remove_if(Matches.begin(), Matches.end(), [&](const Match& match) {
        return lines.empty() || (!Shapes[match.Shape].Strong && !std::binary_search(lines.begin(), lines.end(), lineOf(match)));
    }), Matches.end());
    if (Matches.empty()) return;

    std::stable_sort(Matches.begin(), Matches.end(), [this](const Match& a, const Match& b) {
        return Shapes[a.Shape].Size() > Shapes[b.Shape].Size();
    });

    // Matches on exactly the same pixels share a slot. Only one of them will be used.
    std::fill(Owners.begin(), Owners.end(), -1);
    std::vector<int> slotSizes;
    for (Match& match : Matches)
    {
        const Shape& shape = Shapes[match.Shape];
        const auto owner = [&](Offset pixel) -> int& { return Owners[(match.Y + pixel.Y) * Width + match.X + pixel.X]; };
        const int slot = owner(shape.InkPixels[0]);
        bool fits = slot < 0 || slotSizes[slot] == shape.Size();
        for (const auto* list : {&shape.InkPixels, &shape.ShadowPixels})
            for (const Offset pixel : *list) fits = fits && owner(pixel) == slot;
        if (!fits) continue;
        match.Slot = slot;
        if (slot >= 0) continue;
        match.Slot = int(slotSizes.size());
        slotSizes.push_back(shape.Size());
        for (const auto* list : {&shape.InkPixels, &shape.ShadowPixels})
            for (const Offset pixel : *list) owner(pixel) = match.Slot;
    }

    // Walk along each line of text. Dots and dashes only count beside letters.
    std::vector<Match*> line;
    for (Match& match : Matches)
        if (match.Slot >= 0) line.push_back(&match);
    const auto cellX = [this](const Match* match) { return match->X - Shapes[match->Shape].AnchorX; };
    std::sort(line.begin(), line.end(), [&](const Match* a, const Match* b) {
        return std::make_pair(lineOf(*a), cellX(a)) < std::make_pair(lineOf(*b), cellX(b));
    });
    for (size_t start = 0, end; start < line.size(); start = end)
    {
        const int gap = LineHeights[Shapes[line[start]->Shape].Font];
        const auto width = [this](const Match* match) {
            const Shape& shape = Shapes[match->Shape];
            return CellWidths[FirstCells[shape.Font] + shape.Cell];
        };
        int strong = 0;
        bool distinct = false;
        int reach = cellX(line[start]);
        for (end = start; end < line.size() && lineOf(*line[end]) == lineOf(*line[start]) && cellX(line[end]) <= reach + gap; end++)
        {
            reach = std::max(reach, cellX(line[end]) + width(line[end]));
            strong += Shapes[line[end]->Shape].Strong;
            distinct |= Shapes[line[end]->Shape].Distinct;
        }
        if (strong < 2 && !distinct) continue;
        for (size_t i = start; i < end; i++)
        {
            int nearest = Shapes[line[i]->Shape].Strong ? Width : Width * 2;
            for (size_t j = start; j < end; j++)
                if (j != i && line[j]->Slot != line[i]->Slot && Shapes[line[j]->Shape].Strong)
                    nearest = std::min(nearest, abs(cellX(line[j]) - cellX(line[i])));
            line[i]->Support = nearest;
        }
    }

    // The match with the closest letters wins its slot.
    std::vector<const Match*> best(slotSizes.size(), nullptr);
    for (const Match& match : Matches)
        if (match.Slot >= 0 && match.Support >= 0
            && (!best[match.Slot] || match.Support < best[match.Slot]->Support))
            best[match.Slot] = &match;
    std::vector<Match> kept;
    for (const Match* match : best)
        if (match) kept.push_back(*match);
    Matches = std::move(kept);
}

void GlyphFinder::Search(u32* planes, std::vector<Letter>& letters)
{
    letters.clear();
    if (Shapes.empty()) return;
    ReadColors(planes);
    FindMatches();
    if (Matches.empty()) return;
    Settle();

    for (const Match& match : Matches)
    {
        const Shape& shape = Shapes[match.Shape];
        const u32 control = planes[match.Y * Stride + Width * 3];
        letters.push_back({shape.Font, shape.Cell, match.X - shape.AnchorX, match.Y - shape.AnchorY,
            Shown(match.Ink, control), Shown(match.Shadow, control)});
    }
    for (const Match& match : Matches) PaintOver(planes, match);
}

/// Replaces a letter with the background around it. Dithering repeats every two pixels, so a
/// pixel an even distance along the line is best, as long as it looks like that background.
void GlyphFinder::PaintOver(u32* planes, const Match& match)
{
    const Shape& shape = Shapes[match.Shape];
    const auto inside = [](int x, int y) { return x >= 0 && y >= 0 && x < Width && y < Height; };

    u32 nearby[8];
    int count = 0;
    for (const Offset offset : shape.Around)
    {
        const int x = match.X + offset.X, y = match.Y + offset.Y;
        if (count == 8 || !inside(x, y) || Owners[y * Width + x] >= 0) continue;
        const u32 color = Colors[y * Width + x];
        if (std::find(nearby, nearby + count, color) == nearby + count) nearby[count++] = color;
    }

    const size_t inks = shape.InkPixels.size();
    for (size_t i = 0; i < shape.Background.size(); i++)
    {
        const Offset pixel = i < inks ? shape.InkPixels[i] : shape.ShadowPixels[i - inks];
        const int x = match.X + pixel.X, y = match.Y + pixel.Y;
        int fromX = match.X + shape.Background[i].X, fromY = match.Y + shape.Background[i].Y;
        for (const int step : {-2, 2, -4, 4, -6, 6})
        {
            const int at = y * Width + x + step;
            if (!inside(x + step, y) || Owners[at] >= 0 || std::find(nearby, nearby + count, Colors[at]) == nearby + count) continue;
            fromX = x + step;
            fromY = y;
            break;
        }
        // Only a letter against the edge can miss here.
        if (!inside(fromX, fromY)) continue;
        const u32* from = planes + fromY * Stride + fromX;
        u32* to = planes + y * Stride + x;
        for (int plane = 0; plane < 3; plane++) to[plane * Width] = from[plane * Width];
    }
}

}

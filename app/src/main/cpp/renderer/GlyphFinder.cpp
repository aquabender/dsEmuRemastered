#include "GlyphFinder.h"

#include <algorithm>
#include <cmath>
#include <stdlib.h>
#include <tuple>

#include "TexturePack.h"

namespace Twinleaf
{

namespace
{
/// Marks pixels that 3D takes part in, which cannot be plain text.
constexpr u32 NotInk = 0xFFFFFFFF;

/// Columns of a row window left and right of the anchor.
constexpr int Before = 31, After = 32;
constexpr int MaxRun = 24, ShortRun = 8;
/// The part of the window that every shape is compared with first: eight columns of the lines below the anchor.
constexpr int NearLeft = 3, NearColumns = 8, NearLines = 4;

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

LetterFont LetterFont::From(const PackFont& font)
{
    LetterFont look;
    look.Cover = {0};
    for (const auto& cell : font.Cells)
    {
        look.Cells.push_back({cell.Width, cell.Height});
        for (int y = 0; y < cell.Height; y++)
            for (int x = 0; x < cell.Width; x++)
            {
                const u8* source = &font.Source.Pixels[((cell.Y + y) * font.Source.Width + cell.X + x) * 4];
                look.Pixels.push_back(source[3] < 128 ? 0 : source[0] >= 128 ? 1 : 2);
            }
    }
    return look;
}

GlyphFinder::GlyphFinder(const std::vector<LetterFont>& fonts)
    : Owners(Width * Height)
{
    for (View& view : Views) view.Colors.assign(size_t(Across) * (Height + Ends * 2), NotInk);
    for (int font = 0; font < int(fonts.size()); font++)
    {
        FirstCells.push_back(int(CellWidths.size()));
        Covers.push_back(fonts[font].Cover);
        Ranks.push_back(fonts[font].Rank);
        int height = 0;
        size_t pixel = 0;
        for (int index = 0; index < int(fonts[font].Cells.size()); index++)
        {
            const auto& cell = fonts[font].Cells[index];
            CellWidths.push_back(cell.Width);
            height = std::max(height, cell.Height);
            Prepare(fonts[font], pixel, font, index);
            pixel += size_t(cell.Width) * cell.Height;
        }
        LineHeights.push_back(height);
    }
    ShortRuns.resize(size_t(ShortRun + 1) << (ShortRun + 2));
    for (auto& [key, bucket] : Runs)
    {
        // Nothing fits these.
        while (bucket.Near.size() % Bucket::Lanes != 0) bucket.Near.push_back(1), bucket.Known.push_back(0);
        if (const int length = int(key >> 26); length <= ShortRun)
            ShortRuns[ShortKey(length, key & 0x3FFFFFF)] = &bucket;
    }
}

bool GlyphFinder::Prepare(const LetterFont& font, size_t firstPixel, int fontIndex, int cellIndex)
{
    enum : u8 { Clear, Ink };
    const auto& cell = font.Cells[cellIndex];
    const int across = cell.Width + 2, down = cell.Height + 2;

    // The cell with a clear border, so neighbors can be looked at without checks.
    std::vector<u8> pixels(across * down, Clear);
    int left = -1, top = -1;
    for (int y = 0; y < cell.Height; y++)
        for (int x = 0; x < cell.Width; x++)
        {
            const u8 color = font.Pixels[firstPixel + y * cell.Width + x];
            pixels[(y + 1) * across + x + 1] = color;
            if (color == Ink && top < 0) left = x, top = y;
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
    std::vector<std::pair<u8, Offset>> others;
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
            else if (at(x, y) != Clear) others.push_back({at(x, y), offset});
            else if (touches(x, y, true)) shape.Around.push_back(offset);
        }
    // Too large for the row window. No DS font comes close.
    if (leftmost <= -Before || right >= After || cell.Width >= Side || cell.Height > Ends - 2) return false;
    std::stable_sort(others.begin(), others.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& [color, offset] : others)
    {
        shape.Colors.push_back(color);
        shape.OtherPixels.push_back(offset);
    }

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

    const bool block = int(shape.InkPixels.size()) == (right - leftmost + 1) * (last + 1);
    shape.Strong = !block && shape.InkPixels.size() >= 8;
    shape.Distinct = !block && shape.InkPixels.size() >= 12;

    int length = 1;
    while (at(length, 0) == Ink) length++;
    if (length > MaxRun) return false;
    u32 below = 0;
    for (int x = -1; x <= length; x++) below |= u32(at(x, 1) == Ink) << (x + 1);

    auto& bucket = Runs[RunKey(length, below)];
    for (const int other : bucket.Shapes)
    {
        // A look-alike such as O and 0. The same shape at another height in its cell is
        // kept, because the line it stands on tells a comma from an apostrophe.
        const Shape& known = Shapes[other];
        if (known.Font == fontIndex && known.AnchorX == shape.AnchorX && known.AnchorY == shape.AnchorY
            && known.Ink == shape.Ink && known.Colors == shape.Colors)
            return false;
    }
    LongestRun = std::max(LongestRun, length);
    Below = std::max(Below, last + 1);
    for (const Offset offset : shape.OtherPixels) Above = std::max(Above, -offset.Y), Below = std::max<int>(Below, offset.Y);
    shape.Left = leftmost - 1;
    shape.Right = right + 1;
    u32 near = 0, nearKnown = 0;
    for (int line = 0; line < NearLines && line + 2 < int(shape.Ink.size()); line++)
    {
        const auto part = [&](u64 row) { return u32(row >> (Before - NearLeft) & ((1 << NearColumns) - 1)) << (line * NearColumns); };
        near |= part(shape.Ink[line + 2]);
        nearKnown |= part(shape.Known[line + 2]);
    }
    bucket.Near.push_back(near);
    bucket.Known.push_back(nearKnown);
    bucket.Shapes.push_back(int(Shapes.size()));
    Shapes.push_back(std::move(shape));
    return true;
}

void GlyphFinder::ReadColors(const u32* planes)
{
    for (int y = 0; y < Height; y++, planes += Stride)
    {
        u32* out = Corner + y * Across;
        const u32 display = (planes[Width * 3] >> 16) & 3;
        u32 changes = 0;
        for (int x = 0; x < Width; x++)
        {
            const bool flat = display == 1 ? ((planes[Width * 2 + x] >> 24) & 0xF) == 7 : display != 0;
            const u32 color = flat ? planes[x] & 0xFFFFFF : NotInk;
            changes |= out[x] ^ color;
            out[x] = color;
        }
        Changed[y] = changes != 0;
    }
}

/// Lists everything that looks like a letter, line by line. Far from a change, that is the same as before.
void GlyphFinder::FindMatches()
{
    Matches.clear();
    auto known = Current->Matches.begin();
    int change = 0;
    for (int y = 0; y < Height; y++)
    {
        const auto end = std::find_if(known, Current->Matches.end(), [y](const Match& match) { return match.Y != y; });
        change = std::max(change, y - Above);
        while (change < Height && !Changed[change]) change++;
        if (change < Height && change <= y + Below) SearchLine(y);
        else Matches.insert(Matches.end(), known, end);
        known = end;
    }
    Current->Matches = Matches;
}

/// Lists the letters whose first line of ink is this one.
void GlyphFinder::SearchLine(int y)
{
    const u32 *row = At(0, y), *above = At(0, y - 1), *under = At(0, y + 1);
    for (int x = 0, end; x < Width; x = end)
    {
        const u32 color = row[x];
        end = x + 1;
        while (end < Width && row[end] == color) end++;
        const int length = end - x;
        if (color == NotInk || length > LongestRun) continue;

        const int from = x - 1, to = end;
        bool top = true;
        for (int i = from; i <= to && top; i++) top = above[i] != color;
        if (!top) continue;

        u32 below = 0;
        for (int i = from; i <= to; i++) below |= u32(under[i] == color) << (i - x + 1);
        if (length <= ShortRun)
        {
            if (const auto* bucket = ShortRuns[ShortKey(length, below)]) TryShapes(*bucket, x, y, color);
        }
        else if (const auto found = Runs.find(RunKey(length, below)); found != Runs.end())
            TryShapes(found->second, x, y, color);
    }
}

void GlyphFinder::TryShapes(const Bucket& bucket, int x, int y, u32 color)
{
    u32 near = 0;
    for (int line = 0; line < NearLines; line++)
    {
        const u32* pixels = At(x - NearLeft, y + 1 + line);
        u32 bits = 0;
        for (int i = 0; i < NearColumns; i++) bits |= u32(pixels[i] == color) << i;
        near |= bits << (line * NearColumns);
    }

    for (size_t first = 0; first < bucket.Near.size(); first += Bucket::Lanes)
    {
        // Written so that the compiler can compare a whole group at once.
        u32 any = 0;
        for (size_t i = first; i < first + Bucket::Lanes; i++) any |= u32((near & bucket.Known[i]) == bucket.Near[i]);
        if (!any) continue;
        for (size_t i = first; i < first + Bucket::Lanes; i++)
            if ((near & bucket.Known[i]) == bucket.Near[i]) TryShape(bucket.Shapes[i], x, y, color);
    }
}

void GlyphFinder::TryShape(int index, int x, int y, u32 color)
{
    const Shape& shape = Shapes[index];
    // From below, because the lines close to the anchor have already been compared.
    for (int line = int(shape.Ink.size()) - 1; line >= 0; line--)
    {
        // Which pixels around the anchor have its color.
        const u32* pixels = At(x, y + line - 1);
        u64 bits = 0;
        for (int i = shape.Left; i <= shape.Right; i++) bits |= u64(pixels[i] == color) << (i + Before);
        if ((bits & shape.Known[line]) != shape.Ink[line]) return;
    }

    // Every other color of the font has to be one color here too, and not that of the ink.
    u32 others[256];
    bool present[256] = {};
    for (size_t i = 0; i < shape.OtherPixels.size(); i++)
    {
        const u32 found = *At(x + shape.OtherPixels[i].X, y + shape.OtherPixels[i].Y);
        const u8 number = shape.Colors[i];
        if (!present[number]) present[number] = true, others[number] = found;
        if (found != others[number] || found == NotInk || found == color) return;
    }
    if (!Between(shape.Font, color, others, present)) return;
    u32 shadow = 0;
    const auto& covers = Covers[shape.Font];
    for (size_t i = 0; i < covers.size(); i++)
        if (present[i + 2] && covers[i] == 0) { shadow = others[i + 2]; break; }
    Matches.push_back({index, x, y, color, shadow});
}

/// Whether the shades of a soft letter lie where they should, on the way from the ink to a color behind the letter.
bool GlyphFinder::Between(int font, u32 ink, const u32* others, const bool* present) const
{
    const auto& covers = Covers[font];
    int lightest = -1;
    for (size_t i = 0; i < covers.size(); i++)
        if (present[i + 2] && covers[i] > 0 && (lightest < 0 || covers[i] < covers[lightest])) lightest = int(i);
    if (lightest < 0) return true;
    for (size_t i = 0; i < covers.size(); i++)
    {
        if (!present[i + 2] || covers[i] == 0 || int(i) == lightest) continue;
        const float part = (1 - covers[i]) / (1 - covers[lightest]);
        for (int shift = 0; shift < 24; shift += 8)
        {
            const float from = float((ink >> shift) & 0x3F), to = float((others[lightest + 2] >> shift) & 0x3F);
            if (std::abs(from + (to - from) * part - float((others[i + 2] >> shift) & 0x3F)) > 12) return false;
        }
    }
    return true;
}

std::tuple<int, int, u32> GlyphFinder::LineOf(const Match& match) const
{
    const Shape& shape = Shapes[match.Shape];
    return std::make_tuple(shape.Font, match.Y - shape.AnchorY, match.Ink);
}

/// Decides which matches are letters. Larger glyphs come first, so the dot of an i is no period.
void GlyphFinder::Settle()
{
    // A period is one dot, which busy pictures are full of. Only lines with a real letter matter.
    std::vector<std::tuple<int, int, u32>> lines;
    for (const Match& match : Matches)
        if (Shapes[match.Shape].Strong) lines.push_back(LineOf(match));
    std::sort(lines.begin(), lines.end());
    Matches.erase(std::remove_if(Matches.begin(), Matches.end(), [&](const Match& match) {
        return lines.empty() || (!Shapes[match.Shape].Strong && !std::binary_search(lines.begin(), lines.end(), LineOf(match)));
    }), Matches.end());
    if (Matches.empty()) return;

    std::stable_sort(Matches.begin(), Matches.end(), [this](const Match& a, const Match& b) {
        return Shapes[a.Shape].Size() > Shapes[b.Shape].Size();
    });

    // A single letter can also look like one of another font, which takes its pixels but then has no neighbors.
    // Without that one, the right letter gets its turn.
    bool last = false;
    for (int round = 1; !last; round++)
    {
        // The font with the lowest rank wins the slot, then the largest match, then the one with the closest letters.
        std::vector<const Match*> best(FillSlots(), nullptr);
        FindSupport();
        const auto order = [this](const Match& match) {
            return std::make_tuple(Ranks[Shapes[match.Shape].Font], -Shapes[match.Shape].Size(), match.Support);
        };
        for (const Match& match : Matches)
            if (match.Slot >= 0 && match.Support >= 0 && (!best[match.Slot] || order(match) < order(*best[match.Slot])))
                best[match.Slot] = &match;

        std::vector<Match> kept;
        last = round == 4 || std::find(best.begin(), best.end(), nullptr) == best.end();
        for (const Match& match : Matches)
            if (last ? match.Slot >= 0 && best[match.Slot] == &match : match.Slot < 0 || best[match.Slot]) kept.push_back(match);
        Matches = std::move(kept);
    }
}

/// Gives every pixel to the largest match. Matches with exactly the same ink share a slot, and only one of them will be
/// used. On plain paper, those are a letter and the same one with a shadow, which has the color of the paper there.
/// Returns how many slots there are.
size_t GlyphFinder::FillSlots()
{
    std::fill(Owners.begin(), Owners.end(), -1);
    // How many pixels of ink a slot has, and their color.
    std::vector<std::pair<size_t, u32>> slots;
    for (Match& match : Matches)
    {
        match.Slot = match.Support = -1;
        const Shape& shape = Shapes[match.Shape];
        const auto owner = [&](Offset pixel) -> int& { return Owners[(match.Y + pixel.Y) * Width + match.X + pixel.X]; };
        const int slot = owner(shape.InkPixels[0]);
        const auto ink = std::make_pair(shape.InkPixels.size(), match.Ink);
        bool fits = slot < 0 || slots[slot] == ink;
        for (const auto* list : {&shape.InkPixels, &shape.OtherPixels})
            for (const Offset pixel : *list) fits = fits && owner(pixel) == slot;
        if (!fits) continue;
        match.Slot = slot;
        if (slot >= 0) continue;
        match.Slot = int(slots.size());
        slots.push_back(ink);
        for (const auto* list : {&shape.InkPixels, &shape.OtherPixels})
            for (const Offset pixel : *list) owner(pixel) = match.Slot;
    }
    return slots.size();
}

/// Walks along each line of text. Dots and dashes only count beside letters.
void GlyphFinder::FindSupport()
{
    std::vector<Match*> line;
    for (Match& match : Matches)
        if (match.Slot >= 0) line.push_back(&match);
    const auto cellX = [this](const Match* match) { return match->X - Shapes[match->Shape].AnchorX; };
    std::sort(line.begin(), line.end(), [&](const Match* a, const Match* b) {
        return std::make_pair(LineOf(*a), cellX(a)) < std::make_pair(LineOf(*b), cellX(b));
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
        for (end = start; end < line.size() && LineOf(*line[end]) == LineOf(*line[start]) && cellX(line[end]) <= reach + gap; end++)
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
}

void GlyphFinder::Search(const u32* planes, std::vector<Letter>& letters, int screen)
{
    letters.clear();
    Matches.clear();
    if (Shapes.empty()) return;
    Current = &Views[screen];
    Corner = &Current->Colors[Ends * Across + Side];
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
}

/// Dithering repeats every two pixels, so a pixel an even distance along the line is best to fill a gap with,
/// as long as it looks like the background around the letter.
void GlyphFinder::Erase(u32* planes, size_t letter)
{
    const Match& match = Matches[letter];
    Shape& shape = Shapes[match.Shape];
    const auto inside = [](int x, int y) { return x >= 0 && y >= 0 && x < Width && y < Height; };
    if (shape.Background.empty())
    {
        // Gradients usually run down the screen, so the best stand-in lies on the same line.
        const auto cost = [](Offset from, Offset to) { return abs(from.X - to.X) + abs(from.Y - to.Y) * 6; };
        for (const auto* list : {&shape.InkPixels, &shape.OtherPixels})
            for (const Offset pixel : *list)
                shape.Background.push_back(*std::min_element(shape.Around.begin(), shape.Around.end(),
                    [&](Offset a, Offset b) { return cost(pixel, a) < cost(pixel, b); }));
    }

    u32 nearby[8];
    int count = 0;
    for (const Offset offset : shape.Around)
    {
        const int x = match.X + offset.X, y = match.Y + offset.Y;
        if (count == 8 || !inside(x, y) || Owners[y * Width + x] >= 0) continue;
        const u32 color = *At(x, y);
        if (std::find(nearby, nearby + count, color) == nearby + count) nearby[count++] = color;
    }

    const size_t inks = shape.InkPixels.size();
    for (size_t i = 0; i < shape.Background.size(); i++)
    {
        const Offset pixel = i < inks ? shape.InkPixels[i] : shape.OtherPixels[i - inks];
        const int x = match.X + pixel.X, y = match.Y + pixel.Y;
        int fromX = match.X + shape.Background[i].X, fromY = match.Y + shape.Background[i].Y;
        for (const int step : {-2, 2, -4, 4, -6, 6})
        {
            if (!inside(x + step, y) || Owners[y * Width + x + step] >= 0
                || std::find(nearby, nearby + count, *At(x + step, y)) == nearby + count) continue;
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

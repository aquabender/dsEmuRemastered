#include "WideGeometry.h"

#include <algorithm>
#include <cmath>

namespace Twinleaf::WideGeometry
{
using namespace melonDS;

namespace
{
constexpr int Fraction = 16; // positions in the hi-res format have four more bits

/// The border of the wide view for a corner with this W, rounded outwards.
s64 border(s64 w) { return (w * Width + Lcd - 1) / Lcd; }

/// How an attribute changes from left to right at a corner of a flat polygon.
template <typename Value> double slope(const Vertex* corners, int count, int at, Value value)
{
    const auto x = [&](int i) { return double(corners[i].Position[0]); };
    const auto y = [&](int i) { return double(corners[i].Position[1]); };

    // The best answer comes from the corner at the other end of the same edge.
    const double pixel = corners[at].Position[3] / 96.;
    for (int i = 0; i < count; i++)
        if (std::abs(y(i) - y(at)) < pixel && std::abs(x(i) - x(at)) > pixel)
            return (value(i) - value(at)) / (x(i) - x(at));

    for (int i = 0; i < count; i++) for (int j = i + 1; j < count; j++)
    {
        if (i == at || j == at) continue;
        const double x1 = x(i) - x(at), y1 = y(i) - y(at), x2 = x(j) - x(at), y2 = y(j) - y(at);
        const double area = x1 * y2 - x2 * y1;
        if (std::abs(area) > pixel * pixel)
            return ((value(i) - value(at)) * y2 - (value(j) - value(at)) * y1) / area;
    }
    return 0;
}
}

bool IsPlain(const Vertex* corners, int count, u32 texture)
{
    if (!HasTexture(texture)) return true;
    for (int i = 0; i < count; i++) for (int axis = 0; axis < 2; axis++)
        if (std::abs(slope(corners, count, i, [&](int j) { return double(corners[j].TexCoords[axis]); })) * corners[i].Position[3] >= 1) return false;
    return true;
}

Kind Prepare(Vertex* corners, int count, bool perspective, u32 texture, u32& moved)
{
    moved = 0;
    const s64 w = corners[0].Position[3];

    bool upright = true, level = true;
    s64 low = corners[0].Position[0], high = low;
    for (int i = 0; i < count; i++)
    {
        const Vertex& corner = corners[i];
        upright = upright && corner.Position[3] == w;
        level = level && corner.Position[2] == corners[0].Position[2];
        low = std::min<s64>(low, corner.Position[0]);
        high = std::max<s64>(high, corner.Position[0]);
    }
    if (!upright || !level || w <= 0) return Kind::World;

    // A picture that faces the camera is a part of the world too, unless it fits the LCD exactly.
    // Without perspective it may also be larger, because it cannot be the side of a box.
    const s64 slack = perspective ? w / 64 : w / 128;
    const bool left = low <= -w + slack, right = high >= w - slack;
    if (perspective && (!left || !right || low < -w - slack || high > w + slack)) return Kind::World;
    // A plain area is enough to reach one border. Many games surround a hole with four of them, for
    // a picture that closes in a circle.
    if (!(left && right) && !((left || right) && IsPlain(corners, count, texture))) return Kind::Overlay;

    Vertex before[10];
    std::copy(corners, corners + count, before);
    const s64 edge = border(w);
    for (int i = 0; i < count; i++)
    {
        Vertex& corner = corners[i];
        const s64 x = corner.Position[0];
        // Something narrow has all corners at one border, and only the outer ones move.
        const bool outerLeft = x <= -w + slack && x - low <= high - x, outerRight = x >= w - slack && high - x <= x - low;
        const s64 target = outerLeft ? std::min(x, -edge) : outerRight ? std::max(x, edge) : x;
        if (target == x) continue;

        const double distance = double(target - x);
        for (int channel = 0; channel < 3; channel++)
        {
            const double change = distance * slope(before, count, i, [&](int j) { return double(before[j].Color[channel]); });
            if (std::abs(change) >= 1) corner.Color[channel] = std::clamp(s32(std::lround(corner.Color[channel] + change)), 0, 0x1FFFF) | 0xFFF;
        }
        for (int axis = 0; axis < 2; axis++)
        {
            const double change = distance * slope(before, count, i, [&](int j) { return double(before[j].TexCoords[axis]); });
            corner.TexCoords[axis] = s16(std::clamp(std::lround(corner.TexCoords[axis] + change), -32768l, 32767l));
        }
        corner.Position[0] = s32(target);
        moved |= 1u << i;
    }
    return Kind::Backdrop;
}

u32 MirrorFlags(const Vertex* corners, int count, u32 texture)
{
    u32 flags = 0;
    for (int axis = 0; axis < 2; axis++)
    {
        const int size = (8 << (texture >> (20 + 3 * axis) & 7)) * Fraction;
        const u32 repeat = 1u << (16 + axis), flip = 1u << (18 + axis);
        // On the LCD nothing may change, so none of it can be beyond the end already.
        const bool inside = std::all_of(corners, corners + count, [&](const Vertex& corner)
            { return corner.TexCoords[axis] >= 0 && corner.TexCoords[axis] <= size; });
        if (inside && !(texture & repeat)) flags |= repeat | flip;
    }
    return flags;
}

bool IsSolid(u32 texture, int s, int t, const std::function<u8(u32 address)>& read)
{
    const auto texel = [&](int at, int axis)
    {
        const int size = 8 << (texture >> (20 + 3 * axis) & 7);
        at >>= 4;
        if (!(texture >> (16 + axis) & 1)) return std::clamp(at, 0, size - 1);
        const bool back = (texture >> (18 + axis) & 1) && (at & size);
        return back ? size - 1 - (at & (size - 1)) : at & (size - 1);
    };
    const u32 x = texel(s, 0), y = texel(t, 1), width = 8 << (texture >> 20 & 7), start = (texture & 0xFFFF) << 3;
    const u32 at = y * width + x;
    const auto bits = [&](int count) { return read(start + at * count / 8) >> (at * count % 8) & ((1 << count) - 1); };
    const bool holes = texture >> 29 & 1; // the first color of a palette is a hole
    switch (texture >> 26 & 7)
    {
    case 1: return bits(8) >> 5 == 7;
    case 2: return !holes || bits(2) != 0;
    case 3: return !holes || bits(4) != 0;
    case 4: return !holes || bits(8) != 0;
    case 5:
    {
        // Blocks of 4 by 4 texels. The highest bit of a block's palette number says what color 3 is.
        const u32 block = start + (y & ~3) * (width >> 2) + (x & ~3);
        const u32 palette = 0x20000 + ((block & 0x1FFFC) >> 1) + (block >= 0x40000 ? 0x10000 : 0);
        return (read(block + (y & 3)) >> (x & 3) * 2 & 3) != 3 || read(palette + 1) >> 7;
    }
    case 6: return bits(8) >> 3 == 31;
    case 7: return read(start + at * 2 + 1) >> 7;
    default: return true;
    }
}

int ReachBeyond(const Vertex* corners, int count, bool right, const std::function<bool(int s, int t)>& solid)
{
    const s64 w = corners[0].Position[3];
    // Counted from the middle of the LCD towards this border.
    const auto outwards = [&](const Vertex& corner) { return right ? s64(corner.Position[0]) : -s64(corner.Position[0]); };
    s64 edge = outwards(corners[0]);
    double middle[2] = {};
    for (int i = 0; i < count; i++)
    {
        edge = std::max(edge, outwards(corners[i]));
        for (int axis = 0; axis < 2; axis++) middle[axis] += double(corners[i].TexCoords[axis]) / count;
    }
    if (edge < w - w / 64) return -1;

    constexpr int Steps = 16;
    int points = 0, found = 0;
    for (int i = 0; i < count; i++)
    {
        const Vertex &a = corners[i], &b = corners[(i + 1) % count];
        if (std::min(outwards(a), outwards(b)) < edge - w / 64) continue; // not the outer edge
        for (int step = 0; step < Steps; step++)
        {
            int at[2];
            for (int axis = 0; axis < 2; axis++)
            {
                const double place = a.TexCoords[axis] + (b.TexCoords[axis] - a.TexCoords[axis]) * (step + .5) / Steps;
                at[axis] = int(std::floor(place + (middle[axis] - place) / 64)); // a little inside
            }
            points++;
            found += solid(at[0], at[1]);
        }
    }
    if (points == 0 || found * 2 < points) return -1;
    return int(std::clamp<s64>((edge - w) * Lcd / 2 / w, 0, Side));
}

std::array<Reach, 192> EndsOf(const Cover* covers, int count)
{
    std::array<Reach, 192> hidden, ends;
    hidden.fill({-1, -1});
    for (int i = 0; i < count; i++) for (int y = std::max(covers[i].Top, 0); y < std::min(covers[i].Bottom, 192); y++)
        hidden[y] = {std::max(hidden[y].Left, covers[i].Left), std::max(hidden[y].Right, covers[i].Right)};

    constexpr int Enough = 128; // lines
    for (int Reach::* side : {&Reach::Left, &Reach::Right})
    {
        if (std::count_if(hidden.begin(), hidden.end(), [&](const Reach& line) { return line.*side >= 0; }) < Enough) continue;
        for (int y = 0; y < 192; y++)
            if (hidden[y].*side >= 0) ends[y].*side = hidden[y].*side;
    }
    return ends;
}

// FinalColor has no meaning before a polygon is finished, so it can carry the exact X over the cut.

void Squeeze(Vertex* corners, int count)
{
    for (int i = 0; i < count; i++)
    {
        s32& x = corners[i].Position[0];
        corners[i].FinalColor[0] = x;
        x = s32(s64(x) * Lcd / Width);
    }
}

void Unsqueeze(Vertex* corners, int count)
{
    for (int i = 0; i < count; i++)
    {
        s32& x = corners[i].Position[0];
        const s32 w = corners[i].Position[3];
        // The cut puts new corners exactly on the border. Every other corner is still the old one.
        if (x == w) x = s32(border(w));
        else if (x == -w) x = -s32(border(w));
        else x = corners[i].FinalColor[0];
    }
}

void Place(Vertex& corner, const u32* viewport)
{
    const s64 w = corner.Position[3], x = corner.Position[0];
    if (w == 0) return;

    // As in the core, but X can be negative here.
    const s64 above = (x + w) * viewport[4] * Fraction, below = 2 * w;
    s64 at = above >= 0 ? above / below : -((-above + below - 1) / below);
    at += (viewport[0] + Side) * Fraction;
    if (IsFull(viewport)) at = std::clamp<s64>(at, 0, Width * Fraction);
    corner.HiresPosition[0] = s32(at);

    // On the LCD the core's own number stays. It rounds a little differently.
    if (x < -w || x > w) corner.FinalPosition[0] = (s32(at / Fraction) - Side) & 0x1FF;
}

u64 Bands(const Vertex* corners, int count)
{
    int left = Width * Fraction, right = 0, top = 192, bottom = 0;
    for (int i = 0; i < count; i++)
    {
        left = std::min(left, corners[i].HiresPosition[0]);
        right = std::max(right, corners[i].HiresPosition[0]);
        top = std::min(top, corners[i].FinalPosition[1]);
        bottom = std::max(bottom, corners[i].FinalPosition[1]);
    }
    if (top >= bottom || top >= 192) return 0;

    // Something that only touches a side does not count.
    constexpr int Lines = 8, Enough = 8 * Fraction;
    const u64 bands = (2ull << std::min(bottom - 1, 191) / Lines) - (1ull << top / Lines);
    u64 result = 0;
    if (std::min(right, Side * Fraction) - left >= Enough) result |= bands;
    if (right - std::max(left, (Side + Lcd) * Fraction) >= Enough) result |= bands << 24;
    return result;
}

void Convert(Vertex* corners, int count, bool wide)
{
    for (int i = 0; i < count; i++)
    {
        s32& hires = corners[i].HiresPosition[0];
        s32& final = corners[i].FinalPosition[0];
        // Both numbers name the same place, so their distance tells the format. It is 0 or Side.
        const int distance = (hires / Fraction - final) & 0x1FF;
        const bool isWide = distance > Side / 2 && distance < Side * 2;
        if (isWide == wide) continue;
        if (wide) hires += Side * Fraction;
        else
        {
            hires = std::clamp(hires - Side * Fraction, 0, Lcd * Fraction);
            final = hires / Fraction;
        }
    }
}
}

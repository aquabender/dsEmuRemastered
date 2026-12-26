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

/// Whether a flat polygon looks the same from left to right.
bool isPlain(const Vertex* corners, int count, u32 texture)
{
    if (!HasTexture(texture)) return true;
    for (int i = 0; i < count; i++) for (int axis = 0; axis < 2; axis++)
        if (std::abs(slope(corners, count, i, [&](int j) { return double(corners[j].TexCoords[axis]); })) * corners[i].Position[3] >= 1) return false;
    return true;
}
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
    if (!(left && right) && !((left || right) && isPlain(corners, count, texture))) return Kind::Overlay;

    Vertex before[10];
    std::copy(corners, corners + count, before);
    const s64 edge = border(w);
    for (int i = 0; i < count; i++)
    {
        Vertex& corner = corners[i];
        const s64 x = corner.Position[0];
        const s64 target = x <= -w + slack ? std::min(x, -edge) : x >= w - slack ? std::max(x, edge) : x;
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

Reach GetReach(const Vertex* corners, int count)
{
    const s64 w = corners[0].Position[3];
    s64 low = 0, high = 0;
    for (int i = 0; i < count; i++)
    {
        low = std::min<s64>(low, corners[i].Position[0]);
        high = std::max<s64>(high, corners[i].Position[0]);
    }
    const auto pixels = [&](s64 beyond) { return int(std::clamp<s64>(beyond * Lcd / 2 / w, 0, Side)); };
    return {pixels(-low - w), pixels(high - w)};
}

bool HasSolidEdges(const Vertex* corners, int count, const std::function<bool(int s, int t)>& solid)
{
    double middle[2] = {};
    for (int i = 0; i < count; i++) for (int axis = 0; axis < 2; axis++) middle[axis] += double(corners[i].TexCoords[axis]) / count;

    constexpr int Steps = 16;
    int points = 0, found = 0;
    const s32 w = corners[0].Position[3];
    for (int i = 0; i < count; i++)
    {
        const Vertex &a = corners[i], &b = corners[(i + 1) % count];
        // Only the edges that go up or down at a border of the LCD or beyond.
        const bool left = a.Position[0] < 0 && b.Position[0] < 0, right = a.Position[0] > 0 && b.Position[0] > 0;
        if (!(left || right) || std::abs(a.Position[0] - b.Position[0]) > w / 64) continue;
        for (int step = 0; step < Steps; step++)
        {
            int at[2];
            for (int axis = 0; axis < 2; axis++)
            {
                const double edge = a.TexCoords[axis] + (b.TexCoords[axis] - a.TexCoords[axis]) * (step + .5) / Steps;
                at[axis] = int(std::floor(edge + (middle[axis] - edge) / 64)); // a little inside
            }
            points++;
            found += solid(at[0], at[1]);
        }
    }
    return points > 0 && found * 2 >= points;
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

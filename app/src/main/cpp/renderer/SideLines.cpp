#include "SideLines.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace Twinleaf
{
namespace
{
constexpr int Lcd = 256;
constexpr uint32_t PureBackdrop = 0x20; // marks a pixel without any layer
constexpr uint32_t Color = 0x3F3F3F;

int mode(uint32_t effect) { return effect >> 24 & 0xF; }
SidePixel flat(uint32_t color) { return {color, 0, uint32_t(SidePixel::Flat) << 24}; }

struct Point { double X, Y; };

/// The circle that is closest to some points, or one without a size if there is none.
struct Circle
{
    double X = 0, Y = 0, Radius = 0;

    explicit Circle(const std::vector<Point>& points)
    {
        // Least squares for x * x + y * y = a * x + b * y + c.
        double xx = 0, xy = 0, yy = 0, x = 0, y = 0, n = double(points.size()), xz = 0, yz = 0, z = 0;
        for (const Point& at : points)
        {
            const double square = at.X * at.X + at.Y * at.Y;
            xx += at.X * at.X, xy += at.X * at.Y, yy += at.Y * at.Y, x += at.X, y += at.Y;
            xz += at.X * square, yz += at.Y * square, z += square;
        }
        const auto det = [](double a, double b, double c, double d, double e, double f, double g, double h, double i)
        {
            return a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
        };
        const double whole = det(xx, xy, x, xy, yy, y, x, y, n);
        if (std::abs(whole) < 1) return; // all in one line
        X = det(xz, xy, x, yz, yy, y, z, y, n) / whole / 2;
        Y = det(xx, xz, x, xy, yz, y, x, z, n) / whole / 2;
        Radius = std::sqrt(std::max(0.0, det(xx, xy, xz, xy, yy, yz, x, y, z) / whole + X * X + Y * Y));
    }

    /// Whether a point is on it, give or take two pixels.
    bool Has(const Point& at) const { return std::abs(std::hypot(at.X - X, at.Y - Y) - Radius) <= 2; }
};
}

SideLine ReadSides(const uint32_t* line)
{
    SideLine result;
    result.Left.Pixel = result.Right.Pixel = flat(0);
    // Not made of layers. The LCD is off or shows a picture from memory.
    if ((line[Lcd * 3] >> 16 & 3) != 1) return result;

    const uint32_t *top = line, *below = line + Lcd, *effect = line + Lcd * 2;
    const auto at = [&](int x) { return SidePixel{top[x], below[x], effect[x]}; };

    // A tint or a fade covers most of the line with one color. Find it as the majority.
    int overlays = 0, common = 0, votes = 0;
    bool uniform = true;
    for (int x = 0; x < Lcd; x++)
    {
        const int kind = mode(effect[x]);
        result.Live = result.Live || kind <= SidePixel::Blend;
        result.Lit = result.Lit || (kind <= SidePixel::Blend && (below[x] & Color) != 0);
        uniform = uniform && ((top[x] ^ top[0]) & 0xFFFFFF) == 0;
        if (kind != SidePixel::Overlay) continue;
        overlays++;
        const bool same = top[x] == top[common] && effect[x] == effect[common];
        if (votes == 0) common = x, votes = 1;
        else votes += same ? 1 : -1;
    }
    bool tinted = false;
    if (overlays >= Lcd / 2)
    {
        int same = 0;
        for (int x = 0; x < Lcd; x++) same += top[x] == top[common] && effect[x] == effect[common];
        tinted = same >= Lcd / 2;
    }
    const uint32_t mirror = overlays >= Lcd * 3 / 4 ? SidePixel::MirrorOverlay : 0;
    result.Covered = tinted || mirror;

    const auto read = [&](SideEnd& end, int border, int step)
    {
        // Nothing is here, or a window shows black here instead of the world. The world goes on beside
        // the LCD if a window only trims its border a little.
        const auto empty = [&](int x)
        {
            return mode(effect[x]) > SidePixel::Blend
                && (top[x] >> 24 == PureBackdrop || (effect[x] & SidePixel::Windowed && !(top[x] & Color)));
        };
        int trimmed = 0;
        while (trimmed < Lcd && empty(border + trimmed * step)) trimmed++;
        end.Closed = uint8_t(std::min(trimmed, 255));
        end.Cut = trimmed > 0 && trimmed < Lcd && mode(effect[border + trimmed * step]) <= SidePixel::Blend;
        const bool closed = trimmed > SideEnd::MaxHidden;
        if (!closed && mode(effect[border + trimmed * step]) <= SidePixel::Blend)
        {
            end.Hidden = uint8_t(trimmed);
            border += trimmed * step;
        }

        const int kind = mode(effect[border]);
        const bool world = kind <= SidePixel::Blend;
        int visible = 0;
        while (visible <= SideEnd::MaxHidden && mode(effect[border + visible * step]) <= SidePixel::Blend) visible++;
        end.Open = visible > SideEnd::MaxHidden;
        end.Covered = kind == SidePixel::Overlay || !world;
        result.Painted = result.Painted || (world && below[border] >> 24 != PureBackdrop);

        // Look past everything that ends at the border, like a health bar.
        end.Clear = {0, 0, SidePixel::Plain};
        for (int x = border; x >= 0 && x < Lcd; x += step)
        {
            const int found = mode(effect[x]);
            if (found > SidePixel::Blend || found == SidePixel::Overlay) continue;
            end.Clear = at(x);
            break;
        }

        // A window has closed the view here, or the picture has bars. A few empty pixels may also be
        // the ragged edge of a layer, like the map in Phantom Hourglass while it slides in.
        if (closed) end.Pixel = end.Clear = flat(top[border]);
        else if (tinted) end.Pixel = at(common);
        else if (!result.Live && uniform) end.Pixel = flat(top[0]);
        else
        {
            end.Pixel = end.Clear;
            end.Pixel.Effect |= mirror;
        }
    };
    read(result.Left, 0, 1);
    read(result.Right, Lcd - 1, -1);
    return result;
}

void EndBoxes(SideLine* lines, int count)
{
    for (int from = 0, to; from < count; from = to + 1)
    {
        int left = 0, right = 0;
        for (to = from; to < count && lines[to].Covered; to++)
        {
            left += lines[to].Left.Covered;
            right += lines[to].Right.Covered;
        }
        for (int i = from; i < to; i++)
        {
            if (left * 2 < to - from) lines[i].Left.Pixel = lines[i].Left.Clear;
            if (right * 2 < to - from) lines[i].Right.Pixel = lines[i].Right.Clear;
        }
    }
}

void EndCircle(SideLine* lines, int count)
{
    constexpr int Enough = 8; // lines in one corner of the LCD. Corners that are only round have less.

    // Where a line changes from black to the 3D layer is a point of the circle, seen from the middle.
    // A text box on the black bar of a film scene has round corners too, but no 3D in them.
    std::vector<Point> points;
    int corners[4] = {};
    for (int y = 0; y < count; y++)
    {
        const SideEnd &left = lines[y].Left, &right = lines[y].Right;
        if (left.Closed + right.Closed >= Lcd) continue; // all black
        const auto add = [&](const SideEnd& end, double x)
        {
            if (!end.Cut || end.Closed <= SideEnd::MaxHidden || end.Pixel.Top & Color) return;
            points.push_back({x, y + 0.5 - count / 2.0});
            corners[(x > 0) + 2 * (y >= count / 2)]++;
        };
        add(left, left.Closed - Lcd / 2.0);
        add(right, Lcd / 2.0 - right.Closed);
    }
    if (*std::max_element(corners, corners + 4) < Enough) return;

    // A game may set the next step of the circle a little late, when the LCD already draws its first
    // line. So leave out what does not fit, and look again.
    const size_t most = points.size() * 9 / 10;
    const Circle rough(points);
    points.erase(std::remove_if(points.begin(), points.end(), [&](const Point& at) { return !rough.Has(at); }), points.end());
    const Circle circle(points);
    if (size_t(std::count_if(points.begin(), points.end(), [&](const Point& at) { return circle.Has(at); })) < most) return;

    // How far the circle goes beyond a border of the LCD. Less than 0 if it ends before the border.
    const auto reach = [&](int y, double x)
    {
        const double down = y + 0.5 - count / 2.0 - circle.Y;
        const double half = std::sqrt(std::max(0.0, circle.Radius * circle.Radius - down * down));
        return int(std::lround(half + x - Lcd / 2.0));
    };

    // The view reaches a border of the LCD only where the circle does. If not, this is another shape.
    constexpr int Late = 16; // borders that may still show the step before
    int wrong = 0;
    for (int y = 0; y < count; y++)
    {
        constexpr int Inside = -SideEnd::MaxHidden - 2;
        wrong += lines[y].Left.Open && reach(y, -circle.X) < Inside;
        wrong += lines[y].Right.Open && reach(y, circle.X) < Inside;
    }
    if (wrong > Late) return;

    for (int y = 0; y < count; y++)
    {
        const auto cut = [](SideEnd& end, int beyond)
        {
            if (beyond < 0) end.Hidden = 0; // the circle hides these pixels, so they stay black
            end.Reach = uint8_t(std::clamp(beyond, 0, 255));
        };
        cut(lines[y].Left, reach(y, -circle.X));
        cut(lines[y].Right, reach(y, circle.X));
    }
}

bool SideSwitch::Update(int open, int bands, Empty empty)
{
    // Clearly wide to begin with, clearly not wide to end it.
    if (open < (On ? 32 : 96)) On = false;
    else if (bands >= (empty == Empty::Black ? 1 : On ? 4 : empty == Empty::Painted ? 20 : 12))
    {
        On = true;
        Quiet = 0;
    }
    else if ((Quiet += bands > 0 ? 1 : 4) > 60) On = false; // after a second, or a quarter with nothing at all
    return On;
}
}

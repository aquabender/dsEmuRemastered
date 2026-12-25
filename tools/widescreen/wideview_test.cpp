// Checks the wide view without a game or OpenGL. Run it with test_widescreen.py.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <stdio.h>
#include <vector>

#include "SideLines.h"
#include "WideGeometry.h"

using namespace Twinleaf;
using melonDS::s32;
using melonDS::s64;
using melonDS::u32;
using melonDS::u64;
using melonDS::Vertex;
using WideGeometry::Kind;

namespace
{
int failures = 0, checks = 0;

#define CHECK(condition) \
    do { checks++; if (!(condition)) { failures++; printf("FAILED line %d: %s\n", __LINE__, #condition); } } while (0)

constexpr s32 One = 4096;
constexpr s32 Perspective[16] = {One, 0, 0, 0, 0, One, 0, 0, 0, 0, -One, -One, 0, 0, 0, 0};
constexpr s32 Flat[16] = {One, 0, 0, 0, 0, One, 0, 0, 0, 0, One, 0, 0, 0, 0, One};
constexpr u32 WholeLcd[6] = {0, 0, 0, 0, 256, 192};

/// A corner by its place on the LCD, at a distance W from the camera.
Vertex corner(double x, double y, s32 w = One, s32 z = 0)
{
    Vertex result{};
    result.Position[0] = s32(std::lround((x / 128 - 1) * w));
    result.Position[1] = s32(std::lround((1 - y / 96) * w));
    result.Position[2] = z;
    result.Position[3] = w;
    return result;
}

std::array<Vertex, 10> quad(double left, double top, double right, double bottom, s32 w = One)
{
    return {corner(left, top, w), corner(left, bottom, w), corner(right, bottom, w), corner(right, top, w)};
}

double column(const Vertex& corner) { return (double(corner.Position[0]) / corner.Position[3] + 1) * 128; }

/// The core's cut at the left and right border, for positions only.
int cut(Vertex* corners, int count)
{
    for (const int sign : {1, -1})
    {
        std::vector<Vertex> kept;
        for (int i = 0; i < count; i++)
        {
            const Vertex &a = corners[i], &b = corners[(i + 1) % count];
            const s64 insideA = a.Position[3] - s64(sign) * a.Position[0], insideB = b.Position[3] - s64(sign) * b.Position[0];
            if (insideA >= 0) kept.push_back(a);
            if ((insideA >= 0) == (insideB >= 0)) continue;
            Vertex crossing{};
            for (int axis = 1; axis < 4; axis++)
                crossing.Position[axis] = s32(a.Position[axis] + (b.Position[axis] - s64(a.Position[axis])) * insideA / (insideA - insideB));
            crossing.Position[0] = sign * crossing.Position[3];
            kept.push_back(crossing);
        }
        count = int(kept.size());
        std::copy(kept.begin(), kept.end(), corners);
    }
    return count;
}

/// The core's place on the LCD for a corner inside the borders.
void place(Vertex& corner)
{
    const s64 above = corner.Position[0] + s64(corner.Position[3]), below = 2 * s64(corner.Position[3]);
    corner.FinalPosition[0] = s32(above * 256 / below) & 0x1FF;
    corner.HiresPosition[0] = s32(above * 256 * 16 / below);
    corner.FinalPosition[1] = s32((corner.Position[3] - s64(corner.Position[1])) * 192 / below);
}

void cuts()
{
    // Whatever is inside the wide view keeps its exact place.
    for (const s32 w : {1, 7, 100, One, 123457, 0x7FFFFF})
        for (int x = -42; x <= 298; x += 5)
        {
            Vertex corners[10] = {corner(x, 10, w), corner(x, 50, w), corner(128, 60, w)};
            const Vertex before[3] = {corners[0], corners[1], corners[2]};
            WideGeometry::Squeeze(corners, 3);
            const int count = cut(corners, 3);
            WideGeometry::Unsqueeze(corners, count);
            if (w < 100) continue; // too coarse to tell the columns apart, but nothing may overflow
            CHECK(count == 3);
            for (int i = 0; i < 3; i++) CHECK(corners[i].Position[0] == before[i].Position[0]);
        }

    // What reaches further ends at the border of the wide view.
    for (const s32 w : {One, 98765})
    {
        auto wide = quad(-500, 20, 700, 90, w);
        WideGeometry::Squeeze(wide.data(), 4);
        const int count = cut(wide.data(), 4);
        WideGeometry::Unsqueeze(wide.data(), count);
        CHECK(count == 4);
        double low = 1000, high = -1000;
        for (int i = 0; i < count; i++)
        {
            low = std::min(low, column(wide[i]));
            high = std::max(high, column(wide[i]));
            WideGeometry::Place(wide[i], WholeLcd);
        }
        CHECK(std::abs(low + 43) < .1 && std::abs(high - 299) < .1);
        for (int i = 0; i < count; i++)
            CHECK(wide[i].HiresPosition[0] == 0 || wide[i].HiresPosition[0] == WideGeometry::Width * 16);
    }
    // A slanted edge is cut where it really crosses that border. It climbs one line per column.
    Vertex slanted[10] = {corner(200, 0, One * 64), corner(200, 190, One * 64), corner(390, 190, One * 64)};
    WideGeometry::Squeeze(slanted, 3);
    const int parts = cut(slanted, 3);
    WideGeometry::Unsqueeze(slanted, parts);
    CHECK(parts == 4);
    for (int i = 0; i < parts; i++)
    {
        const double line = (1 - double(slanted[i].Position[1]) / slanted[i].Position[3]) * 96;
        if (column(slanted[i]) > 298) CHECK(line > 189.9 || std::abs(line - 99) < .05);
    }
    Vertex outside[10] = {corner(310, 0), corner(400, 50), corner(330, 60)};
    WideGeometry::Squeeze(outside, 3);
    CHECK(cut(outside, 3) == 0);
}

void places()
{
    // On the LCD both positions follow the core, moved by the width of a side in the finer one.
    for (const s32 w : {One, 34567})
        for (double x = 0; x <= 256; x += .75)
        {
            Vertex usual = corner(x, 40, w);
            usual.Position[0] = std::clamp(usual.Position[0], -w, w);
            place(usual);
            Vertex wide = usual;
            WideGeometry::Place(wide, WholeLcd);
            CHECK(wide.HiresPosition[0] == usual.HiresPosition[0] + 43 * 16);
            CHECK(wide.FinalPosition[0] == usual.FinalPosition[0]);
        }
    // Beside it the coarse one wraps around like nine bits do.
    for (int x = -43; x < 0; x++)
    {
        Vertex left = corner(x + .5, 40, One * 64), right = corner(256.5 - x - 1, 40, One * 64);
        WideGeometry::Place(left, WholeLcd);
        WideGeometry::Place(right, WholeLcd);
        CHECK(left.FinalPosition[0] == x + 512 && ((left.FinalPosition[0] + 43) & 0x1FF) == x + 43);
        CHECK(right.FinalPosition[0] == 255 - x);
        CHECK(left.HiresPosition[0] / 16 == x + 43 && right.HiresPosition[0] / 16 == 298 - x);
    }
    // Not even a sixteenth of a pixel from beside the LCD ends up on it.
    Vertex near = corner(0, 40);
    near.Position[0]--;
    WideGeometry::Place(near, WholeLcd);
    CHECK(near.HiresPosition[0] == 43 * 16 - 1);
    // A small picture inside the LCD moves along with it and does not get wider.
    constexpr u32 half[6] = {64, 0, 191, 0, 128, 96};
    Vertex small = corner(0, 0);
    small.FinalPosition[0] = 64;
    WideGeometry::Place(small, half);
    CHECK(small.HiresPosition[0] == (64 + 43) * 16 && small.FinalPosition[0] == 64);
    CHECK(WideGeometry::IsFull(WholeLcd) && !WideGeometry::IsFull(half));
    Vertex broken{};
    WideGeometry::Place(broken, WholeLcd);
}

void kinds()
{
    u32 moved;
    const auto kind = [&](std::array<Vertex, 10> corners, const s32* matrix)
    {
        return WideGeometry::Prepare(corners.data(), 4, matrix, moved);
    };
    // A wall that runs away from the camera, seen with and without perspective.
    std::array<Vertex, 10> wall{corner(0, 0, One), corner(0, 192, One), corner(256, 150, 3 * One), corner(256, 40, 3 * One)};
    CHECK(kind(wall, Perspective) == Kind::World && moved == 0);
    std::array<Vertex, 10> slope{corner(0, 0, One, 5), corner(0, 192, One, 5), corner(256, 192, One, 90), corner(256, 0, One, 90)};
    CHECK(kind(slope, Flat) == Kind::World && moved == 0);

    // Something flat in the world is part of it. A health bar is not.
    CHECK(kind(quad(20, 10, 90, 30), Perspective) == Kind::World);
    CHECK(kind(quad(-90, 10, 400, 30), Perspective) == Kind::World);
    CHECK(kind(quad(20, 10, 90, 30), Flat) == Kind::Overlay && moved == 0);
    CHECK(kind(quad(0, 10, 90, 30), Flat) == Kind::Overlay && moved == 0);
    CHECK(kind(quad(200, 10, 300, 30), Flat) == Kind::Overlay && moved == 0);
    std::array<Vertex, 10> behind = quad(0, 0, 256, 192);
    for (int i = 0; i < 4; i++) behind[i].Position[3] = -One;
    CHECK(kind(behind, Flat) == Kind::World);

    // A picture over the whole LCD reaches the new borders.
    for (const s32* matrix : {Flat, Perspective})
        for (const double error : {-.9, 0., .9})
        {
            auto sky = quad(-error, 0, 256 + error, 192, One * 16);
            CHECK(WideGeometry::Prepare(sky.data(), 4, matrix, moved) == Kind::Backdrop && moved == 15);
            CHECK(std::abs(column(sky[0]) + 43) < .1 && std::abs(column(sky[1]) + 43) < .1);
            CHECK(std::abs(column(sky[2]) - 299) < .1 && std::abs(column(sky[3]) - 299) < .1);
        }
    // One that is wide enough already stays as it is.
    auto large = quad(-60, 0, 330, 192);
    CHECK(WideGeometry::Prepare(large.data(), 4, Flat, moved) == Kind::Backdrop && moved == 0);

    // Colors and texture go on in the same steps. A single color stays exactly as it is.
    auto sky = quad(0, 0, 256, 192);
    for (int i = 0; i < 4; i++)
    {
        const bool right = i >= 2;
        sky[i].Color[0] = right ? 0x18FFF : 0x8FFF;
        sky[i].Color[1] = 0x12FFF;
        sky[i].Color[2] = right ? 0x1FFFF : 0xFFF;
        sky[i].TexCoords[0] = right ? 256 * 16 : 0;
        sky[i].TexCoords[1] = i == 1 || i == 2 ? 192 * 16 : 0;
    }
    WideGeometry::Prepare(sky.data(), 4, Flat, moved);
    for (int i = 0; i < 4; i++)
    {
        const bool right = i >= 2;
        const double red = (right ? 0x18FFF + 0x10000 * 43. / 256 : 0x8FFF - 0x10000 * 43. / 256);
        CHECK(std::abs(sky[i].Color[0] - red) < 0x1000);
        CHECK(sky[i].Color[1] == 0x12FFF);
        CHECK(sky[i].Color[2] == (right ? 0x1FFFF : 0xFFF)); // there is nothing beyond black and white
        CHECK(std::abs(sky[i].TexCoords[0] - (right ? 299 * 16 : -43 * 16)) <= 2);
        CHECK(sky[i].TexCoords[1] == (i == 1 || i == 2 ? 192 * 16 : 0));
    }
    // Two triangles make the same picture as one square.
    Vertex half[10] = {corner(0, 0), corner(0, 192), corner(256, 192)};
    half[2].TexCoords[0] = 256 * 16;
    half[1].TexCoords[1] = half[2].TexCoords[1] = 192 * 16;
    CHECK(WideGeometry::Prepare(half, 3, Flat, moved) == Kind::Backdrop && moved == 7);
    CHECK(std::abs(half[0].TexCoords[0] + 43 * 16) <= 2 && std::abs(half[2].TexCoords[0] - 299 * 16) <= 2);
}

void bands()
{
    const auto covered = [](double left, double top, double right, double bottom)
    {
        auto corners = quad(left, top + .01, right, bottom + .01); // positions are rounded down
        for (int i = 0; i < 4; i++)
        {
            place(corners[i]);
            WideGeometry::Place(corners[i], WholeLcd);
        }
        return WideGeometry::Bands(corners.data(), 4);
    };
    constexpr u64 all = (1 << 24) - 1;
    CHECK(covered(-43, 0, 299, 192) == (all | all << 24));
    CHECK(covered(-43, 0, 100, 192) == all);
    CHECK(covered(100, 0, 299, 192) == all << 24);
    CHECK(covered(0, 0, 256, 192) == 0);
    CHECK(covered(-5, 0, 261, 192) == 0); // too little to look at
    CHECK(covered(-43, 0, -10, 8) == 1);
    CHECK(covered(-43, 8, -10, 24) == 6);
    CHECK(covered(270, 184, 299, 192) == 1ull << 47);
    CHECK(covered(-43, 50, 299, 50) == 0);
}

void formats()
{
    // Every place in the wide view survives the way to a saved state and back.
    for (int x = 0; x <= WideGeometry::Width * 16; x++)
    {
        Vertex corner{};
        corner.HiresPosition[0] = x;
        corner.FinalPosition[0] = (x / 16 - 43) & 0x1FF;
        const Vertex before = corner;
        WideGeometry::Convert(&corner, 1, true);
        CHECK(corner.HiresPosition[0] == before.HiresPosition[0] && corner.FinalPosition[0] == before.FinalPosition[0]);
        WideGeometry::Convert(&corner, 1, false);
        const Vertex usual = corner;
        CHECK(usual.HiresPosition[0] == std::clamp(x - 43 * 16, 0, 256 * 16) && usual.FinalPosition[0] == usual.HiresPosition[0] / 16);
        WideGeometry::Convert(&corner, 1, false);
        CHECK(corner.HiresPosition[0] == usual.HiresPosition[0] && corner.FinalPosition[0] == usual.FinalPosition[0]);
        WideGeometry::Convert(&corner, 1, true);
        CHECK(corner.HiresPosition[0] == usual.HiresPosition[0] + 43 * 16 && corner.FinalPosition[0] == usual.FinalPosition[0]);
    }
}

struct Line
{
    uint32_t Values[769] = {};
    static constexpr uint32_t Backdrop = 0x20u << 24, Layer = 0x01u << 24;

    Line() { Values[768] = 1 << 16; }

    Line& Fill(int from, int to, SidePixel::Mode mode, uint32_t top, uint32_t below = Backdrop, uint32_t factors = 0)
    {
        for (int x = from; x < to; x++)
        {
            Values[x] = top;
            Values[x + 256] = below;
            Values[x + 512] = uint32_t(mode) << 24 | factors;
        }
        return *this;
    }

    SideLine Read() const { return ReadSides(Values); }
};

bool same(const SidePixel& pixel, uint32_t top, uint32_t below, uint32_t effect)
{
    return pixel.Top == top && pixel.Below == below && pixel.Effect == effect;
}

void lines()
{
    constexpr uint32_t flat = SidePixel::Flat << 24, blue = Line::Backdrop | 0x3F0000, red = Line::Layer | 0x3F;

    // A plain 3D line with a 2D sky behind it.
    SideLine line = Line().Fill(0, 256, SidePixel::Plain, 0, Line::Layer | 0x102030).Read();
    CHECK(line.Live && line.OpenLeft && line.OpenRight && line.Painted);
    CHECK(same(line.Left, 0, Line::Layer | 0x102030, 0) && same(line.Right, 0, Line::Layer | 0x102030, 0));
    // The same with nothing behind it.
    line = Line().Fill(0, 256, SidePixel::Plain, 0, blue).Read();
    CHECK(line.Live && !line.Painted && line.Left.Below == blue);

    // A health bar ends at the border. The world goes on beside it.
    line = Line().Fill(0, 256, SidePixel::Plain, 0, blue).Fill(0, 90, SidePixel::Flat, red).Read();
    CHECK(line.Live && !line.OpenLeft && line.OpenRight);
    CHECK(same(line.Left, 0, blue, 0) && same(line.Right, 0, blue, 0));

    // A closed window or a bar in the color of the background goes on as a surface.
    line = Line().Fill(0, 256, SidePixel::Flat, blue).Fill(60, 200, SidePixel::Plain, 0).Read();
    CHECK(line.Live && !line.OpenLeft && !line.OpenRight);
    CHECK(same(line.Left, blue, 0, flat) && same(line.Right, blue, 0, flat));

    // Fades and transparency of the 3D layer go on.
    for (const auto mode : {SidePixel::Brighter, SidePixel::Darker, SidePixel::Blend})
    {
        line = Line().Fill(0, 256, mode, red, blue, 9 << 8).Read();
        CHECK(line.OpenLeft && same(line.Left, red, blue, uint32_t(mode) << 24 | 9 << 8));
    }

    // A tint has one color nearly everywhere. A figure in front of it changes nothing.
    line = Line().Fill(0, 256, SidePixel::Overlay, red, blue, 8 << 16 | 8 << 8).Fill(0, 40, SidePixel::Flat, Line::Layer).Read();
    CHECK(line.Live && !line.OpenLeft && line.OpenRight);
    CHECK(same(line.Left, red, blue, 1 << 24 | 8 << 16 | 8 << 8) && line.Right.Effect == line.Left.Effect);
    // Clouds have many colors. They go on as a mirror image.
    Line clouds;
    for (int x = 0; x < 256; x++) clouds.Fill(x, x + 1, x == 100 ? SidePixel::Plain : SidePixel::Overlay, Line::Layer | x, blue, 8 << 16 | 8 << 8);
    line = clouds.Read();
    CHECK(line.OpenLeft && (line.Left.Effect & SidePixel::MirrorOverlay) && (line.Right.Effect >> 24 & 0xF) == SidePixel::Plain);
    // A half transparent message does not.
    line = Line().Fill(0, 256, SidePixel::Plain, 0, blue).Fill(0, 100, SidePixel::Overlay, red, blue).Read();
    CHECK(same(line.Left, 0, blue, 0));

    // A line without 3D has nothing to go on with, except a single color.
    line = Line().Fill(0, 256, SidePixel::Flat, red).Read();
    CHECK(!line.Live && same(line.Left, red, 0, flat));
    line = Line().Fill(0, 256, SidePixel::Flat, red).Fill(100, 120, SidePixel::Flat, blue).Read();
    CHECK(!line.Live && !line.OpenLeft && same(line.Left, 0, 0, 0));

    // An LCD that is off or shows a picture from memory has no layers.
    for (const uint32_t mode : {0u, 2u, 3u})
    {
        Line other = Line().Fill(0, 256, SidePixel::Plain, red, red);
        other.Values[768] = mode << 16;
        line = other.Read();
        CHECK(!line.Live && !line.OpenLeft && same(line.Left, 0, 0, flat) && same(line.Right, 0, 0, flat));
    }
}

/// How many pictures the sides stay after everything has changed to these numbers.
int lasting(int open, int bands)
{
    SideSwitch sides;
    if (!sides.Update(384, 48, false)) return -1;
    for (int i = 0; i < 1000; i++) if (!sides.Update(open, bands, false)) return i;
    return 1000;
}

void switches()
{
    CHECK(!SideSwitch().Update(384, 11, false) && SideSwitch().Update(384, 12, false));
    CHECK(!SideSwitch().Update(384, 19, true) && SideSwitch().Update(384, 20, true));
    CHECK(!SideSwitch().Update(95, 48, false) && SideSwitch().Update(96, 48, false));
    // A camera that turns to the sky keeps the sides. A menu loses them soon.
    CHECK(lasting(384, 4) == 1000 && lasting(32, 48) == 1000);
    CHECK(lasting(384, 3) == 60 && lasting(384, 0) == 15 && lasting(31, 48) == 0);
    // One full picture starts the time again.
    SideSwitch sides;
    sides.Update(384, 48, true);
    for (int i = 0; i < 200; i++) CHECK(sides.Update(384, i % 10 ? 0 : 4, true));
}
}

int main()
{
    cuts();
    places();
    kinds();
    bands();
    formats();
    lines();
    switches();
    printf("%d of %d checks passed\n", checks - failures, checks);
    return failures != 0;
}

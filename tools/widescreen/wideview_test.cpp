// Checks the wide view without a game or OpenGL. Run it with test_widescreen.py.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <stdio.h>
#include <utility>
#include <vector>

#include "SideLines.h"
#include "WideGeometry.h"

using namespace Twinleaf;
using melonDS::s16;
using melonDS::s32;
using melonDS::s64;
using melonDS::u8;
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
constexpr u32 Textured = 4u << 26 | 5u << 20 | 5u << 23; // 256 x 256 pixels, 256 colors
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
    // Something with a picture on it that changes from left to right.
    const auto kind = [&](std::array<Vertex, 10> corners, const s32* matrix)
    {
        for (int i = 0; i < 4; i++) corners[i].TexCoords[0] = i >= 2 ? 64 * 16 : 0;
        return WideGeometry::Prepare(corners.data(), 4, WideGeometry::HasPerspective(matrix), Textured, moved);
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
            CHECK(WideGeometry::Prepare(sky.data(), 4, WideGeometry::HasPerspective(matrix), Textured, moved) == Kind::Backdrop && moved == 15);
            CHECK(std::abs(column(sky[0]) + 43) < .1 && std::abs(column(sky[1]) + 43) < .1);
            CHECK(std::abs(column(sky[2]) - 299) < .1 && std::abs(column(sky[3]) - 299) < .1);
        }
    // One that is wide enough already stays as it is.
    auto large = quad(-60, 0, 330, 192);
    CHECK(WideGeometry::Prepare(large.data(), 4, false, Textured, moved) == Kind::Backdrop && moved == 0);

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
    WideGeometry::Prepare(sky.data(), 4, false, Textured, moved);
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
    CHECK(WideGeometry::Prepare(half, 3, false, Textured, moved) == Kind::Backdrop && moved == 7);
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

void flats()
{
    u32 moved;
    // The black around a picture that closes in a circle: four plain areas around a hole. The two at
    // the borders go on, the ones above and below the hole have no border to go on from.
    for (const u32 texture : {0u, Textured})
    {
        auto left = quad(0, 0, 108, 192), right = quad(148, 0, 256, 192), above = quad(108, 0, 148, 87);
        CHECK(WideGeometry::Prepare(left.data(), 4, false, texture, moved) == Kind::Backdrop && moved == 3);
        CHECK(std::abs(column(left[0]) + 43) < .1 && std::abs(column(left[1]) + 43) < .1 && column(left[2]) == 108);
        CHECK(WideGeometry::Prepare(right.data(), 4, false, texture, moved) == Kind::Backdrop && moved == 12);
        CHECK(std::abs(column(right[2]) - 299) < .1 && std::abs(column(right[3]) - 299) < .1 && column(right[0]) == 148);
        CHECK(WideGeometry::Prepare(above.data(), 4, false, texture, moved) == Kind::Overlay && moved == 0);
    }
    // Its last pixel at a border goes on too. Only the outer corners move, or nothing would be left.
    for (const double width : {1., .5, 3.})
    {
        auto left = quad(0, 0, width, 192), right = quad(256 - width, 0, 256, 192);
        CHECK(WideGeometry::Prepare(left.data(), 4, false, 0, moved) == Kind::Backdrop && moved == 3 && column(left[2]) == width);
        CHECK(WideGeometry::Prepare(right.data(), 4, false, 0, moved) == Kind::Backdrop && moved == 12 && column(right[0]) == 256 - width);
    }
    // The bush in Phantom Hourglass faces the camera: its matrix has no perspective, the projection has.
    CHECK(!WideGeometry::HasPerspective(Flat) && WideGeometry::HasPerspective(Perspective));
    auto bush = quad(-52, 115, -31, 136, 69608);
    CHECK(WideGeometry::Prepare(bush.data(), 4, true, Textured, moved) == Kind::World && moved == 0);

    // How far a picture reaches beside the LCD, or -1 if it ends on it.
    const auto reaches = [](double from, double to, int left, int right)
    {
        const auto corners = quad(from, 0, to, 192, One * 16);
        const auto solid = [](int, int) { return true; };
        return WideGeometry::ReachBeyond(corners.data(), 4, false, solid) == left && WideGeometry::ReachBeyond(corners.data(), 4, true, solid) == right;
    };
    CHECK(reaches(0, 256, 0, 0) && reaches(.5, 255.5, 0, 0) && reaches(-22.5, 278.5, 22, 22) && reaches(-100, 270.2, 43, 14));
    CHECK(reaches(2.5, 262, -1, 6) && reaches(-6, 250, 6, -1) && reaches(20, 200, -1, -1) && reaches(0, 1, 0, -1) && reaches(255, 256, -1, 0));

    // A texture that ends goes on like in a mirror. One that repeats does so already.
    auto picture = quad(0, 0, 256, 192);
    const auto map = [&](int left, int right, int top, int bottom)
    {
        for (int i = 0; i < 4; i++)
        {
            picture[i].TexCoords[0] = s16((i >= 2 ? right : left) * 16);
            picture[i].TexCoords[1] = s16((i == 1 || i == 2 ? bottom : top) * 16);
        }
    };
    constexpr u32 RepeatS = 1 << 16, RepeatT = 1 << 17, FlipS = 1 << 18, FlipT = 1 << 19;
    map(0, 256, 0, 192);
    CHECK(WideGeometry::MirrorFlags(picture.data(), 4, Textured) == (RepeatS | FlipS | RepeatT | FlipT));
    CHECK(WideGeometry::MirrorFlags(picture.data(), 4, Textured | RepeatS) == (RepeatT | FlipT));
    map(256, 0, 0, 192);
    CHECK(WideGeometry::MirrorFlags(picture.data(), 4, Textured) == (RepeatS | FlipS | RepeatT | FlipT));
    // If the LCD shows more than the texture, its picture would change. So nothing happens.
    map(-1, 256, 0, 257);
    CHECK(WideGeometry::MirrorFlags(picture.data(), 4, Textured) == 0);

    // A page is solid. So is a mask with a round hole that touches its edges. Clouds are not.
    const auto solid = [&](auto&& test)
    {
        const int left = WideGeometry::ReachBeyond(picture.data(), 4, false, test), right = WideGeometry::ReachBeyond(picture.data(), 4, true, test);
        CHECK(left == right && (left == 0 || left == -1));
        return left == 0;
    };
    map(0, 128, 0, 128);
    int low = 1 << 20, high = -low;
    const auto hole = [&](int s, int t)
    {
        low = std::min(low, s), high = std::max(high, s);
        const double x = s / 16. - 64, y = t / 16. - 64;
        return x * x + y * y > 64 * 64;
    };
    CHECK(solid([](int, int) { return true; }) && solid(hole) && !solid([](int, int) { return false; }));
    CHECK(low >= 0 && low < 32 && high < 128 * 16 && high > 126 * 16); // just inside the edges
    // Solid in the middle only, so one can see past its edges.
    CHECK(!solid([](int s, int) { return s > 30 * 16 && s < 98 * 16; }));
    // One side may be solid and the other one not. Half of a square only has one of the two edges.
    const auto leftHalf = [](int s, int) { return s < 64 * 16; };
    CHECK(WideGeometry::ReachBeyond(picture.data(), 4, false, leftHalf) == 0 && WideGeometry::ReachBeyond(picture.data(), 4, true, leftHalf) == -1);
    Vertex half[] = {picture[0], picture[1], picture[2]};
    CHECK(WideGeometry::ReachBeyond(half, 3, false, hole) == 0 && WideGeometry::ReachBeyond(half, 3, true, hole) == -1);
}

/// Which pictures end the view beside the LCD.
void covers()
{
    using WideGeometry::Cover;
    constexpr int No = -1, All = 43;
    const auto ends = [](std::vector<Cover> covers, int from, int to, int left, int right)
    {
        const auto lines = WideGeometry::EndsOf(covers.data(), int(covers.size()));
        return std::all_of(lines.begin() + from, lines.begin() + to, [&](const WideGeometry::Reach& line) { return line.Left == left && line.Right == right; });
    };
    CHECK(ends({}, 0, 192, All, All));
    // The page of a story, alone, in front of a black area, and not as high as the LCD.
    CHECK(ends({{0, 192, 0, 0}}, 0, 192, 0, 0));
    CHECK(ends({{0, 192, 0, 0}, {0, 192, All, All}}, 0, 192, All, All) && ends({{0, 192, All, All}, {0, 192, 0, 0}}, 0, 192, All, All));
    const std::vector<Cover> film = {{24, 168, 0, 0}};
    CHECK(ends(film, 24, 168, 0, 0) && ends(film, 0, 24, All, All) && ends(film, 168, 192, All, All));
    // The same page in pieces, and one that only covers half of the LCD.
    std::vector<Cover> pieces;
    for (int y = 0; y < 192; y += 32) pieces.insert(pieces.end(), {{y, y + 32, 0, No}, {y, y + 32, No, 0}});
    CHECK(ends(pieces, 0, 192, 0, 0) && ends({{0, 192, 5, No}}, 0, 192, 5, All) && ends({{0, 192, No, 5}}, 0, 192, All, 5));
    // The circle at a door in Phantom Hourglass while it still touches one border: a black strip on the left, and the hole.
    CHECK(ends({{0, 192, All, No}, {-36, 224, No, 0}}, 0, 192, All, 0));
    // Lower down there is black below it too.
    const std::vector<Cover> low = {{-67, 187, 6, 3}, {187, 192, All, All}};
    CHECK(ends(low, 0, 187, 6, 3) && ends(low, 187, 192, All, All));
    // One can look past a button, a bar, and both.
    CHECK(ends({{160, 192, 0, No}}, 0, 192, All, All) && ends({{0, 40, 0, 0}}, 0, 192, All, All));
    CHECK(ends({{0, 40, 0, 0}, {160, 192, 0, No}}, 0, 192, All, All));
}

/// A texture of 16 by 8 texels in the middle of the texture memory. One texel differs from the others.
struct Texture
{
    std::vector<u8> Memory = std::vector<u8>(0x80000);
    u32 Parameters;
    static constexpr int Width = 16, Height = 8, OddX = 5, OddY = 6;
    static constexpr u32 Start = 0x41230;

    Texture(u32 format, bool holes, u32 value, u32 odd) : Parameters(format << 26 | 1u << 20 | Start >> 3 | (holes ? 1u << 29 : 0))
    {
        for (int y = 0; y < Height; y++) for (int x = 0; x < Width; x++) Put(format, x, y, x == OddX && y == OddY ? odd : value);
    }

    void Put(u32 format, int x, int y, u32 value)
    {
        static constexpr int Bits[] = {0, 8, 2, 4, 8, 2, 8, 16};
        const int bits = Bits[format];
        int at = (y * Width + x) * bits;
        if (format == 5) at = ((y / 4) * (Width / 4) + x / 4) * 32 + (y % 4) * 8 + (x % 4) * 2;
        for (int i = 0; i < bits; i++) if (value >> i & 1) Memory[Start + (at + i) / 8] |= 1 << (at + i) % 8;
    }

    /// The last color of every compressed block is a hole, or it is a color like the others.
    Texture& Palettes(u32 number)
    {
        for (int block = 0; block < 8; block++)
        {
            Memory[0x20000 + 0x10000 + (Start - 0x40000) / 2 + block * 2] = u8(number);
            Memory[0x20000 + 0x10000 + (Start - 0x40000) / 2 + block * 2 + 1] = u8(number >> 8);
        }
        return *this;
    }

    bool Solid(int s, int t, u32 more = 0) const
    {
        return WideGeometry::IsSolid(Parameters | more, s, t, [&](u32 address) { return Memory.at(address); });
    }

    /// Whether the odd texel is as expected, and all others too.
    bool Is(bool odd, bool others) const
    {
        for (int y = 0; y < Height; y++) for (int x = 0; x < Width; x++) for (const int part : {0, 15})
            if (Solid(x * 16 + part, y * 16 + part) != (x == OddX && y == OddY ? odd : others)) return false;
        return true;
    }
};

/// Every kind of texture of the DS. Both the hole in a solid picture and the reverse.
void solids()
{
    CHECK(WideGeometry::IsSolid(0, 0, 0, [](u32) { return u8(0); })); // no texture
    // Three or five bits of alpha next to the color. Only the highest value hides what is behind it.
    CHECK(Texture(1, false, 0xE0, 0xDF).Is(false, true) && Texture(1, false, 0xDF, 0xE0).Is(true, false));
    CHECK(Texture(6, false, 0xF8, 0xF7).Is(false, true) && Texture(6, false, 0xF7, 0xF8).Is(true, false));
    // The highest bit of a direct color.
    CHECK(Texture(7, false, 0x8000, 0x7FFF).Is(false, true) && Texture(7, false, 0x7FFF, 0x8000).Is(true, false));
    // In a palette, the first color may be a hole.
    for (const auto& [format, last] : {std::pair<u32, u32>{2, 3}, {3, 15}, {4, 255}}) for (const u32 color : {1u, last})
    {
        CHECK(Texture(format, true, color, 0).Is(false, true) && Texture(format, true, 0, color).Is(true, false));
        CHECK(Texture(format, false, color, 0).Is(true, true));
    }
    // In a compressed block, the last color may be one. The other bits of its palette number do not matter.
    for (const u32 color : {0u, 1u, 2u}) for (const u32 number : {0u, 0x7FFFu})
        CHECK(Texture(5, false, color, 3).Palettes(number).Is(false, true) && Texture(5, false, 3, color).Palettes(number).Is(true, false));
    CHECK(Texture(5, false, 0, 3).Palettes(0x8000).Is(true, true) && Texture(5, false, 3, 0).Palettes(0xC000).Is(true, true));

    // Beyond its end a texture keeps its last texel, starts again, or goes back like in a mirror.
    constexpr u32 repeat = 1u << 16, flip = 1u << 18;
    Texture rows(4, true, 1, 1);
    for (int y = 0; y < Texture::Height; y++) rows.Memory[Texture::Start + y * Texture::Width + 15] = 0;
    for (const int t : {-500, 0, 60, 127, 900})
    {
        CHECK(rows.Solid(-1, t) && !rows.Solid(16 * 16, t) && !rows.Solid(3000, t));
        CHECK(!rows.Solid(-1, t, repeat) && rows.Solid(16 * 16, t, repeat) && !rows.Solid(31 * 16, t, repeat));
        CHECK(rows.Solid(-1, t, repeat | flip) && !rows.Solid(16 * 16, t, repeat | flip) && rows.Solid(31 * 16, t, repeat | flip));
        CHECK(!rows.Solid(-16 * 16, t, repeat | flip) && !rows.Solid(47 * 16, t, repeat | flip));
        CHECK(rows.Solid(-1, t, flip) && !rows.Solid(16 * 16, t, flip)); // nothing to mirror without repeating
    }
    Texture columns(4, true, 1, 1);
    for (int x = 0; x < Texture::Width; x++) columns.Memory[Texture::Start + 7 * Texture::Width + x] = 0;
    CHECK(columns.Solid(0, -1) && !columns.Solid(0, 8 * 16) && !columns.Solid(0, -1, repeat << 1));
    CHECK(columns.Solid(0, 8 * 16, repeat << 1) && !columns.Solid(0, 8 * 16, (repeat | flip) << 1));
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
    CHECK(line.Live && line.Left.Open && line.Right.Open && line.Painted);
    CHECK(same(line.Left.Pixel, 0, Line::Layer | 0x102030, 0) && same(line.Right.Pixel, 0, Line::Layer | 0x102030, 0));
    // The same with nothing behind it.
    line = Line().Fill(0, 256, SidePixel::Plain, 0, blue).Read();
    CHECK(line.Live && !line.Painted && line.Left.Pixel.Below == blue);

    // A health bar ends at the border. The world goes on beside it.
    line = Line().Fill(0, 256, SidePixel::Plain, 0, blue).Fill(0, 90, SidePixel::Flat, red).Read();
    CHECK(line.Live && !line.Left.Open && line.Right.Open);
    CHECK(same(line.Left.Pixel, 0, blue, 0) && same(line.Right.Pixel, 0, blue, 0));

    // A closed window or a bar in the color of the background goes on as a surface.
    line = Line().Fill(0, 256, SidePixel::Flat, blue).Fill(60, 200, SidePixel::Plain, 0).Read();
    CHECK(line.Live && !line.Left.Open && !line.Right.Open);
    CHECK(same(line.Left.Pixel, blue, 0, flat) && same(line.Right.Pixel, blue, 0, flat));

    // Fades and transparency of the 3D layer go on.
    for (const auto mode : {SidePixel::Brighter, SidePixel::Darker, SidePixel::Blend})
    {
        line = Line().Fill(0, 256, mode, red, blue, 9 << 8).Read();
        CHECK(line.Left.Open && same(line.Left.Pixel, red, blue, uint32_t(mode) << 24 | 9 << 8));
    }

    // A tint has one color nearly everywhere. A figure in front of it changes nothing.
    line = Line().Fill(0, 256, SidePixel::Overlay, red, blue, 8 << 16 | 8 << 8).Fill(0, 40, SidePixel::Flat, Line::Layer).Read();
    CHECK(line.Live && !line.Left.Open && line.Right.Open);
    CHECK(same(line.Left.Pixel, red, blue, 1 << 24 | 8 << 16 | 8 << 8) && line.Right.Pixel.Effect == line.Left.Pixel.Effect);
    // Clouds have many colors. They go on as a mirror image.
    Line clouds;
    for (int x = 0; x < 256; x++) clouds.Fill(x, x + 1, x == 100 ? SidePixel::Plain : SidePixel::Overlay, Line::Layer | x, blue, 8 << 16 | 8 << 8);
    line = clouds.Read();
    CHECK(line.Left.Open && (line.Left.Pixel.Effect & SidePixel::MirrorOverlay) && (line.Right.Pixel.Effect >> 24 & 0xF) == SidePixel::Plain);
    // A half transparent message does not.
    line = Line().Fill(0, 256, SidePixel::Plain, 0, blue).Fill(0, 100, SidePixel::Overlay, red, blue).Read();
    CHECK(same(line.Left.Pixel, 0, blue, 0));

    // Films in Phantom Hourglass hide one pixel at each border. The world goes on from there.
    for (const int hidden : {1, 4, 5})
    {
        line = Line().Fill(0, 256, SidePixel::Flat, blue).Fill(hidden, 256 - hidden, SidePixel::Blend, blue, red).Read();
        const bool trimmed = hidden <= SideEnd::MaxHidden;
        CHECK(line.Live && line.Left.Open == trimmed && line.Right.Open == trimmed);
        CHECK(line.Left.Hidden == (trimmed ? hidden : 0) && line.Right.Hidden == line.Left.Hidden);
        CHECK(trimmed ? same(line.Left.Pixel, blue, red, SidePixel::Blend << 24) : same(line.Left.Pixel, blue, 0, flat));
    }

    // The map in the same game slides over the world. Its ragged edge has a few empty pixels at the
    // border, which is not a closed window. The world goes on beside it. A bar with text stays closed.
    constexpr uint32_t paper = Line::Layer | 0x122C36;
    for (const int gap : {1, 3, 4, 5, 40})
    {
        line = Line().Fill(0, 256, SidePixel::Flat, blue).Fill(gap, 256 - gap, SidePixel::Flat, paper).Read();
        CHECK(!line.Left.Open && !line.Right.Open && line.Left.Hidden == 0 && line.Right.Hidden == 0);
        for (const SidePixel& pixel : {line.Left.Pixel, line.Right.Pixel})
            CHECK(gap <= SideEnd::MaxHidden ? same(pixel, 0, 0, SidePixel::Plain << 24) : same(pixel, blue, 0, flat));
    }
    // It covers only the left part of this line.
    line = Line().Fill(0, 256, SidePixel::Blend, blue, red).Fill(0, 2, SidePixel::Flat, blue).Fill(2, 100, SidePixel::Flat, paper).Read();
    CHECK(!line.Left.Open && line.Right.Open && same(line.Left.Pixel, blue, red, SidePixel::Blend << 24));

    // The pockets in Animal Crossing cover all but one pixel at each border. That is no view.
    for (const int rest : {1, 4, 5})
    {
        line = Line().Fill(0, 256, SidePixel::Blend, blue, red).Fill(rest, 256 - rest, SidePixel::Flat, paper).Read();
        const bool view = rest > SideEnd::MaxHidden;
        CHECK(line.Live && line.Left.Open == view && line.Right.Open == view);
        CHECK(line.Left.Hidden == 0 && same(line.Left.Pixel, blue, red, SidePixel::Blend << 24));
    }
    // While they slide in, one border is still open.
    line = Line().Fill(0, 256, SidePixel::Blend, blue, red).Fill(100, 255, SidePixel::Flat, paper).Read();
    CHECK(line.Left.Open && !line.Right.Open && same(line.Right.Pixel, blue, red, SidePixel::Blend << 24));

    // Only what is behind the world can give light to it.
    CHECK(!Line().Fill(0, 256, SidePixel::Plain, 0).Fill(0, 90, SidePixel::Flat, red, red).Read().Lit);
    CHECK(Line().Fill(0, 256, SidePixel::Plain, 0).Fill(100, 101, SidePixel::Plain, 0, Line::Layer | 1).Read().Lit);

    // A line without 3D has nothing to go on with, except a single color.
    line = Line().Fill(0, 256, SidePixel::Flat, red).Read();
    CHECK(!line.Live && same(line.Left.Pixel, red, 0, flat));
    line = Line().Fill(0, 256, SidePixel::Flat, red).Fill(100, 120, SidePixel::Flat, blue).Read();
    CHECK(!line.Live && !line.Left.Open && same(line.Left.Pixel, 0, 0, 0));

    // An LCD that is off or shows a picture from memory has no layers.
    for (const uint32_t mode : {0u, 2u, 3u})
    {
        Line other = Line().Fill(0, 256, SidePixel::Plain, red, red);
        other.Values[768] = mode << 16;
        line = other.Read();
        CHECK(!line.Live && !line.Left.Open && same(line.Left.Pixel, 0, 0, flat) && same(line.Right.Pixel, 0, 0, flat));
    }
}

void boxes()
{
    constexpr uint32_t blue = Line::Backdrop | 0x3F0000, white = Line::Layer | 0x3F3F3F;
    const auto picture = [](auto&& draw)
    {
        std::array<SideLine, 192> lines;
        for (int y = 0; y < 192; y++)
        {
            Line line;
            line.Fill(0, 256, SidePixel::Blend, 0, blue);
            draw(line, y);
            lines[y] = line.Read();
        }
        EndBoxes(lines.data(), 192);
        return lines;
    };
    const auto isClear = [&](const SidePixel& pixel) { return same(pixel, 0, blue, SidePixel::Blend << 24); };

    // A speech bubble that one can see through ends on the LCD, whatever is written in it.
    for (const bool text : {false, true})
    {
        const auto lines = picture([&](Line& line, int y)
        {
            if (y < 140 || y >= 185) return;
            for (int x = 16; x < 240; x++)
                line.Fill(x, x + 1, SidePixel::Overlay, text && x % 3 ? Line::Layer : white, blue, 8 << 16 | 8 << 8);
        });
        CHECK(lines[150].Covered && !lines[100].Covered);
        for (const SideLine& line : lines) CHECK(isClear(line.Left.Pixel) && isClear(line.Right.Pixel));
    }
    // It may touch one border.
    auto lines = picture([&](Line& line, int y) { if (y >= 140) line.Fill(0, 230, SidePixel::Overlay, white, blue, 8 << 8); });
    CHECK(same(lines[150].Left.Pixel, white, blue, 1 << 24 | 8 << 8) && isClear(lines[150].Right.Pixel) && isClear(lines[100].Left.Pixel));

    // A fade covers everything. A cloud may have a gap at the border, and goes on in every line.
    lines = picture([&](Line& line, int) { line.Fill(0, 256, SidePixel::Overlay, white, blue, 8 << 8); });
    for (const SideLine& line : lines) CHECK(line.Left.Pixel.Top == white && line.Right.Pixel.Top == white);
    lines = picture([&](Line& line, int y)
    {
        for (int x = y % 5 ? 0 : 20; x < 256; x++) line.Fill(x, x + 1, SidePixel::Overlay, Line::Layer | x, blue, 8 << 16 | 8 << 8);
    });
    for (const SideLine& line : lines) CHECK((line.Left.Pixel.Effect & SidePixel::MirrorOverlay) && (line.Right.Pixel.Effect & SidePixel::MirrorOverlay));
}

/// The world through a window that is as wide in every line as the function says. The DS counts its
/// borders from 0 to 255, so it cannot include the last column. All around it is black.
std::array<SideLine, 192> through(const std::function<std::pair<double, double>(double)>& window)
{
    std::array<SideLine, 192> lines;
    for (int y = 0; y < 192; y++)
    {
        const auto border = [](double x) { return int(std::clamp(std::round(x), 0., 255.)); };
        const auto [from, to] = window(y + 0.5);
        lines[y] = Line().Fill(0, 256, SidePixel::Flat, Line::Layer, 0, SidePixel::Windowed)
            .Fill(border(from), std::max(border(from), border(to)), SidePixel::Blend, 0, Line::Backdrop | 0x3F0000).Read();
    }
    EndBoxes(lines.data(), 192);
    EndCircle(lines.data(), 192);
    return lines;
}

void circles()
{
    // The border between black and the view goes on beside the LCD where it left it.
    int beyond = 0, inside = 0;
    for (const double radius : {150., 140., 130., 127., 100.}) for (const double x : {128., 115., 150.}) for (const double y : {96., 80.})
    for (const int late : {0, 2}) // so many lines still have the step before
    {
        const auto half = [&](double line, double r) { return std::sqrt(std::max(0., r * r - (line - y) * (line - y))); };
        const auto lines = through([&](double line)
        {
            const double r = line < late ? radius + 11 : radius;
            return std::pair(x - half(line, r), x + half(line, r));
        });
        for (int i = late; i < 192; i++)
        {
            for (const auto& [end, reach] : {std::pair(lines[i].Left, half(i + 0.5, radius) - x), std::pair(lines[i].Right, half(i + 0.5, radius) + x - 256)})
            {
                if (end.Closed > SideEnd::MaxHidden) CHECK(end.Pixel.Effect == SidePixel::Flat << 24 && !(end.Pixel.Top & 0xFFFFFF) && !end.Open);
                else CHECK(std::abs(end.Reach - std::max(0., reach)) < 3);
                // The view fills up what a window trims, but not what the circle hides.
                if (end.Closed <= SideEnd::MaxHidden && std::abs(reach) > 1.5) CHECK(end.Hidden == (reach > 0 ? end.Closed : 0));
                beyond += end.Closed <= SideEnd::MaxHidden && end.Reach > 8;
                inside += end.Closed > 0 && end.Closed <= SideEnd::MaxHidden && reach < -1.5;
            }
        }
    }
    CHECK(beyond > 2000 && inside > 200);

    // Other shapes do not say how they go on: bars, a frame with round corners, and a curtain.
    const auto isWide = [](const auto& lines)
    {
        return std::all_of(lines.begin(), lines.end(), [](const SideLine& line) { return line.Left.Reach == 255 && line.Right.Reach == 255; });
    };
    CHECK(isWide(through([](double y) { return y > 24 && y < 168 ? std::pair(0., 255.) : std::pair(0., 0.); })));
    for (const double corner : {6., 12., 16., 30., 60.}) CHECK(isWide(through([&](double y)
    {
        const double into = std::max(0., corner - std::min(y, 192 - y)), cut = corner - std::sqrt(corner * corner - into * into);
        return std::pair(cut, 256 - cut);
    })));
    CHECK(isWide(through([](double) { return std::pair(60., 190.); })));
    CHECK(isWide(through([](double y) { return std::pair(y / 2, 255.); })));

    // A text box on the lower bar of a film scene, as measured in Phantom Hourglass. A circle fits its
    // round corners. A blinking arrow changes the shape, so the sides would flicker with it.
    constexpr int box[] = {16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 17, 17, 18, 18, 19, 20, 21, 23, 25};
    for (int moved = -15; moved <= 40; moved++) for (const bool above : {false, true}) for (const bool otherBar : {true, false})
    {
        std::array<SideLine, 192> film;
        for (int i = 0; i < 192; i++)
        {
            const int y = above ? 191 - i : i;
            Line line;
            line.Fill(0, 256, SidePixel::Flat, Line::Layer, 0, SidePixel::Windowed);
            if (y >= 171) line.Fill(box[y - 171] + moved, 256 - box[y - 171] - moved, SidePixel::Flat, Line::Layer | 0x3F3F3F);
            else if (y >= 21 || !otherBar) line.Fill(1, 255, SidePixel::Blend, 0, Line::Backdrop | 0x3F0000);
            film[i] = line.Read();
        }
        EndBoxes(film.data(), 192);
        EndCircle(film.data(), 192);
        CHECK(isWide(film));
        for (int y = 22; y < 170; y++) CHECK(film[y].Left.Hidden == 1 && film[y].Right.Hidden == 1 && film[y].Left.Open && film[y].Right.Open);
    }

    // The same shape cut out of the 3D layer is no circle either, because the view above it is open.
    CHECK(isWide(through([&](double y)
    {
        const int cut = y < 21 ? 128 : y < 171 ? 1 : box[int(y - 171)];
        return std::pair(double(cut), 256. - cut);
    })));
    // A circle may close a film scene with its bars. Beside the bars it stays black.
    const auto last = through([](double y)
    {
        const double half = y < 21 || y > 171 ? 0 : std::sqrt(std::max(0., 135. * 135 - (y - 96) * (y - 96)));
        return std::pair(128 - half, 128 + half);
    });
    for (int y = 0; y < 192; y++)
    {
        const double reach = std::sqrt(135. * 135 - (y + 0.5 - 96) * (y + 0.5 - 96)) - 128;
        if (y > 21 && y < 170) CHECK(std::abs(last[y].Left.Reach - std::max(0., reach)) < 3 && std::abs(last[y].Right.Reach - std::max(0., reach)) < 3);
        else if (y < 20 || y > 171) CHECK(last[y].Left.Pixel.Effect == SidePixel::Flat << 24 && !(last[y].Left.Pixel.Top & 0xFFFFFF));
    }

    // A black menu in a window is a surface, and one in other colors ends on the LCD.
    SideLine line = Line().Fill(0, 256, SidePixel::Blend, 0).Fill(200, 256, SidePixel::Flat, Line::Layer, 0, SidePixel::Windowed).Read();
    CHECK(!line.Right.Open && line.Right.Pixel.Effect == SidePixel::Flat << 24 && line.Left.Open);
    line = Line().Fill(0, 256, SidePixel::Blend, 0).Fill(200, 256, SidePixel::Flat, Line::Layer | 1, 0, SidePixel::Windowed).Read();
    CHECK(!line.Right.Open && line.Right.Pixel.Effect == SidePixel::Blend << 24);
    // So does the black border of a picture that is no window.
    line = Line().Fill(0, 256, SidePixel::Blend, 0).Fill(200, 256, SidePixel::Flat, Line::Layer).Read();
    CHECK(!line.Right.Open && line.Right.Pixel.Effect == SidePixel::Blend << 24);
}

/// How many pictures the sides stay after everything has changed to these numbers.
int lasting(int open, int bands, Empty empty = Empty::Plain)
{
    SideSwitch sides;
    if (!sides.Update(384, 48, empty)) return -1;
    for (int i = 0; i < 1000; i++) if (!sides.Update(open, bands, empty)) return i;
    return 1000;
}

bool begins(int open, int bands, Empty empty) { return SideSwitch().Update(open, bands, empty); }

void switches()
{
    CHECK(!begins(384, 11, Empty::Plain) && begins(384, 12, Empty::Plain));
    CHECK(!begins(384, 19, Empty::Painted) && begins(384, 20, Empty::Painted));
    CHECK(!begins(95, 48, Empty::Plain) && begins(96, 48, Empty::Plain));
    // In a dark room a single shelf may reach beyond the LCD.
    CHECK(!begins(384, 0, Empty::Black) && begins(384, 1, Empty::Black) && !begins(95, 48, Empty::Black));
    CHECK(lasting(384, 1, Empty::Black) == 1000 && lasting(384, 0, Empty::Black) == 15 && lasting(31, 48, Empty::Black) == 0);
    // A camera that turns to the sky keeps the sides. A menu loses them soon.
    CHECK(lasting(384, 4) == 1000 && lasting(32, 48) == 1000);
    CHECK(lasting(384, 3) == 60 && lasting(384, 0) == 15 && lasting(31, 48) == 0);
    // One full picture starts the time again.
    SideSwitch sides;
    sides.Update(384, 48, Empty::Painted);
    for (int i = 0; i < 200; i++) CHECK(sides.Update(384, i % 10 ? 0 : 4, Empty::Painted));
}
}

int main()
{
    cuts();
    places();
    kinds();
    bands();
    formats();
    flats();
    covers();
    solids();
    lines();
    boxes();
    circles();
    switches();
    printf("%d of %d checks passed\n", checks - failures, checks);
    return failures != 0;
}

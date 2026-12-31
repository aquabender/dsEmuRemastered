// Checks sharper textures without a game or OpenGL. Run it with test_textures.py.
#define XXH_INLINE_ALL
#include "GPU3D_Texcache.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <memory>
#include <set>
#include <stdio.h>
#include <thread>
#include <vector>

#include "GPU3D.h"
#include "SeenTextures.h"
#include "SurfaceBorders.h"
#include "TextureFilter.h"

using namespace Twinleaf;

namespace
{
int failures = 0, checks = 0;

#define CHECK(condition) \
    do { checks++; if (!(condition)) { failures++; printf("FAILED line %d: %s\n", __LINE__, #condition); } } while (0)

constexpr TextureStyle Styles[] = {TextureStyle::Smooth, TextureStyle::Sharp};
constexpr u8 Clamp = 0, Repeat = 1, Mirror = 2;
const std::atomic<bool> Go = false;

/// The same numbers in every run.
u32 random(u32 limit)
{
    static u32 state = 7;
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state % limit;
}

struct Color
{
    u8 Channel[4];
    bool operator==(const Color& other) const { return !memcmp(Channel, other.Channel, 4); }
};

constexpr Color White {248, 248, 248, 248}, Black {0, 0, 0, 248}, Hidden {0, 0, 0, 0};

/// DS colors have 32 levels, and the filter gets eighths of them.
Color level(int red, int green, int blue, int alpha = 31) { return {u8(red * 8), u8(green * 8), u8(blue * 8), u8(alpha * 8)}; }
Color anyColor() { return level(random(32), random(32), random(32)); }

PlainTexture paint(int width, int height, const std::function<Color(int, int)>& color, u8 wrapX = Clamp, u8 wrapY = Clamp)
{
    PlainTexture result;
    result.Width = width;
    result.Height = height;
    result.Wrap[0] = wrapX;
    result.Wrap[1] = wrapY;
    for (int i = 0; i < width * height; i++)
    {
        const Color texel = color(i % width, i / width);
        result.Texels.insert(result.Texels.end(), texel.Channel, texel.Channel + 4);
    }
    return result;
}

Color texel(const PlainTexture& texture, int x, int y)
{
    Color result;
    memcpy(result.Channel, &texture.Texels[(y * texture.Width + x) * 4], 4);
    return result;
}

const u8* pixel(const LargeTexture& large, int x, int y) { return &large.Image.Pixels[(size_t(y) * large.Image.Width + x) * 4]; }

LargeTexture enlarge(const PlainTexture& texture, TextureStyle style) { return Enlarge(texture, style, Go); }

/// One channel of a visible DS color in the finished picture.
int full(int eighths) { return (eighths * 255 + 124) / 248; }

/// The largest difference of two pictures, and how many pixels differ by more than that.
struct Difference
{
    int Largest = 0;
    double Share = 0;
};

Difference compare(const LargeTexture& one, const std::function<const u8*(int, int)>& other, int allowed = 0)
{
    Difference result;
    for (int y = 0; y < one.Image.Height; y++)
        for (int x = 0; x < one.Image.Width; x++)
        {
            int largest = 0;
            for (int i = 0; i < 4; i++) largest = std::max(largest, abs(pixel(one, x, y)[i] - other(x, y)[i]));
            result.Largest = std::max(result.Largest, largest);
            result.Share += largest > allowed;
        }
    result.Share /= double(one.Image.Width) * one.Image.Height;
    return result;
}

// Pictures

/// Stones with joints. It goes on over its edges when it is repeated.
PlainTexture ground(int size, u8 wrap = Repeat)
{
    int centers[12][2];
    Color colors[12];
    for (int i = 0; i < 12; i++)
    {
        centers[i][0] = random(size);
        centers[i][1] = random(size);
        colors[i] = level(12 + random(12), 10 + random(10), 8 + random(8));
    }
    return paint(size, size, [&](int x, int y) {
        int closest = 1 << 30, second = 1 << 30, stone = 0;
        for (int i = 0; i < 12; i++)
        {
            const auto distance = [&](int a, int b) { const int d = abs(a - b) % size; return std::min(d, size - d); };
            const int dx = distance(x, centers[i][0]), dy = distance(y, centers[i][1]), d = dx * dx + dy * dy;
            if (d < closest) second = closest, closest = d, stone = i;
            else second = std::min(second, d);
        }
        return second - closest < size ? level(4, 4, 5) : colors[stone];
    }, wrap, wrap);
}

PlainTexture noise(int width, int height) { return paint(width, height, [](int, int) { return anyColor(); }); }

/// Some rectangles and discs over each other.
PlainTexture shapes(int width, int height)
{
    struct Shape { int X, Y, Size; bool Round; Color Fill; };
    std::vector<Shape> all;
    for (int i = 0; i < 9; i++) all.push_back({int(random(width)), int(random(height)), int(3 + random(9)), i % 2 == 0, anyColor()});
    return paint(width, height, [&](int x, int y) {
        Color result = level(20, 24, 28);
        for (const Shape& shape : all)
        {
            const int dx = x - shape.X, dy = y - shape.Y;
            if (shape.Round ? dx * dx + dy * dy <= shape.Size * shape.Size : std::max(abs(dx), abs(dy)) <= shape.Size)
                result = shape.Fill;
        }
        return result;
    });
}

/// A crown on a trunk that ends at the lower edge.
PlainTexture tree(u8 wrap)
{
    return paint(32, 32, [](int x, int y) {
        if ((x - 16) * (x - 16) + (y - 12) * (y - 12) < 64) return level(4, 20 + (x + y) % 3, 6);
        return y >= 12 && abs(x - 16) < 3 ? level(14, 8, 3) : Hidden;
    }, wrap, wrap);
}

PlainTexture letters()
{
    // "Rae5g8%" with strokes of one pixel.
    constexpr const char* Rows[] = {
        "####.................####.........####..##..#.",
        "#...#................#...........#....#.##..#.",
        "#...#..###...###.....#.......###.#....#....#..",
        "####......#.#...#....####...#..#..####....#...",
        "#.#....####.#####........#..#..#.#....#..#....",
        "#..#..#...#.#............#...###.#....#.#..##.",
        "#...#..####..###.....####......#..####..#..##.",
        "............................###...............",
    };
    return paint(64, 16, [](int x, int y) {
        return x >= 4 && x < 50 && y >= 4 && y < 12 && Rows[y - 4][x - 4] == '#' ? level(30, 29, 22) : level(3, 9, 8);
    });
}

// Checks

/// What the core reads, one number for each texel: six bits per color and five for alpha.
std::vector<u32> seen;

struct Loader
{
    int GenerateTexture(u32, u32, u32) { return 1; }
    void UploadTexture(int, u32 width, u32 height, u32, u32* data) { seen.assign(data, data + width * height); }
    void DeleteTexture(int) {}
};

void formats()
{
    // Only the two copies of the video memory are used.
    std::vector<u64> memory(sizeof(melonDS::GPU) / 8 + 1);
    auto& gpu = *reinterpret_cast<melonDS::GPU*>(memory.data());
    for (u8& value : gpu.VRAMFlat_Texture) value = random(256);
    for (u8& value : gpu.VRAMFlat_TexPal) value = random(256);

    int blends = 0;
    for (u32 format = 1; format < 8; format++)
        for (const u32 address : {0u, 0x1238u, 0x40000u, 0x4F000u, 0x7F800u})
            for (const u32 size : {0u, 1u, 0x13u, 0x24u, 0x30u})
                for (const u32 palette : {0u, 0x123u, 0x1FF0u})
                    for (const u32 clear : {0u, 1u})
                    {
                        // Compressed textures have their colors in another part of the memory.
                        const u32 start = format == 5 ? address & ~0x20007u : address;
                        const u32 param = start >> 3 | size << 20 | format << 26 | clear << 29;
                        const auto core = std::make_unique<melonDS::Texcache<Loader, int>>(Loader());
                        int handle;
                        u32 layer, *helper;
                        core->GetTexture(gpu, param, palette, handle, layer, helper);
                        const PlainTexture own = DecodeTexture(param, palette, gpu.VRAMFlat_Texture, gpu.VRAMFlat_TexPal);
                        CHECK(own.Width == 8 << (size & 7) && own.Height == 8 << (size >> 3) && own.Texels.size() == seen.size() * 4);
                        bool same = own.Texels.size() == seen.size() * 4;
                        for (size_t i = 0; i < seen.size() && same; i++)
                        {
                            // The color of a clear texel does not matter.
                            for (int channel = 0; channel < 3 && seen[i] >> 24; channel++)
                            {
                                const int value = own.Texels[i * 4 + channel], whole = value / 8;
                                same = same && u32(whole ? whole * 2 + 1 : 0) == (seen[i] >> (8 * channel) & 63);
                                blends += value % 8 != 0;
                            }
                            same = same && own.Texels[i * 4 + 3] == (seen[i] >> 24) * 8;
                        }
                        CHECK(same);
                    }
    // The core rounds mixed colors down, the filter must not.
    CHECK(blends > 1000);

    for (const u32 wrap : {0u, 1u, 2u, 3u, 5u, 10u, 15u})
    {
        const PlainTexture own = DecodeTexture(wrap << 16 | 7u << 26, 0, gpu.VRAMFlat_Texture, gpu.VRAMFlat_TexPal);
        for (int axis = 0; axis < 2; axis++)
            CHECK(own.Wrap[axis] == (wrap >> axis & 1 ? (wrap >> (axis + 2) & 1 ? Mirror : Repeat) : Clamp));
    }

    // Both mixes of a compressed texture, to an eighth of a level.
    std::fill(std::begin(gpu.VRAMFlat_Texture), std::end(gpu.VRAMFlat_Texture), 0);
    gpu.VRAMFlat_TexPal[0] = 31;                          // Red 31
    gpu.VRAMFlat_TexPal[1] = 0;
    gpu.VRAMFlat_TexPal[2] = 6;                           // Red 6, green 5
    gpu.VRAMFlat_TexPal[3] = 0;
    gpu.VRAMFlat_TexPal[2] |= (5 << 5) & 0xFF;
    gpu.VRAMFlat_Texture[0] = 0b11100100;
    gpu.VRAMFlat_Texture[0x20001] = 3 << 6;
    PlainTexture mixed = DecodeTexture(5u << 26, 0, gpu.VRAMFlat_Texture, gpu.VRAMFlat_TexPal);
    CHECK((texel(mixed, 2, 0) == Color {31 * 5 + 6 * 3, 5 * 3, 0, 248}));
    CHECK((texel(mixed, 3, 0) == Color {31 * 3 + 6 * 5, 5 * 5, 0, 248}));
    gpu.VRAMFlat_Texture[0x20001] = 1 << 6;
    mixed = DecodeTexture(5u << 26, 0, gpu.VRAMFlat_Texture, gpu.VRAMFlat_TexPal);
    CHECK((texel(mixed, 2, 0) == Color {(31 + 6) * 4, 5 * 4, 0, 248}));
    CHECK(texel(mixed, 3, 0).Channel[3] == 0);
}

void sizes()
{
    for (const int width : {8, 16, 32, 64, 128, 256, 512, 1024})
        for (const int height : {8, 64, 128, 256, 1024})
        {
            const int longer = std::max(width, height), scale = longer <= 128 ? 4 : longer <= 512 ? 2 : 1;
            CHECK(Enlargement(width, height) == scale);
        }
    for (const auto& [width, height] : {std::pair {8, 8}, {8, 128}, {128, 8}, {16, 256}, {512, 8}})
    {
        const LargeTexture large = enlarge(noise(width, height), TextureStyle::Sharp);
        const int scale = std::max(width, height) <= 128 ? 4 : 2;
        CHECK(large.Image.Valid() && large.Image.Width == width * scale && large.Image.Height == height * scale);
    }
    CHECK(!enlarge(noise(1024, 8), TextureStyle::Smooth).Image.Valid());
    PlainTexture broken = noise(16, 16);
    broken.Texels.pop_back();
    CHECK(!enlarge(broken, TextureStyle::Smooth).Image.Valid());
    CHECK(!enlarge({}, TextureStyle::Smooth).Image.Valid());
    const std::atomic<bool> stop = true;
    CHECK(!Enlarge(noise(64, 64), TextureStyle::Sharp, stop).Image.Valid());
}

/// A plain area keeps its exact color, up to one texel beside something else.
void plainAreas()
{
    for (const TextureStyle style : Styles)
    {
        for (const u8 wrap : {Clamp, Repeat, Mirror})
            for (int value = 0; value <= 248; value += 31)
            {
                const LargeTexture large = enlarge(paint(16, 8, [&](int, int) { return Color {u8(value), 0, 248, 248}; }, wrap, wrap), style);
                const u8 wanted[4] = {u8(full(value)), 0, 255, 255};
                CHECK(compare(large, [&](int, int) { return wanted; }).Largest == 0);
            }
        const u8 veil[4] = {u8(std::lround(100. / 248 * 120 / 248 * 255)), 0, 0, u8(full(120))};
        CHECK(compare(enlarge(paint(16, 16, [](int, int) { return Color {100, 0, 0, 120}; }), style), [&](int, int) { return veil; }).Largest <= 1);

        for (int round = 0; round < 6; round++)
        {
            const PlainTexture texture = shapes(round % 2 ? 64 : 32, 32);
            const LargeTexture large = enlarge(texture, style);
            int plain = 0, exact = 0;
            for (int y = 2; y < large.Image.Height - 2; y++)
                for (int x = 2; x < large.Image.Width - 2; x++)
                {
                    const int left = (x - 2) / 4, top = (y - 2) / 4;
                    const Color color = texel(texture, left, top);
                    bool same = true;
                    for (int i = 0; i < 16; i++)
                        same = same && color == texel(texture, std::clamp(left - 1 + i % 4, 0, texture.Width - 1), std::clamp(top - 1 + i / 4, 0, texture.Height - 1));
                    if (!same) continue;
                    plain++;
                    for (int i = 0; i < 4; i++) same = same && pixel(large, x, y)[i] == full(color.Channel[i]);
                    exact += same;
                }
            CHECK(plain > 300 && exact == plain);
        }
    }
}

/// No pixel is brighter or darker than what is around it, so there are no rims.
void noRims()
{
    for (const TextureStyle style : Styles)
        for (int round = 0; round < 4; round++)
        {
            const PlainTexture texture = round % 2 ? noise(32, 32) : shapes(32, 32);
            const LargeTexture large = enlarge(texture, style);
            // The smooth style stays between the 16 texels around a pixel. The sharp one takes such colors from beside it.
            const int more = style == TextureStyle::Smooth ? 1 : 4;
            bool inside = true;
            for (int y = 0; y < large.Image.Height; y++)
                for (int x = 0; x < large.Image.Width; x++)
                    for (int channel = 0; channel < 3; channel++)
                    {
                        int low = 255, high = 0;
                        const int left = (x + 2) / 4 - 1, top = (y + 2) / 4 - 1;
                        for (int ty = top - more; ty <= top + 1 + more; ty++)
                            for (int tx = left - more; tx <= left + 1 + more; tx++)
                            {
                                const int value = full(texel(texture, std::clamp(tx, 0, 31), std::clamp(ty, 0, 31)).Channel[channel]);
                                low = std::min(low, value);
                                high = std::max(high, value);
                            }
                        const int value = pixel(large, x, y)[channel];
                        inside = inside && value >= low - 1 && value <= high + 1;
                    }
            CHECK(inside);
        }
}

/// A texture looks as if it was cut out of the endless surface that the game covers with it.
void seams()
{
    for (const TextureStyle style : Styles)
        for (const u8 wrapX : {Clamp, Repeat, Mirror})
            for (const u8 wrapY : {Clamp, Repeat, Mirror})
                for (int round = 0; round < 2; round++)
                {
                    const int size = 32;
                    PlainTexture texture = round ? ground(size) : paint(size, size, [](int x, int y) {
                        // Waves, so that it also fits without a hard border.
                        return level(16 + std::lround(12 * sin(x * M_PI / 8)), 16 + std::lround(9 * cos((x + 2 * y) * M_PI / 16)),
                            31, 12 + std::lround(12 * sin(y * M_PI / 8 + 1)));
                    });
                    texture.Wrap[0] = wrapX;
                    texture.Wrap[1] = wrapY;
                    const auto place = [&](int at, u8 wrap) {
                        if (wrap == Clamp) return std::clamp(at, 0, size - 1);
                        at = (at + 4 * size) % (2 * size);
                        return at < size ? at : wrap == Repeat ? at - size : 2 * size - 1 - at;
                    };
                    // The filter works in rows of 32 texels. They must not show either, so this is no multiple of them.
                    const int before = 39;
                    const PlainTexture surface = paint(size + 2 * before, size + 2 * before,
                        [&](int x, int y) { return texel(texture, place(x - before, wrapX), place(y - before, wrapY)); });
                    const LargeTexture large = enlarge(texture, style), whole = enlarge(surface, style);
                    CHECK(large.Apart == 0);
                    CHECK(compare(large, [&](int x, int y) { return pixel(whole, x + 4 * before, y + 4 * before); }).Largest == 0);
                }
}

/// Games leave repeat on for pictures that are only there once.
void edges()
{
    for (const TextureStyle style : Styles)
    {
        const LargeTexture once = enlarge(tree(Clamp), style), repeated = enlarge(tree(Repeat), style);
        CHECK(once.Apart == 0 && repeated.Apart == 2);
        CHECK(compare(repeated, [&](int x, int y) { return pixel(once, x, y); }).Largest == 0);
        CHECK(enlarge(tree(Mirror), style).Apart == 0);
        // Nothing of the trunk above the crown.
        int above = 0;
        for (int x = 0; x < 128; x++)
            for (int y = 0; y < 8; y++) above += pixel(repeated, x, y)[3];
        CHECK(above == 0);

        // A fence goes on to the sides, but its lower end has nothing to do with its upper one.
        const PlainTexture fence = paint(32, 32, [](int x, int y) {
            return (y >= 6 && x % 8 > 1 && x % 8 < 6) || (y >= 12 && y < 17) ? level(20, 14, 8) : Hidden;
        }, Repeat, Repeat);
        CHECK(enlarge(fence, style).Apart == 2);
        PlainTexture turned = paint(32, 32, [&](int x, int y) { return texel(fence, y, x); }, Repeat, Repeat);
        CHECK(enlarge(turned, style).Apart == 1);

        // A sky, blue above and light below, repeated to the sides.
        CHECK(enlarge(paint(64, 32, [](int, int y) { return level(y * 28 / 31, 10 + y * 20 / 31, 28); }, Repeat, Repeat), style).Apart == 2);
        // Grass is never quite the same on both sides, and still belongs together.
        CHECK(enlarge(paint(32, 32, [](int, int) { return level(6 + random(4), 18 + random(6), 4); }, Repeat, Repeat), style).Apart == 0);
        // In a few pictures a joint happens to run along the edge.
        int mistakes = 0;
        for (int i = 0; i < 100; i++) mistakes += enlarge(ground(i < 90 ? 16 << i % 3 : 128), style).Apart != 0;
        CHECK(mistakes < 10);
    }
}

/// Left and right, above and below, and both axes are treated alike.
void directions()
{
    for (const TextureStyle style : Styles)
        for (int round = 0; round < 4; round++)
        {
            const PlainTexture texture = round < 2 ? shapes(32, 32) : round == 2 ? letters() : tree(Clamp);
            const int w = texture.Width, h = texture.Height;
            const LargeTexture large = enlarge(texture, style);
            const LargeTexture flipped = enlarge(paint(w, h, [&](int x, int y) { return texel(texture, w - 1 - x, y); }), style);
            const LargeTexture upsideDown = enlarge(paint(w, h, [&](int x, int y) { return texel(texture, x, h - 1 - y); }), style);
            const LargeTexture turned = enlarge(paint(h, w, [&](int x, int y) { return texel(texture, y, x); }), style);
            CHECK(compare(large, [&](int x, int y) { return pixel(flipped, 4 * w - 1 - x, y); }, 2).Share < .002);
            CHECK(compare(large, [&](int x, int y) { return pixel(upsideDown, x, 4 * h - 1 - y); }, 2).Share < .002);
            CHECK(compare(large, [&](int x, int y) { return pixel(turned, y, x); }, 2).Share < .002);
        }
}

/// Clear texels have a color too, which can be anything. It must never show.
void hiddenColors()
{
    for (const TextureStyle style : Styles)
    {
        const PlainTexture clean = tree(Clamp);
        const LargeTexture large = enlarge(clean, style);
        const LargeTexture other = enlarge(paint(32, 32, [&](int x, int y) {
            Color color = texel(clean, x, y);
            if (!color.Channel[3]) color = {u8(random(249)), u8(random(249)), u8(random(249)), 0};
            return color;
        }), style);
        CHECK(compare(large, [&](int x, int y) { return pixel(other, x, y); }).Largest == 0);

        // The outline of a red disc is red, not dark.
        const LargeTexture disc = enlarge(paint(32, 32, [](int x, int y) {
            return (x - 16) * (x - 16) + (y - 15) * (y - 15) < 130 ? level(31, 0, 0) : Hidden;
        }), style);
        int soft = 0, wrong = 0, green = 0;
        for (int i = 0; i < 128 * 128; i++)
        {
            const u8* at = pixel(disc, i % 128, i / 128);
            soft += at[3] > 0 && at[3] < 255;
            wrong += abs(at[0] - at[3]) > 1;
            green += at[1] + at[2];
        }
        CHECK(soft > 20 && wrong == 0 && green == 0);
        CHECK(compare(enlarge(paint(16, 16, [](int, int) { return Color {248, 9, 100, 0}; }), style),
            [](int, int) { static const u8 nothing[4] {}; return nothing; }).Largest == 0);
    }
}

/// How bright a black and white picture is at a place, given in texels.
double brightness(const LargeTexture& large, double x, double y)
{
    const int scale = 4;
    const double px = x * scale - .5, py = y * scale - .5;
    const int left = std::floor(px), top = std::floor(py);
    double sum = 0;
    for (int i = 0; i < 4; i++)
    {
        const int cx = std::clamp(left + i % 2, 0, large.Image.Width - 1), cy = std::clamp(top + i / 2, 0, large.Image.Height - 1);
        sum += pixel(large, cx, cy)[1] / 255. * (i % 2 ? px - left : 1 - px + left) * (i / 2 ? py - top : 1 - py + top);
    }
    return sum;
}

/// Small things that belong to the picture stay: single dots, thin lines, letters.
void smallThings()
{
    for (const TextureStyle style : Styles)
    {
        const LargeTexture dot = enlarge(paint(16, 16, [](int x, int y) { return x == 7 && y == 8 ? White : Black; }), style);
        CHECK(brightness(dot, 7.5, 8.5) > .85);
        const LargeTexture hole = enlarge(paint(16, 16, [](int x, int y) { return x == 7 && y == 8 ? Black : White; }), style);
        CHECK(brightness(hole, 7.5, 8.5) < .15);

        // Lines of one texel, from level over 1 in 3 and 1 in 1 to upright.
        for (const auto& [across, down] : {std::pair {1, 0}, {3, 1}, {2, 1}, {1, 1}, {1, -1}, {1, 2}, {1, 3}, {0, 1}})
        {
            const auto onLine = [&, across = across, down = down](int x, int y) {
                const int dx = x - 16, dy = y - 16;
                // The texel that is closest to the line in the direction with fewer steps.
                return abs(down) <= across ? dy == std::lround(double(dx) * down / across) : dx == std::lround(double(dy) * across / down);
            };
            const LargeTexture line = enlarge(paint(32, 32, [&](int x, int y) { return onLine(x, y) ? White : Black; }), style);
            const double length = std::hypot(across, down);
            double weakest = 1, average = 0;
            for (int i = -40; i <= 40; i++)
            {
                const double at = brightness(line, 16.5 + i / 4. * across / length, 16.5 + i / 4. * down / length);
                weakest = std::min(weakest, at);
                average += at / 81;
            }
            CHECK(weakest > .5 && average > .7);
        }

        // Made small again, a new picture is nearly the old one.
        for (int round = 0; round < 4; round++)
        {
            const PlainTexture texture = round == 0 ? letters() : round == 1 ? ground(64, Clamp) : shapes(32, 32);
            const LargeTexture large = enlarge(texture, style);
            double error = 0;
            for (int i = 0; i < texture.Width * texture.Height * 3; i++)
            {
                const int x = i / 3 % texture.Width, y = i / 3 / texture.Width;
                double sum = 0;
                for (int j = 0; j < 16; j++) sum += pixel(large, x * 4 + j % 4, y * 4 + j / 4)[i % 3];
                error += fabs(sum / 16 - full(texel(texture, x, y).Channel[i % 3]));
            }
            CHECK(error / (texture.Width * texture.Height * 3) < 255 * .04);
        }
    }
}

/// What repeats after two texels looks the same on both sides of every texel. It has a direction all the same.
void patterns()
{
    const Color dark = level(4, 12, 22), light = level(14, 22, 31);
    const auto inBox = [](int x, int y) { return x >= 6 && x < 26 && y >= 6 && y < 26; };
    const auto even = [](int at) { return at % 2 == 0; };
    for (const TextureStyle style : Styles)
    {
        for (const bool upright : {false, true})
        {
            // Stripes stay stripes, also at their ends.
            const LargeTexture stripes = enlarge(paint(32, 32, [&](int x, int y) { return inBox(x, y) && even(upright ? x : y) ? White : Black; }), style);
            double darkest = 1, brightest = 0;
            for (int along = 7; along < 25; along++)
                for (int across = 7; across < 25; across++)
                {
                    const double at = upright ? brightness(stripes, across + .5, along + .5) : brightness(stripes, along + .5, across + .5);
                    if (even(across)) darkest = std::min(darkest, at);
                    else brightest = std::max(brightest, at);
                }
            CHECK(darkest > .75 && brightest < .25);
        }

        // Old art mixes two colors like this. The mixed one is even and has the right brightness.
        const std::pair<std::function<bool(int, int)>, double> mixes[] = {
            {[&](int x, int y) { return even(x + y); }, .5}, {[&](int x, int y) { return even(x) && even(y); }, .25},
            {[&](int x, int y) { return !even(x) || even(y); }, .75}};
        for (const auto& [on, share] : mixes)
            for (const u8 wrap : {Clamp, Repeat})
                for (const bool whole : {false, true})
                {
                    const LargeTexture mixed = enlarge(paint(32, 32, [&, on = on](int x, int y) {
                        return (whole || inBox(x, y)) && on(x, y) ? light : dark;
                    }, wrap, wrap), style);
                    // Near its border the mixed color changes. In a picture that ends at its edge, some dots
                    // and the corners of a chessboard stay there.
                    const int from = !whole ? 9 : wrap == Repeat ? 0 : share == .5 ? 1 : 3;
                    int most = 0;
                    for (int i = 0; i < 128 * 128; i++)
                        for (int channel = 0; channel < 3; channel++)
                        {
                            const int x = i % 128, y = i / 128;
                            if (std::min(x, y) < from * 4 || std::max(x, y) >= 128 - from * 4) continue;
                            const double wanted = full(dark.Channel[channel]) + share * (full(light.Channel[channel]) - full(dark.Channel[channel]));
                            most = std::max(most, int(std::lround(fabs(pixel(mixed, x, y)[channel] - wanted))));
                        }
                    CHECK(most <= 2);
                }

        // There is nothing between there and not there, so a pattern of holes stays one.
        const LargeTexture veil = enlarge(paint(32, 32, [&](int x, int y) { return inBox(x, y) && even(x + y) ? light : Hidden; }), style);
        int wrong = 0;
        for (int y = 8; y < 24; y++)
            for (int x = 8; x < 24; x++) wrong += (pixel(veil, x * 4 + 2, y * 4 + 2)[3] > 127) != even(x + y);
        CHECK(wrong == 0);

        // Letters have such places too, but they are small.
        const PlainTexture small = paint(32, 16, [](int x, int y) {
            const int dx = x < 14 ? x - 7 : x - 22, dy = y - 7;
            return x < 14 ? abs(dx) == abs(dy) && abs(dx) < 3 ? White : Black               // x
                          : abs(dx) < 3 && abs(dy) < 3 && (dx == -2 || dy % 2 == 0) ? White : Black; // E
        });
        const LargeTexture large = enlarge(small, style);
        double weakest = 1, strongest = 0;
        for (int y = 5; y < 10; y++)
            for (int x = 5; x < 25; x++)
            {
                const double at = brightness(large, x + .5, y + .5);
                if (texel(small, x, y) == White) weakest = std::min(weakest, at);
                else strongest = std::max(strongest, at);
            }
        CHECK(weakest > .6 && strongest < .4);
    }
}

/// Slow changes stay slow. Sharp must not make steps out of them.
void gradients()
{
    for (const int step : {1, 2, 3})
        for (const auto& [across, down] : {std::pair {1, 0}, {0, 1}, {1, 1}})
        {
            const PlainTexture texture = paint(64, 64, [&, across = across, down = down](int x, int y) {
                const int value = std::min(31, (across * x + down * y) * step / 4);
                return level(value, 31 - value, 8);
            });
            const LargeTexture smooth = enlarge(texture, TextureStyle::Smooth), sharp = enlarge(texture, TextureStyle::Sharp);
            // The steps of the DS itself, one level after the other, are too faint for a border.
            CHECK(compare(sharp, [&](int x, int y) { return pixel(smooth, x, y); }).Largest <= 6);
            int back = 0, jump = 0;
            for (int i = 1; i < 256; i++)
            {
                const int x = across ? i : 128, y = down ? i : 128;
                const int change = pixel(sharp, x, y)[0] - pixel(sharp, x - (across ? 1 : 0), y - (down ? 1 : 0))[0];
                back = std::max(back, -change);
                jump = std::max(jump, change);
            }
            // One level of the DS is 8 of 255.
            CHECK(back <= 1 && jump <= 10);
        }
    // A steep one that has no plain steps: three levels from texel to texel.
    const PlainTexture steep = paint(32, 32, [](int x, int) { return level(std::min(31, std::max(0, x - 8) * 3), 0, 0); });
    const LargeTexture smooth = enlarge(steep, TextureStyle::Smooth), sharp = enlarge(steep, TextureStyle::Sharp);
    CHECK(compare(sharp, [&](int x, int y) { return pixel(smooth, x, y); }).Largest <= 6);
}

/// Stairs become straight lines, and Sharp makes them crisp.
void borders()
{
    for (const TextureStyle style : Styles)
    {
        // Along the texels a border stays exactly where it was.
        const LargeTexture upright = enlarge(paint(16, 16, [](int x, int) { return x < 7 ? Black : White; }), style);
        CHECK(pixel(upright, 25, 30)[0] < 128 && pixel(upright, 30, 30)[0] > 127);
        CHECK(style == TextureStyle::Smooth || (pixel(upright, 27, 30)[0] < 8 && pixel(upright, 28, 30)[0] > 247));

        for (const auto& [across, down] : {std::pair {1, 1}, {2, 1}, {3, 1}, {1, 2}, {1, 3}, {5, 2}})
        {
            const double length = std::hypot(across, down), nx = down / length, ny = -across / length;
            // In whole numbers, because some texels lie exactly on the border. With fractions, each processor rounds them its own way.
            const LargeTexture large = enlarge(paint(32, 32, [&, across = across, down = down](int x, int y) {
                return (2 * x - 31) * down > (2 * y - 31) * across ? White : Black;
            }), style);
            double first = 9, last = -9, widest = 0;
            for (int i = -32; i <= 32; i++)
            {
                const double cx = 16 + i / 4. * across / length, cy = 16 + i / 4. * down / length;
                // Where it gets a tenth, half and nine tenths bright on the way across.
                double places[3] = {9, 9, 9};
                for (double at = -2; at <= 2; at += .02)
                    for (int j = 0; j < 3; j++)
                        if (places[j] == 9 && brightness(large, cx + at * nx, cy + at * ny) > (j == 0 ? .1 : j == 1 ? .5 : .9)) places[j] = at;
                first = std::min(first, places[1]);
                last = std::max(last, places[1]);
                widest = std::max(widest, places[2] - places[0]);
            }
            // The stairs of the DS are up to one texel high.
            CHECK(last - first < .35);
            CHECK(widest < (style == TextureStyle::Sharp ? .5 : 1.25));
        }
    }
}

/// A flat surface on the screen, made of polygons that show parts of a texture.
struct Surface
{
    struct Corner { int X, Y, U, V; };

    /// Texture coordinates in sixteenths of a texel, places in pixels, moved right and down by sixteenths of a pixel.
    void add(const std::vector<Corner>& corners, u32 param = 0, int moved = 0, int down = 0)
    {
        auto& part = Parts.emplace_back(std::make_unique<Part>());
        for (size_t i = 0; i < corners.size(); i++)
        {
            melonDS::Vertex& vertex = part->Corners[i];
            vertex.HiresPosition[0] = corners[i].X * 16 + moved;
            vertex.HiresPosition[1] = corners[i].Y * 16 + down;
            vertex.TexCoords[0] = s16(corners[i].U);
            vertex.TexCoords[1] = s16(corners[i].V);
            part->Polygon.Vertices[i] = &vertex;
        }
        part->Polygon.NumVertices = u32(corners.size());
        part->Polygon.TexParam = param ? param : register_(Repeat, Repeat);
    }

    /// The same as two triangles, as most games draw it.
    void halves(int x, int y, int w, int h, int u, int v, int uw, int vh)
    {
        const Corner a {x, y, u * 16, v * 16}, b {x + w, y, (u + uw) * 16, v * 16}, c {x + w, y + h, (u + uw) * 16, (v + vh) * 16}, d {x, y + h, u * 16, (v + vh) * 16};
        add({a, b, c});
        add({c, d, a});
    }

    /// The edge of the screen made these corners of the last polygon.
    void cut(std::initializer_list<int> corners)
    {
        for (const int corner : corners) Parts.back()->Corners[corner].Clipped = true;
    }

    /// The last polygon gets other colors.
    void recolor() { Parts.back()->Polygon.TexPalette = 16; }

    /// The DS draws the last polygon as a line.
    void line() { Parts.back()->Polygon.Type = 1; }

    /// An upright rectangle with an upright part of the texture. All numbers are texels and pixels.
    void quad(int x, int y, int w, int h, int u, int v, int uw, int vh, u32 param = 0)
    {
        add({{x, y, u * 16, v * 16}, {x + w, y, (u + uw) * 16, v * 16}, {x + w, y + h, (u + uw) * 16, (v + vh) * 16}, {x, y + h, u * 16, (v + vh) * 16}}, param);
    }

    /// A texture of 64x64 texels.
    static u32 register_(u8 across, u8 down)
    {
        return u32(across ? 1 : 0) << 16 | u32(down ? 1 : 0) << 17 | u32(across == Mirror) << 18 | u32(down == Mirror) << 19 | 3 << 20 | 3 << 23 | 4 << 26;
    }

    /// One frame.
    std::vector<TextureLimits> limits(SurfaceBorders& borders)
    {
        std::vector<TextureLimits> found;
        borders.Clear();
        for (size_t i = 0; i < Parts.size(); i++) borders.Add(int(i * 2 + 1), Parts[i]->Polygon);
        for (size_t i = 0; i < Parts.size(); i++) found.push_back(borders.Find(int(i * 2 + 1)));
        return found;
    }

    std::vector<TextureLimits> limits()
    {
        SurfaceBorders borders;
        return limits(borders);
    }

private:
    struct Part { melonDS::Vertex Corners[10] {}; melonDS::Polygon Polygon {}; };
    std::vector<std::unique_ptr<Part>> Parts;
};

/// Where a surface ends together with its picture, nothing of the next picture on the same texture may show.
void surfaces()
{
    const auto texels = [](double left, double top, double right, double bottom) {
        const auto number = [](double texel) { return s16(std::clamp(texel * 16, -32768., 32767.)); };
        return TextureLimits {number(left), number(top), number(right), number(bottom)};
    };
    constexpr double Far = 1e6;
    const TextureLimits all = SurfaceBorders::Everything;
    CHECK(all == texels(-Far, -Far, Far, Far));
    CHECK(SurfaceBorders().Find(0) == all);
    {
        Surface one;  // a picture of 16x16 texels in the middle of a sheet, upside down on the screen
        one.add({{0, 160, 256, 256}, {160, 160, 512, 256}, {160, 0, 512, 512}, {0, 0, 256, 512}});
        CHECK(one.limits()[0] == texels(16.5, 16.5, 31.5, 31.5));
    }
    {
        Surface wall;  // four parts of one picture, and a copy of the first one on top of it
        wall.quad(0, 0, 80, 80, 16, 16, 8, 8);
        wall.quad(80, 0, 80, 80, 24, 16, 8, 8);
        wall.quad(0, 80, 80, 80, 16, 24, 8, 8);
        wall.quad(80, 80, 80, 80, 24, 24, 8, 8);
        wall.quad(0, 0, 80, 80, 16, 16, 8, 8);
        const auto found = wall.limits();
        CHECK(found[0] == texels(16.5, 16.5, Far, Far) && found[4] == found[0]);
        CHECK(found[1] == texels(-Far, 16.5, 31.5, Far));
        CHECK(found[2] == texels(16.5, -Far, Far, 31.5));
        CHECK(found[3] == texels(-Far, -Far, 31.5, 31.5));
    }
    {
        Surface face;  // both halves show the same half of a face
        face.quad(0, 0, 80, 80, 16, 16, 8, 16);
        face.add({{160, 0, 256, 256}, {80, 0, 384, 256}, {80, 80, 384, 512}, {160, 80, 256, 512}});
        for (const TextureLimits& half : face.limits()) CHECK(half == texels(16.5, 16.5, 23.5, 31.5));
    }
    {
        // A frame knows nothing of the one before it.
        Surface both, half;
        both.quad(0, 0, 80, 80, 16, 16, 8, 16);
        both.quad(80, 0, 80, 80, 24, 16, 8, 16);
        half.quad(0, 0, 80, 80, 16, 16, 8, 16);
        SurfaceBorders borders;
        for (int frame = 0; frame < 3; frame++)
        {
            CHECK(half.limits(borders)[0] == texels(16.5, 16.5, 23.5, 31.5));
            CHECK(both.limits(borders)[0] == texels(16.5, 16.5, Far, 31.5));
        }
    }
    {
        Surface ground;  // the texture ends at the joint, and goes on because it repeats
        ground.quad(0, 0, 80, 80, 0, 0, 64, 64);
        ground.quad(80, 0, 80, 80, 0, 0, 64, 64);
        ground.quad(160, 0, 80, 80, -128, 64, 64, 64);
        const auto found = ground.limits();
        CHECK(found[0][2] == all[2] && found[1][0] == all[0] && found[1][2] == all[2] && found[2][0] == all[0]);
        CHECK(found[0][0] == 8 && found[2][2] == -64 * 16 - 8);
    }
    for (const u8 wrap : {Clamp, Mirror})
    {
        Surface own;  // the border of the texture itself, with nothing else behind it
        own.quad(0, 0, 80, 80, 0, 0, 64, 64, Surface::register_(wrap, wrap));
        own.quad(100, 0, 80, 80, 0, 0, 32, 64, Surface::register_(wrap, wrap));
        const auto found = own.limits();
        CHECK(found[0] == all);
        CHECK(found[1] == texels(-Far, -Far, 31.5, Far));
    }
    {
        Surface other;  // two textures that only share their coordinates
        other.quad(0, 0, 80, 80, 0, 16, 16, 16);
        other.quad(80, 0, 80, 80, 16, 16, 16, 16, Surface::register_(Repeat, Repeat) | 64);
        const auto found = other.limits();
        CHECK(found[0] == texels(.5, 16.5, 15.5, 31.5) && found[1] == texels(16.5, 16.5, 31.5, 31.5));
        int wrong = 0;
        for (u32 texture = 1; texture <= 400; texture++)
        {
            Surface pair;
            pair.quad(0, 0, 80, 80, 0, 16, 16, 16, Surface::register_(Repeat, Repeat) | texture);
            pair.quad(80, 0, 80, 80, 16, 16, 16, 16, Surface::register_(Repeat, Repeat) | (texture + 500));
            wrong += pair.limits()[0][2] != 15 * 16 + 8;
        }
        CHECK(wrong == 0);
    }
    {
        Surface mirrored;  // 96 lies in the reversed copy of the texture, 160 again in one like the first
        mirrored.quad(0, 0, 80, 80, 16, 16, 16, 16, Surface::register_(Mirror, Mirror));
        mirrored.quad(80, 0, 80, 80, 96, 16, 16, 16, Surface::register_(Mirror, Mirror));
        CHECK(mirrored.limits()[0] == texels(16.5, 16.5, 31.5, 31.5));
        mirrored.quad(80, 0, 80, 80, 160, 16, 16, 16, Surface::register_(Mirror, Mirror));
        CHECK(mirrored.limits()[0] == texels(16.5, 16.5, Far, 31.5));
    }
    {
        Surface lines;  // what the DS draws as a line neither ends nor goes on
        lines.quad(0, 0, 80, 80, 0, 16, 16, 16);
        lines.quad(80, 0, 80, 80, 16, 16, 16, 16);
        lines.line();
        const auto found = lines.limits();
        CHECK(found[0] == texels(.5, 16.5, 15.5, 31.5) && found[1] == all);
    }
    {
        // Some games end a texture a bit before its border, and more so the more often it repeats.
        for (const auto& [end, next] : {std::pair {383, 384}, {382, 384}, {384, 380}, {379, 384 + 1024}, {382, 386}, {390, 390}, {376, 392}})
        {
            Surface careful;
            careful.add({{0, 0, 256, 256}, {80, 0, end, 256}, {80, 80, end, 510}, {0, 80, 256, 510}});
            careful.add({{80, 0, next, 256}, {160, 0, next + 126, 256}, {160, 80, next + 126, 510}, {80, 80, next, 510}}, 0, next & 2 ? 3 : -3);
            const auto found = careful.limits();
            CHECK(found[0][0] == 264 && found[0][2] == all[2] && found[1][0] == all[0]);
            CHECK(found[0][1] == 264 && found[0][3] == 504 && found[1][3] == 504);

            Surface below;  // the same from top to bottom
            below.add({{0, 0, 256, 256}, {80, 0, 510, 256}, {80, 80, 510, end}, {0, 80, 256, end}});
            below.add({{0, 80, 256, next}, {80, 80, 510, next}, {80, 160, 510, next + 126}, {0, 160, 256, next + 126}}, 0, 0, next & 2 ? 3 : -3);
            const auto rows = below.limits();
            CHECK(rows[0][1] == 264 && rows[0][3] == all[3] && rows[1][1] == all[1]);
        }
        Surface apart;  // another part of the texture, another place, and the same half once more
        apart.add({{0, 0, 256, 256}, {80, 0, 382, 256}, {80, 80, 382, 510}, {0, 80, 256, 510}});
        apart.add({{80, 0, 402, 256}, {160, 0, 510, 256}, {160, 80, 510, 510}, {80, 80, 402, 510}});
        apart.add({{80, 0, 384, 256}, {160, 0, 510, 256}, {160, 80, 510, 510}, {80, 80, 384, 510}}, 0, 9);
        apart.add({{80, 0, 384, 0}, {160, 0, 510, 0}, {160, 80, 510, 254}, {80, 80, 384, 254}});
        apart.add({{80, 0, 382, 256}, {160, 0, 256, 256}, {160, 80, 256, 510}, {80, 80, 382, 510}});
        const auto found = apart.limits();
        CHECK(found[0] == texels(16.5, 16.5, 23.5, 31.5) && found[4] == found[0]);
        CHECK(found[1][0] == 408 && found[2][0] == 392 && found[3][0] == 392);
    }
    {
        // How far inside the last texel an edge lies.
        for (int inside = -3; inside <= 12; inside++)
        {
            Surface cut;
            cut.add({{0, 0, 256 + inside, 256 + inside}, {80, 0, 512 - inside, 256 + inside}, {80, 80, 512 - inside, 512 - inside}, {0, 80, 256 + inside, 512 - inside}});
            CHECK(cut.limits()[0] == (inside >= -1 && inside < 8 ? texels(16.5, 16.5, 31.5, 31.5) : all));
        }
        Surface thin;  // not even one texel: only around a border, inside of one, and exactly one
        for (const auto& [from, to] : {std::pair {255, 257}, {256, 257}, {258, 263}, {256, 272}})
        {
            thin.add({{0, 0, from, 256}, {80, 0, to, 256}, {80, 80, to, 512}, {0, 80, from, 512}});
        }
        const auto found = thin.limits();
        CHECK(found[0] == texels(-Far, 16.5, Far, 31.5) && found[1] == found[0]);
        CHECK(found[2] == texels(16.5, 16.5, Far, 31.5));
        CHECK(found[3] == texels(16.5, 16.5, 16.5, 31.5));
        Surface far;  // the highest coordinates of all
        far.add({{0, 0, 32000, -32768}, {80, 0, 32767, -32768}, {80, 80, 32767, -32000}, {0, 80, 32000, -32000}});
        CHECK(far.limits()[0] == (TextureLimits {32008, -32760, 32760, -32008}));
    }
    {
        // Many models take their colors from single texels, mostly from the border between two of them.
        for (const auto& [at, texel] : {std::pair {256, 16}, {255, 15}, {264, 16}, {271, 16}, {0, 0}, {-1, -1}, {-16, -1}, {32767, 2047}, {-32768, -2048}})
        {
            Surface plain;
            plain.add({{0, 0, at, 256}, {80, 0, at, 384}, {80, 80, at, 300}});  // one column
            plain.add({{80, 0, 384, at}, {160, 0, 256, at}, {80, 80, 300, at}});  // one row
            plain.add({{0, 80, at, at}, {80, 80, at, at}, {80, 160, at, at}, {0, 160, at, at}});  // one color
            plain.quad(80, 80, 80, 80, 8, 8, 16, 16);  // it goes on beyond them
            const s16 middle = s16(texel * 16 + 8);
            const auto found = plain.limits();
            CHECK(found[0] == (TextureLimits {middle, 264, middle, 376}));
            CHECK(found[1] == (TextureLimits {264, middle, 376, middle}));
            CHECK(found[2] == (TextureLimits {middle, middle, middle, middle}));
        }
    }
    {
        Surface colors;  // the same picture in other colors is another one
        colors.quad(0, 0, 80, 80, 16, 16, 8, 8);
        colors.quad(80, 0, 80, 80, 24, 16, 8, 8);
        CHECK(colors.limits()[0] == texels(16.5, 16.5, Far, 23.5));
        colors.recolor();
        CHECK(colors.limits()[0] == texels(16.5, 16.5, 23.5, 23.5));
    }
    {
        // A roof seen from above: two sides that go on around the ridge, although both lie below it on the screen.
        Surface roof;
        roof.quad(0, 0, 80, 80, 16, 16, 8, 8);
        roof.add({{0, 0, 256, 256}, {80, 0, 384, 256}, {80, 40, 384, 128}, {0, 40, 256, 128}});
        const auto found = roof.limits();
        CHECK(found[0] == texels(16.5, -Far, 23.5, 23.5) && found[1] == texels(16.5, 8.5, 23.5, Far));
    }
    {
        Surface door;  // each half has only two of the four edges, and touches the others with a corner
        door.halves(0, 0, 80, 160, 16, 16, 8, 16);
        for (const TextureLimits& half : door.limits()) CHECK(half == texels(16.5, 16.5, 23.5, 31.5));

        Surface ground;  // four by four pieces of one picture
        for (int i = 0; i < 16; i++) ground.halves(i % 4 * 40, i / 4 * 40, 40, 40, 16 + i % 4 * 4, 16 + i / 4 * 4, 4, 4);
        const auto found = ground.limits();
        int wrong = 0;
        for (int i = 0; i < 32; i++)
        {
            const int x = i / 2 % 4, y = i / 8;
            wrong += found[i] != texels(x ? -Far : 16.5, y ? -Far : 16.5, x < 3 ? Far : 31.5, y < 3 ? Far : 31.5);
        }
        CHECK(wrong == 0);

        Surface chess;  // two pieces that only meet at a corner
        chess.quad(0, 0, 80, 80, 16, 16, 8, 8);
        chess.quad(80, 80, 80, 80, 24, 24, 8, 8);
        const auto pieces = chess.limits();
        CHECK(pieces[0] == texels(16.5, 16.5, 23.5, 23.5) && pieces[1] == texels(24.5, 24.5, 31.5, 31.5));
    }
    {
        // Nobody sees how a surface goes on outside of the screen, which has 256x192 pixels.
        Surface screen;
        screen.quad(100, 100, 156, 92, 16, 16, 8, 8);
        screen.cut({1, 2, 3});
        screen.quad(0, 0, 100, 100, 16, 16, 8, 8, Surface::register_(Repeat, Repeat) | 64);
        screen.cut({0, 1, 3});
        screen.quad(0, 100, 256, 92, 16, 16, 8, 8, Surface::register_(Repeat, Repeat) | 128);  // the upper edge goes from side to side
        screen.cut({0, 1, 2, 3});
        screen.quad(0, 0, 256, 192, 16, 16, 8, 8, Surface::register_(Repeat, Repeat) | 192);  // just as large as the screen
        screen.add({{100, 100, 384, 256}, {50, 192, 256, 510}, {150, 192, 380, 500}}, Surface::register_(Repeat, Repeat) | 256);
        screen.cut({1, 2});
        const auto found = screen.limits();
        CHECK(found[0] == texels(16.5, 16.5, Far, Far));
        CHECK(found[1] == texels(-Far, -Far, 23.5, 23.5));
        CHECK(found[2] == texels(-Far, 16.5, Far, Far));
        CHECK(found[3] == texels(16.5, 16.5, 23.5, 23.5));
        CHECK(found[4] == texels(-Far, 16.5, 23.5, Far));
    }
    {
        Surface heap;  // the most polygons of a frame, all in one place, must not take forever
        for (int i = 0; i < 2048; i++) heap.quad(0, 0, 80, 80, 16, 16, 8, 8);
        CHECK(heap.limits().size() == 2048);
        Surface few;
        for (int i = 0; i < 16; i++) few.quad(0, 0, 80, 80, 16, 16, 8, 8);
        for (const TextureLimits& each : few.limits()) CHECK(each == texels(16.5, 16.5, 23.5, 23.5));
    }
    {
        Surface rest;
        rest.add({{0, 0, 256, 256}, {80, 0, 512, 300}, {80, 80, 500, 512}, {0, 80, 260, 512 - 40}});  // askew
        rest.quad(100, 0, 80, 80, 16, 16, 0, 16);                                                      // one line of texels
        rest.add({{200, 0, 264, 264}, {280, 0, 504, 264}, {280, 80, 504, 504}, {200, 80, 264, 504}});  // half a texel away
        rest.add({{300, 0, 256, 256}, {380, 0, 512, 256}, {300, 80, 256, 512}});                       // a triangle
        const auto found = rest.limits();
        CHECK(found[0] == texels(16.5, 16.5, 31.5, 31.5));
        CHECK(found[1] == texels(16.5, 16.5, 16.5, 31.5));
        CHECK(found[2] == all);
        CHECK(found[3] == found[0]);
    }
    {
        Surface many;  // more edges than a frame of the DS can have
        for (int i = 0; i < 3000; i++) many.quad(i % 50 * 8, i / 50 * 8, 8, 8, i % 50, i / 50, 1, 1);
        const auto found = many.limits();
        int wrong = 0;
        for (int i = 0; i < 3000; i++)
        {
            const int x = i % 50, y = i / 50;
            wrong += found[i] != texels(x ? -Far : .5, y ? -Far : .5, x < 49 ? Far : 49.5, y < 59 ? Far : 59.5);
        }
        CHECK(wrong == 0);
    }
}

/// The threads give back what was asked for, forget what is not needed any more, and end at once.
void threads()
{
    const auto wait = [](TextureFilter& filter, size_t count, const std::function<void(int, const LargeTexture&)>& found) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (count && std::chrono::steady_clock::now() < end)
        {
            if (const auto result = filter.Take()) found(result->first, result->second), count--;
            else std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return count == 0;
    };
    TextureFilter filter;
    std::vector<PlainTexture> textures;
    for (int i = 0; i < 24; i++) textures.push_back(i % 3 ? shapes(8 << i % 4, 32) : ground(16 << i % 2));
    for (int i = 0; i < 24; i++) filter.Request(i, PlainTexture(textures[i]), Styles[i % 2]);
    std::set<int> numbers;
    int same = 0;
    CHECK(wait(filter, 24, [&](int number, const LargeTexture& large) {
        numbers.insert(number);
        same += compare(enlarge(textures[number], Styles[number % 2]), [&](int x, int y) { return pixel(large, x, y); }).Largest == 0;
    }));
    CHECK(numbers.size() == 24 && same == 24);

    // More than the threads keep in memory at once, and nobody takes it for a while. Nothing gets lost.
    const PlainTexture plain = paint(128, 128, [](int, int) { return White; });
    for (int i = 0; i < 60; i++) filter.Request(i, PlainTexture(plain), TextureStyle::Smooth);
    std::this_thread::sleep_for(std::chrono::milliseconds(700));
    numbers.clear();
    CHECK(wait(filter, 60, [&](int number, const LargeTexture& large) { if (large.Image.Valid()) numbers.insert(number); }));
    CHECK(numbers.size() == 60);

    for (int round = 0; round < 20; round++)
    {
        for (int i = 0; i < 8; i++) filter.Request(i, PlainTexture(textures[i]), TextureStyle::Sharp);
        std::this_thread::sleep_for(std::chrono::milliseconds(round % 4));
        filter.Forget();
        filter.Request(100 + round, PlainTexture(textures[0]), TextureStyle::Sharp);
        int number = -1;
        CHECK(wait(filter, 1, [&](int found, const LargeTexture&) { number = found; }) && number == 100 + round);
        CHECK(!filter.Take());
    }

    // The end of a game does not wait for a large texture.
    const PlainTexture big = noise(512, 512);
    auto start = std::chrono::steady_clock::now();
    const LargeTexture whole = enlarge(big, TextureStyle::Sharp);
    const auto normal = std::chrono::steady_clock::now() - start;
    CHECK(whole.Image.Valid());
    for (const int part : {8, 3, 2})
    {
        auto busy = std::make_unique<TextureFilter>();
        for (int i = 0; i < 20; i++) busy->Request(i, PlainTexture(big), TextureStyle::Sharp);
        std::this_thread::sleep_for(normal / part);
        start = std::chrono::steady_clock::now();
        busy.reset();
        CHECK(std::chrono::steady_clock::now() - start < normal / 4);
    }
}

/// A texture out of memory, as the list keeps it, with a number in place of its hashes.
SeenTextures::Texture cut(u32 param, u32 palette, const std::vector<u8>& texels, const std::vector<u8>& colors, u64 number)
{
    constexpr int Bits[] = {0, 8, 2, 4, 8, 2, 8, 16};
    const u32 format = param >> 26 & 7, address = (param & 0xFFFF) << 3;
    const u32 size = ((64u << (param >> 20 & 7)) << (param >> 23 & 7)) * Bits[format] / 8;
    SeenTextures::Texture result;
    result.Content = {{ShapeAttributes(param), number}, format == 7 ? 0 : number};
    result.Wrap = param & 0xF0000;
    result.Data.assign(texels.begin() + address, texels.begin() + address + size);
    if (format == 5)
    {
        const auto blocks = texels.begin() + 0x20000 + ((address & 0x1FFFF) >> 1) + (address >= 0x40000 ? 0x10000 : 0);
        result.Data.insert(result.Data.end(), blocks, blocks + size / 2);
    }
    const u32 base = palette << (format == 2 ? 3 : 4), entries = format == 5 ? 32770 : format == 7 ? 0 : 256;
    for (u32 entry = 0; entry < entries; entry++)
    {
        u16 color;
        memcpy(&color, &colors[(base + entry * 2) & 0x1FFFF], 2);
        result.Colors.emplace_back(entry, color & 0x7FFF);
    }
    return result;
}

SeenTextures::Texture small(u64 number) { return cut(3 << 26, 0, std::vector<u8>(0x80000), std::vector<u8>(0x20000), number); }

/// The list of everything that a game has shown.
void list()
{
    std::vector<u8> texels(0x80000), colors(0x20000);
    for (u8& value : texels) value = random(256);
    for (u8& value : colors) value = random(256);
    for (u32 format = 1; format < 8; format++)
        for (u32 size = 0; size < 64; size++)
        {
            // The largest one of 16 bits per texel fills everything.
            if ((size & 7) + (size >> 3) > (format == 7 ? 12 : 11)) continue;
            const bool whole = (size & 7) + (size >> 3) > (format == 5 ? 10 : 8);
            const u32 address = whole ? 0 : random(0x1000) | (random(2) ? 0x8000 : 0), wrap = random(16);
            const u32 param = address | wrap << 16 | size << 20 | format << 26 | random(2) << 29, palette = random(0x400);
            const auto texture = cut(param, palette, texels, colors, 1);
            const PlainTexture kept = SeenTextures::Decode(texture);
            const PlainTexture real = DecodeTexture(param, palette, texels.data(), colors.data());
            CHECK(kept.Width == real.Width && kept.Height == real.Height && !memcmp(kept.Wrap, real.Wrap, sizeof(real.Wrap)));
            CHECK(kept.Texels == real.Texels);

            TextureShape shape;
            TexturePack::Colors rule;
            u64 hash = 0;
            CHECK(ParseTextureName(SeenTextures::Name(texture), shape, rule, hash));
            CHECK(shape == texture.Content.Shape && hash == texture.Content.Colors);
            CHECK(rule == (format == 7 ? TexturePack::Colors::None : TexturePack::Colors::Exact));
        }

    SeenTextures seen(4, 1 << 20);
    using Numbers = std::vector<int>;
    CHECK(seen.Order().Numbers.empty() && !seen.Order().Full && !seen.Get(0) && !seen.Get(-1));
    const int a = seen.Add(small(1)), b = seen.Add(small(2)), c = seen.Add(small(3));
    CHECK(a >= 0 && b > a && c > b);
    CHECK(seen.Find(small(2).Content, 0) == b && seen.Find(small(9).Content, 0) == -1);
    CHECK(seen.Add(small(2)) == b && seen.Order().Numbers.size() == 3);
    CHECK(seen.Order().OnScreen == 0);
    seen.Show({b});
    CHECK((seen.Order().Numbers == Numbers {b, a, c}) && seen.Order().OnScreen == 1);
    // The other screen of the DS has its turn. Both are there now, in the order of the list.
    seen.Show({a});
    CHECK((seen.Order().Numbers == Numbers {a, b, c}) && seen.Order().OnScreen == 2);
    seen.Show({c});
    CHECK((seen.Order().Numbers == Numbers {a, c, b}) && seen.Order().OnScreen == 2);
    seen.Show({});
    seen.Show({});
    CHECK((seen.Order().Numbers == Numbers {c, a, b}) && seen.Order().OnScreen == 0);
    // The game repeats it in one place and mirrors it in another one.
    seen.Find(small(1).Content, 1 << 16);
    seen.Find(small(1).Content, 1 << 17);
    CHECK(seen.Get(a)->Wrap == 3 << 16 && seen.Get(b)->Wrap == 0);

    const int d = seen.Add(small(4));
    CHECK(d > c && !seen.Order().Full);
    CHECK(seen.Add(small(5)) == -1 && seen.Order().Full && seen.Order().Numbers.size() == 4);
    CHECK(seen.Add(small(4)) == d || seen.Find(small(4).Content, 0) == d);
    const u32 game = seen.Game();
    seen.Clear();
    CHECK(seen.Game() != game && seen.Order().Numbers.empty() && !seen.Order().Full && !seen.Get(a) && !seen.Get(d));
    seen.Show({a, d});
    const int e = seen.Add(small(1));
    CHECK(e > d && seen.Get(e) && seen.Order().OnScreen == 0);
    // Memory runs out before the number of textures does.
    SeenTextures narrow(100, 5000);
    int fit = 0;
    while (fit < 100 && narrow.Add(small(fit)) >= 0) fit++;
    CHECK(fit == int(5000 / (32 + 256 * 4)) && narrow.Order().Full);
    narrow.Clear();
    CHECK(narrow.Add(small(1)) >= 0 && !narrow.Order().Full);

    // A film gets a new picture in every look, an eye blinks a few times a second, and a sign changes now and then.
    for (const auto& [every, wild] : {std::pair {3, true}, {12, true}, {45, false}, {60, false}})
    {
        Unrest place;
        bool ever = false;
        for (int frame = 600; frame < 3000; frame += every)
        {
            place.Rise(frame);
            ever |= place.TooMuch();
        }
        CHECK(ever == wild && place.TooMuch() == wild);
        place.Rise(3300);
        CHECK(!place.TooMuch());
    }

    // The emulator adds textures while the app reads them, and another game starts now and then.
    SeenTextures busy(500, 1 << 22);
    std::atomic<bool> stop = false;
    std::atomic<int> wrong = 0, reads = 0;
    std::thread game1([&] {
        for (u64 number = 1; !stop; number++)
        {
            auto texture = small(number % 700);
            texture.Data[0] = u8(number % 700);
            const int place = busy.Add(std::move(texture));
            busy.Show({place, place - 1});
        }
    });
    std::vector<std::thread> readers;
    for (int i = 0; i < 2; i++) readers.emplace_back([&] {
        while (!stop)
        {
            const auto order = busy.Order();
            wrong += order.OnScreen > order.Numbers.size() || order.OnScreen > 4;
            for (const int number : order.Numbers)
                if (const auto texture = busy.Get(number))
                {
                    reads++;
                    wrong += texture->Data.size() != 32 || texture->Data[0] != u8(texture->Content.Colors);
                }
        }
    });
    for (int i = 0; i < 20; i++)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        busy.Clear();
    }
    stop = true;
    game1.join();
    for (std::thread& reader : readers) reader.join();
    CHECK(wrong == 0);
    CHECK(reads > 1000);
}

/// An HD pack starts with images of four times the size, whatever the game itself would get.
void fourTimes()
{
    for (const TextureStyle style : Styles)
    {
        const PlainTexture plain = shapes(256, 64);
        const LargeTexture two = enlarge(plain, style), four = Enlarge(plain, style, Go, 4);
        CHECK(two.Image.Width == 512 && four.Image.Width == 1024 && four.Image.Height == 256);
        // Both show the same picture.
        double error = 0;
        for (int y = 0; y < 128; y++)
            for (int x = 0; x < 512; x++)
            {
                int sum = 0;
                for (int i = 0; i < 4; i++) sum += pixel(four, x * 2 + i % 2, y * 2 + i / 2)[1];
                error += abs(sum / 4. - pixel(two, x, y)[1]);
            }
        CHECK(error / (128 * 512) < 3);
        const LargeTexture wide = Enlarge(noise(1024, 8), style, Go, 4);
        CHECK(wide.Image.Valid() && wide.Image.Width == 4096 && wide.Image.Height == 32);
    }
    const PlainTexture largest = shapes(1024, 512);
    const auto start = std::chrono::steady_clock::now();
    CHECK(Enlarge(largest, TextureStyle::Sharp, Go, 4).Image.Valid());
    printf("1024x512 takes %.0f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
}
}

int main()
{
    list();
    fourTimes();
    formats();
    sizes();
    plainAreas();
    noRims();
    seams();
    edges();
    directions();
    hiddenColors();
    smallThings();
    patterns();
    gradients();
    borders();
    surfaces();
    threads();
    printf("%d of %d checks passed\n", checks - failures, checks);
    return failures != 0;
}

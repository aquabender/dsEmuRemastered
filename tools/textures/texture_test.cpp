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
            const LargeTexture large = enlarge(paint(32, 32, [&](int x, int y) { return (x - 15.5) * nx + (y - 15.5) * ny > 0 ? White : Black; }), style);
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
}

int main()
{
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
    threads();
    printf("%d of %d checks passed\n", checks - failures, checks);
    return failures != 0;
}

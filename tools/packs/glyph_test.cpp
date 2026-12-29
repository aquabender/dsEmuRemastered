// Checks GlyphFinder against text drawn the way DS games draw it. Run it with test_glyphs.py.
#include <chrono>
#include <fstream>
#include <map>
#include <random>
#include <stdio.h>

#include "GlyphFinder.h"
#include "TexturePack.h"

using namespace Twinleaf;
using Letter = GlyphFinder::Letter;

namespace
{
constexpr int W = GlyphFinder::Width, H = GlyphFinder::Height, S = GlyphFinder::Stride;
constexpr u32 Flat = 0x07000000;
int failures = 0;

#define CHECK(condition, ...) \
    do { if (!(condition)) { failures++; printf("FAILED line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

struct Screen
{
    std::vector<u32> Planes = std::vector<u32>(S * H);

    Screen()
    {
        // A vertical gradient, dithered like the gallery's lower screen.
        for (int y = 0; y < H; y++)
        {
            for (int x = 0; x < W; x++)
            {
                const u32 blue = 20 + y / 8 + (((x ^ y) & 1) && y % 8 > 3);
                Set(x, y, 0x20000000 | blue << 16 | 12 << 8 | 6, 0, Flat);
            }
            Planes[y * S + W * 3] = 1 << 16;
        }
    }

    void Set(int x, int y, u32 a, u32 b, u32 c)
    {
        if (x < 0 || y < 0 || x >= W || y >= H) return;
        u32* at = &Planes[y * S + x];
        at[0] = a, at[W] = b, at[W * 2] = c;
    }
    void Dot(int x, int y, u32 color) { Set(x, y, 0x01000000 | color, 0, Flat); }
};

struct Font
{
    PackFont Pack;
    std::string Characters;
    std::map<char, int> Cells;

    bool Ink(int cell, int x, int y) const
    {
        const auto& c = Pack.Cells[cell];
        return x >= 0 && y >= 0 && x < c.Width && y < c.Height
            && Pack.Source.Pixels[((c.Y + y) * Pack.Source.Width + c.X + x) * 4 + 3] >= 128;
    }

    /// Draws text and returns where its cells went.
    std::vector<Letter> Draw(Screen& screen, const std::string& text, int x, int y, u32 color) const
    {
        std::vector<Letter> placed;
        for (const char c : text)
        {
            const auto found = Cells.find(c);
            if (found == Cells.end()) { x += 4; continue; }
            const auto& cell = Pack.Cells[found->second];
            for (int dy = 0; dy < cell.Height; dy++)
                for (int dx = 0; dx < cell.Width; dx++)
                    if (Ink(found->second, dx, dy)) screen.Dot(x + dx, y + dy, color);
            placed.push_back({0, found->second, x, y, 0, 0});
            x += cell.Width;
        }
        return placed;
    }

    /// O and 0 may share their pixels, and then either name is right.
    bool Same(int a, int b) const
    {
        const auto &p = Pack.Cells[a], &q = Pack.Cells[b];
        for (int y = 0; y < std::max(p.Height, q.Height); y++)
            for (int x = 0; x < std::max(p.Width, q.Width); x++)
                if (Ink(a, x, y) != Ink(b, x, y)) return false;
        return true;
    }
};

Font Load(const char* path)
{
    // Width, height, glyph count, then char x y w h per glyph, then RGBA.
    std::ifstream file(path, std::ios::binary);
    Font font;
    int header[3];
    file.read(reinterpret_cast<char*>(header), sizeof(header));
    for (int i = 0; i < header[2]; i++)
    {
        int glyph[5];
        file.read(reinterpret_cast<char*>(glyph), sizeof(glyph));
        font.Cells[char(glyph[0])] = i;
        font.Characters += char(glyph[0]);
        font.Pack.Cells.push_back({glyph[1], glyph[2], glyph[3], glyph[4]});
    }
    font.Pack.Source.Width = header[0];
    font.Pack.Source.Height = header[1];
    font.Pack.Source.Pixels.resize(size_t(header[0]) * header[1] * 4);
    file.read(reinterpret_cast<char*>(font.Pack.Source.Pixels.data()), font.Pack.Source.Pixels.size());
    CHECK(file.good(), "could not read the font");
    return font;
}

std::vector<Letter> Find(GlyphFinder& finder, Screen& screen)
{
    std::vector<Letter> letters;
    finder.Search(screen.Planes.data(), letters);
    for (size_t i = 0; i < letters.size(); i++) finder.Erase(screen.Planes.data(), i);
    return letters;
}

void Expect(const Font& font, const std::vector<Letter>& expected, const std::vector<Letter>& found, const char* name)
{
    for (const Letter& want : expected)
    {
        bool seen = false;
        for (const Letter& got : found) seen |= got.X == want.X && got.Y == want.Y && font.Same(got.Cell, want.Cell);
        CHECK(seen, "%s: missed '%c' at %d,%d", name, font.Characters[want.Cell], want.X, want.Y);
    }
    CHECK(found.size() == expected.size(), "%s: found %zu letters instead of %zu", name, found.size(), expected.size());
}

template<typename Run> double Time(int rounds, Run run)
{
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < rounds; i++) run();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / rounds;
}
}

int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    const Font font = Load(argv[1]);
    GlyphFinder finder({LetterFont::From(font.Pack)});
    const u32 white = 0x3F3F3F;

    {
        // Every glyph beside a letter, on a page with several lines. The background must come back.
        Screen page, blank;
        std::vector<Letter> expected;
        int y = 4;
        for (size_t i = 0; i < font.Characters.size(); i += 12, y += 14)
        {
            const auto line = font.Draw(page, "H" + font.Characters.substr(i, 12) + "H", 6, y, white - u32(i));
            expected.insert(expected.end(), line.begin(), line.end());
        }
        Expect(font, expected, Find(finder, page), "all glyphs");
        CHECK(page.Planes == blank.Planes, "the background did not come back");
    }
    {
        Screen page;
        const auto line = font.Draw(page, "don't stop, go - why? it's 10:45...", 3, 90, white);
        Expect(font, line, Find(finder, page), "punctuation");
    }
    {
        // An & is not in the pack. Its pixels stay and its neighbors are still replaced.
        Screen page;
        const auto line = font.Draw(page, "Salt pepper", 3, 90, white);
        for (int i = 0; i < 6; i++) page.Dot(100 + i, 92 + i, white), page.Dot(105 - i, 92 + i, white);
        const Screen before = page;
        Expect(font, line, Find(finder, page), "missing glyph");
        for (int i = 0; i < 6; i++) CHECK(page.Planes[(92 + i) * S + 100 + i] == before.Planes[(92 + i) * S + 100 + i], "changed an unknown glyph");
    }
    {
        // One wrong pixel, inside a letter or against it, and it is no longer that letter.
        int tried = 0;
        for (const char c : std::string("ABeghkmsz3"))
        {
            const int cell = font.Cells.at(c);
            for (int dy = -1; dy <= font.Pack.Cells[cell].Height; dy++)
                for (int dx = -1; dx <= font.Pack.Cells[cell].Width; dx++)
                {
                    bool near = false;
                    for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) near |= font.Ink(cell, dx + i, dy + j);
                    if (!near) continue;
                    Screen page;
                    font.Draw(page, std::string(1, c), 100, 100, white);
                    page.Dot(100 + dx, 100 + dy, font.Ink(cell, dx, dy) ? 0x101010 : white);
                    for (const Letter& got : Find(finder, page))
                        CHECK(!font.Same(got.Cell, cell) || got.X != 100 || got.Y != 100, "accepted a changed '%c' (%d,%d)", c, dx, dy);
                    tried++;
                }
        }
        printf("%d altered letters refused\n", tried);
    }
    {
        // Marks that are not beside letters: a dotted line, a frame, a lone dash.
        Screen page;
        for (int x = 10; x < 240; x += 4) page.Dot(x, 20, white);
        for (int x = 40; x < 120; x++) page.Dot(x, 50, white), page.Dot(x, 80, white);
        for (int y = 50; y <= 80; y++) page.Dot(40, y, white), page.Dot(119, y, white);
        for (int x = 60; x < 64; x++) page.Dot(x, 130, white);
        const Screen before = page;
        CHECK(Find(finder, page).empty(), "found letters among plain marks");
        CHECK(page.Planes == before.Planes, "changed a screen without letters");
    }
    {
        // Text above a 3D scene. The scene shows through where the letters were.
        Screen page;
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) page.Set(x, y, 0x40000000, 0x123456, 0x00000000);
        const auto line = font.Draw(page, "Prism Gallery", 8, 6, white);
        Expect(font, line, Find(finder, page), "over 3D");
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++)
            CHECK((page.Planes[y * S + W * 2 + x] >> 24 & 0xF) == 0, "ink left at %d,%d", x, y);
    }
    {
        // Colors: six bits become eight, blue and red trade places, master brightness applies.
        for (const u32 mode : {0u, 1u, 2u})
        {
            Screen page;
            for (int y = 0; y < H; y++) page.Planes[y * S + W * 3] |= mode << 14 | 8;
            font.Draw(page, "Test", 8, 6, 0x3F0020);
            const auto found = Find(finder, page);
            const u32 expected[] = {0x8200FF, 0xBE7DFF, 0x41007D};
            CHECK(found.size() == 4 && found[0].Ink == expected[mode], "mode %u: ink %06x", mode, found.empty() ? 0 : found[0].Ink);
        }
    }
    {
        // A shadowed font. The shadow belongs to the letter and goes with it.
        PackFont shadowed = font.Pack;
        auto& pixels = shadowed.Source.Pixels;
        const int width = shadowed.Source.Width;
        const auto original = pixels;
        for (const auto& cell : shadowed.Cells)
            for (int y = 1; y < cell.Height; y++)
                for (int x = 1; x < cell.Width; x++)
                {
                    const int at = ((cell.Y + y) * width + cell.X + x) * 4;
                    if (original[at + 3] < 128 && original[at - width * 4 - 4 + 3] >= 128)
                        pixels[at] = pixels[at + 1] = pixels[at + 2] = 0, pixels[at + 3] = 255;
                }
        GlyphFinder both({LetterFont::From(font.Pack), LetterFont::From(shadowed)});
        Screen page, blank;
        int x = 20, letters = 0;
        for (const char c : std::string("Shadow"))
        {
            const auto& cell = shadowed.Cells[font.Cells.at(c)];
            for (int dy = 0; dy < cell.Height; dy++) for (int dx = 0; dx < cell.Width; dx++)
            {
                const u8* p = &pixels[((cell.Y + dy) * width + cell.X + dx) * 4];
                if (p[3]) page.Dot(x + dx, 60 + dy, p[0] ? white : 0x080808);
            }
            x += cell.Width, letters++;
        }
        const auto found = Find(both, page);
        CHECK(int(found.size()) == letters, "shadowed: %zu of %d", found.size(), letters);
        for (const Letter& got : found) CHECK(got.Font == 1 && got.Shadow == 0x202020, "shadowed: font %d shadow %06x", got.Font, got.Shadow);
        CHECK(page.Planes == blank.Planes, "a shadow stayed behind");
    }
    {
        // Letters cut off by the edge are left alone, and nothing reads outside the screen.
        for (int y = -6; y < H; y += 5) for (int x : {-3, 0, 248, 252})
        {
            Screen page;
            font.Draw(page, "Mg", x, y, white);
            Find(finder, page);
        }
    }

    std::mt19937 random(7);
    Screen text, tiles, noise;
    for (int y = 2; y < 180; y += 12) font.Draw(text, "The quick brown fox jumps over the lazy dog", 4, y, white);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++)
    {
        tiles.Dot(x, y, 0x050505 * (random() % 2));
        noise.Dot(x, y, 0x030303 * (random() % 16));
    }
    std::vector<Letter> letters;
    const std::pair<const char*, const Screen*> screens[] = {{"page of text", &text}, {"two color noise", &tiles}, {"16 color noise", &noise}};
    for (const auto& entry : screens)
    {
        const char* name = entry.first;
        const Screen* screen = entry.second;
        Screen copy;
        const double copying = Time(200, [&] { copy.Planes = screen->Planes; });
        const double total = Time(200, [&] { copy.Planes = screen->Planes; letters = Find(finder, copy); });
        printf("%-16s %.3f ms, %zu letters\n", name, total - copying, letters.size());
    }

    printf(failures ? "%d checks failed\n" : "all checks passed\n", failures);
    return failures != 0;
}

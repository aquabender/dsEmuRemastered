#include "GameLetters.h"

#include <algorithm>
#include <string>
#include <sys/resource.h>
#include <unistd.h>
#include <unordered_map>

namespace Twinleaf
{

namespace
{
bool HasSoftEdge(const std::vector<u8>& cover)
{
    return std::any_of(cover.begin(), cover.end(), [](u8 shade) { return shade != 0 && shade != 255; });
}
}

GameLetters::GameLetters(const std::vector<GameFont>& fonts)
{
    // The cells of each font, by what they look like.
    std::vector<std::unordered_map<std::string, int>> known;
    for (const GameFont& font : fonts)
    {
        Meaning meaning;
        if (!Understand(font, meaning)) continue;

        std::vector<std::string> cells;
        for (int index = 0; index < font.Count; index++)
        {
            const u8* cell = font.Cell(index);
            int left = font.Width, right = -1;
            for (int i = 0; i < font.Width * font.Height; i++)
                if (cell[i]) left = std::min(left, i % font.Width), right = std::max(right, i % font.Width);
            if (right < 0) continue;
            // The width in front keeps cells apart that only have the same bytes.
            std::string look(1, char(right - left + 1));
            for (int y = 0; y < font.Height; y++)
                for (int x = left; x <= right; x++) look += char(meaning.Numbers[cell[y * font.Width + x]]);
            cells.push_back(std::move(look));
        }

        // Many games have a font twice, with a few other signs. Together they are one, so that their letters are neighbors.
        int target = -1;
        for (int i = 0; i < int(Fonts.size()) && target < 0; i++)
        {
            if (Fonts[i].Cover != meaning.Cover || Shadows[i].size() != meaning.Shadow.size() || Fonts[i].Cells[0].Height != font.Height) continue;
            const auto same = std::count_if(cells.begin(), cells.end(), [&](const std::string& look) { return known[i].count(look) > 0; });
            if (size_t(same) * 2 >= std::min(cells.size(), known[i].size())) target = i;
        }
        if (target < 0)
        {
            if (cells.empty()) continue;
            target = int(Fonts.size());
            Fonts.emplace_back().Cover = meaning.Cover;
            Shadows.push_back(meaning.Shadow);
            Starts.emplace_back();
            known.emplace_back();
        }
        for (std::string& look : cells)
        {
            LetterFont& all = Fonts[target];
            if (!known[target].emplace(look, int(all.Cells.size())).second) continue;
            Starts[target].push_back(all.Pixels.size());
            all.Cells.push_back({look[0], font.Height});
            all.Pixels.insert(all.Pixels.end(), look.begin() + 1, look.end());
        }
    }

    // A few hundred letters are enough to know the pen.
    constexpr size_t Enough = 300;
    for (size_t font = 0; font < Fonts.size(); font++)
    {
        SoftPen pen;
        for (size_t cell = 0; cell < std::min(Fonts[font].Cells.size(), Enough) && IsSoft(font); cell++)
            pen.Learn(CoverOf(int(font), int(cell)).data(), Fonts[font].Cells[cell].Width, Fonts[font].Cells[cell].Height);
        Pens.push_back(pen.Usual());
        Forms.emplace_back(IsSoft(font) ? Fonts[font].Cells.size() : 0);
    }
}

GameLetters::~GameLetters()
{
    Stop = true;
    if (Ahead.joinable()) Ahead.join();
}

void GameLetters::Prepare()
{
    if (Ahead.joinable()) return;
    Ahead = std::thread([this] {
        setpriority(PRIO_PROCESS, gettid(), 5);
        SoftPen pen;
        for (int font = 0; font < int(Forms.size()); font++)
            for (int cell = 0; cell < int(Forms[font].size()); cell++)
            {
                if (Stop) return;
                if (const auto cover = CoverOf(font, cell); HasSoftEdge(cover)) StrokesOf(font, cell, cover, pen);
            }
    });
}

bool GameLetters::IsSoft(size_t font) const
{
    return !Fonts[font].Cover.empty() && Shadows[font].empty();
}

/// How much ink each pixel of a letter has, from 0 to 255.
std::vector<u8> GameLetters::CoverOf(int font, int cell) const
{
    const LetterFont& look = Fonts[font];
    const u8* pixels = &look.Pixels[Starts[font][cell]];
    std::vector<u8> cover(size_t(look.Cells[cell].Width) * look.Cells[cell].Height);
    for (size_t i = 0; i < cover.size(); i++)
        cover[i] = pixels[i] == 0 ? 0 : pixels[i] == 1 ? 255 : u8(look.Cover[pixels[i] - 2] * 255 + 0.5f);
    return cover;
}

int GameLetters::Count() const
{
    size_t count = 0;
    for (const LetterFont& font : Fonts) count += font.Cells.size();
    return int(count);
}

bool GameLetters::Understand(const GameFont& font, Meaning& meaning)
{
    size_t counts[256] = {};
    for (const u8 shade : font.Shades) counts[shade]++;
    std::vector<int> used;
    for (int shade = 1; shade < 256; shade++)
        if (counts[shade]) used.push_back(shade);
    if (used.empty()) return false;

    // The strokes have more pixels than their edges or the part of a shadow that they leave free.
    const int ink = *std::max_element(used.begin(), used.end(), [&](int a, int b) { return counts[a] < counts[b]; });
    meaning.Numbers[ink] = 1;
    if (used.size() == 1) return true;
    if (used.size() == 2)
    {
        const int other = used[0] == ink ? used[1] : used[0];
        meaning.Shadow = FindShadow(font, ink, other);
        if (!meaning.Shadow.empty())
        {
            meaning.Numbers[other] = 2;
            meaning.Cover = {0};
            return true;
        }
    }
    // The other kind has more ink with every shade. The strongest one is the ink.
    if (ink != used.back() || used.size() > 15 || !SoftEdges(font)) return false;
    for (size_t i = 0; i + 1 < used.size(); i++)
    {
        meaning.Numbers[used[i]] = u8(i + 2);
        meaning.Cover.push_back(float(used[i]) / float(ink));
    }
    return true;
}

/// A shadow always lies at the same place beside the ink. Returns the places, or nothing if it is no shadow.
std::vector<GameLetters::Offset> GameLetters::FindShadow(const GameFont& font, int ink, int other)
{
    static const std::vector<Offset> kinds[] = {
        // All around, then a wide shadow, then narrow ones.
        {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}},
        {{0, -1}, {-1, 0}, {1, 0}, {0, 1}},
        {{1, 0}, {0, 1}, {1, 1}},
        {{1, 0}, {0, 1}},
        {{1, 1}}, {{1, 0}}, {{0, 1}},
    };
    const auto at = [&](const u8* cell, int x, int y) { return x < 0 || y < 0 || x >= font.Width || y >= font.Height ? -1 : int(cell[y * font.Width + x]); };
    for (const auto& kind : kinds)
    {
        size_t expected = 0, there = 0, shadow = 0, explained = 0;
        for (int index = 0; index < font.Count; index++)
        {
            const u8* cell = font.Cell(index);
            for (int y = 0; y < font.Height; y++)
                for (int x = 0; x < font.Width; x++)
                {
                    const int shade = at(cell, x, y);
                    if (shade == ink)
                        for (const Offset offset : kind)
                        {
                            // The edge of the cell can cut it off.
                            const int found = at(cell, x + offset.X, y + offset.Y);
                            if (found >= 0 && found != ink) expected++, there += found == other;
                        }
                    else if (shade == other)
                    {
                        shadow++;
                        explained += std::any_of(kind.begin(), kind.end(), [&](Offset offset) { return at(cell, x - offset.X, y - offset.Y) == ink; });
                    }
                }
        }
        if (there * 100 >= expected * 95 && explained * 100 >= shadow * 95) return kind;
    }
    return {};
}

/// Whether the shades between clear and ink lie at the edges of the ink, which makes them the soft edges of a stroke.
bool GameLetters::SoftEdges(const GameFont& font)
{
    size_t shades = 0, beside = 0;
    const int ink = *std::max_element(font.Shades.begin(), font.Shades.end());
    for (int index = 0; index < font.Count; index++)
    {
        const u8* cell = font.Cell(index);
        for (int y = 0; y < font.Height; y++)
            for (int x = 0; x < font.Width; x++)
            {
                const int shade = cell[y * font.Width + x];
                if (!shade || shade == ink) continue;
                shades++;
                bool stronger = false;
                for (int dy = std::max(y - 1, 0); dy <= std::min(y + 1, font.Height - 1); dy++)
                    for (int dx = std::max(x - 1, 0); dx <= std::min(x + 1, font.Width - 1); dx++)
                        stronger |= cell[dy * font.Width + dx] > shade;
                beside += stronger;
            }
    }
    return beside * 100 >= shades * 90;
}

const std::vector<SoftPen::Part>* GameLetters::StrokesOf(int font, int cell, const std::vector<u8>& cover, SoftPen& pen)
{
    Form& form = Forms[font][cell];
    u8 state = Form::Unknown;
    if (form.State.compare_exchange_strong(state, Form::Busy))
    {
        const auto [width, height] = Fonts[font].Cells[cell];
        form.Strokes = pen.Fit(cover.data(), width, height, Pens[font], 1 / float(Fonts[font].Cover.size() + 1));
        form.State = state = Form::Known;
    }
    return state == Form::Known ? &form.Strokes : nullptr;
}

std::vector<u8> GameLetters::DrawInk(int font, int cell, int scale)
{
    const auto [width, height] = Fonts[font].Cells[cell];
    std::vector<u8> cover = CoverOf(font, cell);
    if (IsSoft(font) && HasSoftEdge(cover))
    {
        const auto* strokes = StrokesOf(font, cell, cover, Soft);
        if (!strokes) return {};
        if (!strokes->empty()) return SoftPen::Paint(*strokes, width, height, scale);
    }

    // Some fonts have pictures of the buttons, with the letter cut out. It is a letter too, so both are drawn, one on the other.
    int filled = 0;
    for (int y = 1; y + 1 < height; y++)
        for (int x = 1; x + 1 < width; x++)
        {
            bool all = true;
            for (int i = 0; i < 9 && all; i++) all = cover[(y - 1 + i / 3) * width + x - 1 + i % 3] != 0;
            filled += all;
        }
    std::vector<u8> cut(cover.size());
    if (filled >= 4)
    {
        // Everything without ink is cut out, except for what can be reached from the edge.
        std::vector<int> open;
        for (int i = 0; i < width * height; i++)
            if (cover[i] < 255)
            {
                cut[i] = 255 - cover[i];
                if (i % width == 0 || i % width == width - 1 || i < width || i >= width * (height - 1)) open.push_back(i), cut[i] = 0;
            }
        for (size_t i = 0; i < open.size(); i++)
            for (const auto [x, y] : {Offset{1, 0}, Offset{-1, 0}, Offset{0, 1}, Offset{0, -1}})
            {
                const int toX = open[i] % width + x, toY = open[i] / width + y;
                if (toX >= 0 && toY >= 0 && toX < width && toY < height && cut[toY * width + toX]) cut[toY * width + toX] = 0, open.push_back(toY * width + toX);
            }
        for (size_t i = 0; i < cover.size(); i++) cover[i] += cut[i];
    }
    std::vector<u8> ink = Pen.Draw(cover.data(), width, height, scale);
    if (std::all_of(cut.begin(), cut.end(), [](u8 shade) { return shade == 0; })) return ink;
    const std::vector<u8> holes = Pen.Draw(cut.data(), width, height, scale);
    for (size_t i = 0; i < ink.size(); i++) ink[i] = u8(ink[i] * (255 - holes[i]) / 255);
    return ink;
}

std::vector<u8> GameLetters::Draw(int font, int cell, int scale)
{
    const auto [width, height] = Fonts[font].Cells[cell];
    const std::vector<u8> ink = DrawInk(font, cell, scale);
    if (ink.empty()) return {};

    const int across = (width + LetterPen::Margin * 2) * scale, lines = (height + LetterPen::Margin * 2) * scale;
    std::vector<u8> picture(ink.size() * 2);
    for (int y = 0; y < lines; y++)
        for (int x = 0; x < across; x++)
        {
            const size_t i = size_t(y) * across + x;
            int shadow = 0;
            for (const Offset offset : Shadows[font])
            {
                const int fromX = x - offset.X * scale, fromY = y - offset.Y * scale;
                if (fromX >= 0 && fromY >= 0 && fromX < across && fromY < lines) shadow = std::max(shadow, int(ink[size_t(fromY) * across + fromX]));
            }
            picture[i * 2] = ink[i];
            // The ink lies on top.
            picture[i * 2 + 1] = u8(shadow * (255 - ink[i]) / 255);
        }
    return picture;
}

}

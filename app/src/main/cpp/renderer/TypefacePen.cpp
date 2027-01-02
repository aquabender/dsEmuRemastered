#include "TypefacePen.h"

#include <algorithm>
#include <cmath>
#include <numeric>

#include "LetterPen.h"

namespace Twinleaf
{

namespace
{
/// Where the sorted values have this part of their sum before them.
template <typename Values>
size_t Quantile(const Values& counts, double part)
{
    double left = std::accumulate(counts.begin(), counts.end(), 0.) * part;
    size_t at = 0;
    while (at + 1 < counts.size() && (left -= double(counts[at])) > 0) at++;
    return at;
}

/// The space between two strokes, in DS pixels. Large if in most lines of the letter no two strokes face each other.
float Space(const std::vector<u8>& ink, int lines, int length, int line, int step, int scale)
{
    std::vector<int> spaces;
    int used = 0, facing = 0;
    for (int i = 0; i < lines; i++)
    {
        const size_t before = spaces.size();
        int last = -1;
        for (int at = 0; at < length; at++)
        {
            if (ink[size_t(i) * line + size_t(at) * step] < 128) continue;
            if (last >= 0 && at - last > 1) spaces.push_back(at - last);
            last = at;
        }
        used += last >= 0, facing += spaces.size() > before;
    }
    if (facing * 5 < used * 2 || spaces.empty()) return 1e9f;
    // Where strokes meet at a point, the space between them goes down to nothing. The larger values count.
    const auto most = spaces.begin() + std::ptrdiff_t(spaces.size() * 4 / 5);
    std::nth_element(spaces.begin(), most, spaces.end());
    return float(*most) / float(scale);
}
}

void TypefacePen::Learn(const u8* cover, int width, int height)
{
    // Through every pixel of a stroke, the way across it is the shorter one.
    std::vector<float> across(size_t(width) * height), down(across.size());
    const auto measure = [&](std::vector<float>& runs, int lines, int length, int line, int step) {
        for (int i = 0; i < lines; i++)
            for (int from = 0, to = 0; from < length; from = ++to)
            {
                float ink = 0;
                for (to = from; to < length && cover[i * line + to * step]; to++) ink += float(cover[i * line + to * step]) / 255;
                for (int at = from; at < to; at++) runs[i * line + at * step] = ink;
            }
    };
    measure(across, height, width, width, 1);
    measure(down, width, height, 1, width);
    int top = height, bottom = -1;
    for (size_t i = 0; i < across.size(); i++)
        if (cover[i])
        {
            Ink[std::min<size_t>(size_t(std::min(across[i], down[i]) * 4 + 0.5f), Ink.size() - 1)] += float(cover[i]) / 255;
            top = std::min(top, int(i) / width), bottom = std::max(bottom, int(i) / width);
        }
    if (bottom >= top) Heights[std::min<size_t>(size_t(bottom - top + 1), Heights.size() - 1)]++;
}

float TypefacePen::Stroke() const
{
    return float(Quantile(Ink, 0.5)) / 4;
}

float TypefacePen::Size() const
{
    // Capital letters are about 0.7 units high.
    return float(Quantile(Heights, 0.75)) / 0.7f;
}

TypefacePen::Letter TypefacePen::Fit(const Outline& outline, const u8* cover, int width, int height) const
{
    // Where the ink of the game's letter starts and ends. Soft edges say it more exactly than whole pixels.
    float left = float(width), right = 0, top = float(height), bottom = 0;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++)
        {
            const float shade = float(cover[y * width + x]) / 255;
            if (shade <= 0) continue;
            left = std::min(left, float(x + 1) - shade), right = std::max(right, float(x) + shade);
            top = std::min(top, float(y + 1) - shade), bottom = std::max(bottom, float(y) + shade);
        }

    Point least = {1e9f, 1e9f}, most = {-1e9f, -1e9f};
    float area = 0, length = 0;
    for (const auto& line : outline)
        for (size_t i = 0; i < line.size(); i++)
        {
            const Point a = line[i], b = line[(i + 1) % line.size()];
            least = {std::min(least.X, a.X), std::min(least.Y, a.Y)}, most = {std::max(most.X, a.X), std::max(most.Y, a.Y)};
            area += (a.X * b.Y - b.X * a.Y) / 2;
            length += std::hypot(b.X - a.X, b.Y - a.Y);
        }
    const Point size = {most.X - least.X, most.Y - least.Y};
    if (right <= left || !(size.X > 0) || !(size.Y > 0)) return {};

    // The strokes of the outline have a thickness too, and the pen adds the rest.
    const float own = std::abs(area) * 2 / length;
    Letter letter;
    const auto stretch = [&](Point thickness) {
        Point scale = {Size(), Size()};
        for (int i = 0; i < 4; i++)
        {
            letter.Pen = {std::max((thickness.X - own * scale.X) / 2, 0.05f), std::max((thickness.Y - own * scale.Y) / 2, 0.05f)};
            scale = {std::max(right - left - letter.Pen.X * 2, 0.02f) / size.X, std::max(bottom - top - letter.Pen.Y * 2, 0.02f) / size.Y};
            // A single stroke stays one. Other letters only become a little wider than they are in the typeface.
            if (size.Y < size.X * 0.15f) scale.Y = std::min(scale.Y, scale.X);
            else scale.X = std::min(scale.X, size.X < size.Y * 0.15f ? scale.Y : std::max(scale.Y * 1.3f, Size() * 1.1f));
        }
        letter.Lines = outline;
        for (auto& line : letter.Lines)
            for (Point& point : line)
                point = {(left + right) / 2 + (point.X - (least.X + most.X) / 2) * scale.X, (top + bottom) / 2 + (point.Y - (least.Y + most.Y) / 2) * scale.Y};
    };

    // With pens of this size, most fonts have as much ink as they have in the game. Some signs have thinner strokes
    // than the rest of their font.
    TypefacePen alone;
    alone.Learn(cover, width, height);
    if (alone.Stroke() > std::max(Stroke() * 2, Stroke() + 1.5f)) return {};
    const float usual = Thickness(std::min(Stroke(), alone.Stroke() * 1.2f));

    // Where strokes are close to each other, they become thinner, or there would be nothing left between them.
    constexpr int Fine = 8;
    Point thickness = {usual, usual};
    for (int i = 0; i < 3; i++)
    {
        stretch(thickness);
        const std::vector<u8> thin = Paint({letter.Lines, {}}, width, height, Fine);
        const int across = (width + LetterPen::Margin * 2) * Fine, lines = (height + LetterPen::Margin * 2) * Fine;
        const Point space = {Space(thin, lines, across, across, 1, Fine), Space(thin, across, lines, 1, across, Fine)};
        const Point next = {std::clamp(space.X * 0.7f, usual / 2, usual), std::clamp(space.Y * 0.7f, usual / 2, usual)};
        if (std::abs(next.X - thickness.X) + std::abs(next.Y - thickness.Y) < 0.05f) break;
        thickness = next;
    }
    return letter;
}

float TypefacePen::Likeness(const Letter& letter, const u8* cover, int width, int height)
{
    constexpr int M = LetterPen::Margin, Fine = 4;
    const int across = width + M * 2, lines = height + M * 2;
    const std::vector<u8> large = Paint(letter, width, height, Fine);
    std::vector<float> ours(size_t(across) * lines), theirs(ours.size());
    for (int y = 0; y < lines * Fine; y++)
        for (int x = 0; x < across * Fine; x++) ours[size_t(y / Fine) * across + x / Fine] += float(large[size_t(y) * across * Fine + x]) / (255 * Fine * Fine);
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) theirs[size_t(y + M) * across + x + M] = float(cover[y * width + x]) / 255;

    // Strokes can be a pixel beside each other. Seen a little out of focus they still are about the same.
    const auto blur = [&](std::vector<float>& picture) {
        for (const auto [count, length, line, step] : {std::array{lines, across, across, 1}, std::array{across, lines, 1, across}})
            for (int i = 0; i < count; i++)
            {
                float before = 0;
                for (int at = 0; at < length; at++)
                {
                    float& here = picture[size_t(i) * line + size_t(at) * step];
                    const float now = here, after = at + 1 < length ? picture[size_t(i) * line + size_t(at + 1) * step] : 0;
                    here = (before + now * 2 + after) / 4;
                    before = now;
                }
            }
    };
    blur(ours), blur(theirs);
    const float count = float(ours.size());
    const float meanOurs = std::accumulate(ours.begin(), ours.end(), 0.f) / count, meanTheirs = std::accumulate(theirs.begin(), theirs.end(), 0.f) / count;
    float both = 0, first = 0, second = 0;
    for (size_t i = 0; i < ours.size(); i++)
    {
        const float a = ours[i] - meanOurs, b = theirs[i] - meanTheirs;
        both += a * b, first += a * a, second += b * b;
    }
    return first > 0 && second > 0 ? both / std::sqrt(first * second) : 0;
}

std::vector<u8> TypefacePen::Paint(const Letter& letter, int width, int height, int scale, float more)
{
    if (letter.Sign)
    {
        const auto sign = letter.Lines.begin() + std::ptrdiff_t(letter.Sign);
        std::vector<u8> ink = Paint({{letter.Lines.begin(), sign}, letter.Pen}, width, height, scale, more);
        const std::vector<u8> added = Paint({{sign, letter.Lines.end()}, letter.SignPen}, width, height, scale, more);
        for (size_t i = 0; i < ink.size(); i++) ink[i] = std::max(ink[i], added[i]);
        return ink;
    }
    const int across = (width + LetterPen::Margin * 2) * scale, lines = (height + LetterPen::Margin * 2) * scale;
    // The pen can be flat. Then everything is made higher until it is round.
    Point pen = {(letter.Pen.X + more) * float(scale), (letter.Pen.Y + more) * float(scale)};
    if (const float least = std::max({std::abs(pen.X) / 8, std::abs(pen.Y) / 8, 0.01f}); pen.X < 0 && pen.Y < 0)
        pen = {std::min(pen.X, -least), std::min(pen.Y, -least)};
    else
        pen = {std::max(pen.X, 0.01f), std::max(pen.Y, 0.01f)};
    const float higher = pen.X / pen.Y;
    const Point reach = {std::abs(pen.X) + 1, std::abs(pen.Y) + 1};
    // For each pixel the way to the nearest line, and how the lines to its left go around it.
    struct Way { float Square = 1e9f, X = 0, Y = 0; };
    std::vector<Way> ways(size_t(across) * lines);
    std::vector<short> turns(size_t(across + 1) * lines);
    for (const auto& line : letter.Lines)
        for (size_t i = 0; i < line.size(); i++)
        {
            const auto spot = [&](Point point) {
                return Point{(point.X + LetterPen::Margin) * float(scale) - 0.5f, (point.Y + LetterPen::Margin) * float(scale) - 0.5f};
            };
            const auto first = [](float at, int limit) { return int(std::clamp(std::ceil(at), 0.f, float(limit))); };
            const Point a = spot(line[i]), b = spot(line[(i + 1) % line.size()]);
            for (int y = first(std::min(a.Y, b.Y), lines); y < first(std::max(a.Y, b.Y), lines); y++)
                turns[size_t(y) * (across + 1) + first(a.X + (float(y) - a.Y) * (b.X - a.X) / (b.Y - a.Y), across)] += b.Y > a.Y ? 1 : -1;

            const float dx = b.X - a.X, dy = (b.Y - a.Y) * higher, square = dx * dx + dy * dy;
            const int fromX = first(std::min(a.X, b.X) - reach.X, across), toX = first(std::max(a.X, b.X) + reach.X, across);
            const int fromY = first(std::min(a.Y, b.Y) - reach.Y, lines), toY = first(std::max(a.Y, b.Y) + reach.Y, lines);
            for (int y = fromY; y < toY; y++)
                for (int x = fromX; x < toX; x++)
                {
                    const float px = float(x) - a.X, py = (float(y) - a.Y) * higher;
                    const float along = square > 0 ? std::clamp((px * dx + py * dy) / square, 0.f, 1.f) : 0;
                    const float ox = px - along * dx, oy = py - along * dy, way = ox * ox + oy * oy;
                    if (Way& nearest = ways[size_t(y) * across + x]; way < nearest.Square) nearest = {way, ox, oy};
                }
        }

    std::vector<u8> picture(ways.size());
    for (int y = 0; y < lines; y++)
        for (int x = 0, around = 0; x < across; x++)
        {
            around += turns[size_t(y) * (across + 1) + x];
            const Way& way = ways[size_t(y) * across + x];
            const float distance = std::sqrt(way.Square);
            // How much further away the next pixel is.
            const float step = distance > 0 ? std::hypot(way.X, way.Y * higher) / distance : 1;
            picture[size_t(y) * across + x] = u8(std::clamp((pen.X + (around ? distance : -distance)) / step + 0.5f, 0.f, 1.f) * 255 + 0.5f);
        }
    return picture;
}

}

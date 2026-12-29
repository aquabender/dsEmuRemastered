#include "SoftPen.h"

#include <algorithm>
#include <array>
#include <math.h>
#include <stdlib.h>

namespace Twinleaf
{

namespace
{
// Directions start on the right and go around by an eighth. Even ones are straight.
constexpr int StepX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
constexpr int StepY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

/// How much finer the middle lines are searched, and from which shade on there is ink.
constexpr int Fine = 4;
constexpr float LeastInk = 0.42f;
/// Points in a DS pixel, across and down, on which the drawn letter and the old one are compared.
constexpr int Grid = 4;
/// The edge of the pen is this wide there, so that a small step already makes a difference.
constexpr float Edge = 0.5f;
constexpr int Rounds = 12;
/// A letter with more places takes too long. No letter of a DS font comes close.
constexpr int MostPlaces = 100;

/// Whether a pixel can go without cutting a stroke, closing a hole or taking away the end of a line.
/// The index has a bit for every neighbor, by direction.
std::array<bool, 256> ListRemovable()
{
    std::array<bool, 256> removable = {};
    for (int around = 0; around < 256; around++)
    {
        const auto ink = [&](int direction) { return (around >> (direction & 7) & 1) != 0; };
        int groups = 0, count = 0;
        for (int direction = 0; direction < 8; direction += 2) groups += !ink(direction) && (ink(direction + 1) || ink(direction + 2));
        for (int direction = 0; direction < 8; direction++) count += ink(direction);
        removable[around] = groups == 1 && count > 1;
    }
    return removable;
}

float Length(float x, float y) { return sqrtf(x * x + y * y); }
float Median(std::vector<float> values)
{
    std::nth_element(values.begin(), values.begin() + ptrdiff_t(values.size() / 2), values.end());
    return values[values.size() / 2];
}
}

void SoftPen::Learn(const u8* cover, int width, int height)
{
    // A stroke is upright if four lines in a row are the same.
    const auto look = [&](int lines, int across, int nextLine, int nextPixel, std::vector<float>& sizes) {
        const auto at = [&](int line, int i) { return i < 0 || i >= across ? 0 : int(cover[line * nextLine + i * nextPixel]); };
        for (int line = 0; line + 3 < lines; line++)
            for (int i = 0, end; i < across; i = end)
            {
                end = i + 1;
                if (at(line, i) < 8) continue;
                int sum = at(line, i);
                while (at(line, end) >= 8) sum += at(line, end++);
                bool same = end - i <= 4;
                for (int other = 1; other < 4 && same; other++)
                    for (int j = i - 1; j <= end && same; j++) same = at(line + other, j) == at(line, j);
                if (same) sizes.push_back(float(sum) / 255);
            }
    };
    look(height, width, width, 1, Widths);
    look(width, height, 1, width, Heights);
}

SoftPen::Size SoftPen::Usual() const
{
    Size size;
    if (!Widths.empty()) size.Width = size.Height = Median(Widths);
    if (!Heights.empty()) size.Height = Median(Heights);
    if (Widths.empty()) size.Width = size.Height;
    return size;
}

std::vector<SoftPen::Part> SoftPen::Fit(const u8* cover, int width, int height, Size usual, float step)
{
    Width = width;
    Height = height;
    Shades.assign(size_t(width + 4) * (height + 4), 0.f);
    float all = 0;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++)
        {
            const float shade = float(cover[y * width + x]) / 255;
            Shades[(y + 2) * (width + 4) + x + 2] = shade;
            all += shade;
        }
    Pen = {std::clamp(usual.Width / 2, 0.35f, 3.f), std::clamp(usual.Height / 2, 0.35f, 3.f)};
    const Size pen = {Pen.X, Pen.Y};
    if (IsFilled()) return {};

    TakeDots();
    Refine();
    Thin();
    Trace();
    if (Places.size() > MostPlaces) return {};
    for (int i = 0; i < 3 && MoveJoint(); i++) {}
    DropUnused();
    Lengthen();
    AddArms();
    if ((Places.empty() && Dots.empty()) || Places.size() > MostPlaces) return {};
    ListStrokes();
    FindWays();
    for (int round = 0; round < Rounds; round++) Improve(pen, step * 0.3f);

    float wrong = 0;
    for (const float missing : Missing) wrong += missing * missing;
    if (sqrtf(wrong / (all + 4)) > 0.33f) return {};
    return ListParts();
}

/// Whether there is more ink in one spot than a pen of this size leaves, as in an arrow or a heart.
bool SoftPen::IsFilled() const
{
    const int side = std::max(3, int(ceilf(std::max(Pen.X, Pen.Y) * 2)) + 1);
    int full = 0;
    for (int y = 0; y + side <= Height; y++)
        for (int x = 0; x + side <= Width; x++)
        {
            bool all = true;
            for (int i = 0; i < side * side && all; i++) all = Cover(x + i % side, y + i / side) > 0.99f;
            full += all;
        }
    // Where strokes meet, there can be one or two.
    return full >= 4;
}

/// Takes the parts out of the letter that stand alone and are round.
void SoftPen::TakeDots()
{
    Dots.clear();
    std::vector<bool> seen(Shades.size());
    std::vector<int> part;
    for (int first = 0; first < int(Shades.size()); first++)
    {
        if (Shades[first] <= 0 || seen[first]) continue;
        part = {first};
        seen[first] = true;
        float sum = 0, sumX = 0, sumY = 0, sumXX = 0, sumYY = 0, sumXY = 0;
        for (size_t i = 0; i < part.size(); i++)
        {
            const float ink = Shades[part[i]], x = float(part[i] % (Width + 4)) - 1.5f, y = float(part[i] / (Width + 4)) - 1.5f;
            sum += ink, sumX += ink * x, sumY += ink * y, sumXX += ink * x * x, sumYY += ink * y * y, sumXY += ink * x * y;
            for (int direction = 0; direction < 8; direction++)
                if (const int next = part[i] + StepY[direction] * (Width + 4) + StepX[direction]; Shades[next] > 0 && !seen[next])
                    seen[next] = true, part.push_back(next);
        }
        // How far the ink spreads tells the size of an ellipse. The pixels themselves spread it by a twelfth.
        const Point center = {sumX / sum, sumY / sum};
        const float spreadX = sumXX / sum - center.X * center.X + 1.f / 12, spreadY = sumYY / sum - center.Y * center.Y + 1.f / 12;
        const float slanted = fabsf(sumXY / sum - center.X * center.Y) / sqrtf(spreadX * spreadY);
        const Point radius = {2 * sqrtf(spreadX), 2 * sqrtf(spreadY)};
        const float area = 3.1416f * radius.X * radius.Y;
        if (sum < 1 || radius.X > 2.6f || radius.Y > 2.6f || radius.X > radius.Y * 1.6f || radius.Y > radius.X * 1.6f
            || slanted > 0.3f || area > sum * 1.5f || area < sum * 0.8f || Cover(int(center.X), int(center.Y)) < 0.9f) continue;
        Dots.push_back({center, radius * sqrtf(sum / area)});
        for (const int pixel : part) Shades[pixel] = 0;
    }
}

/// Fills in the shades between the middles of the pixels.
void SoftPen::Refine()
{
    const int across = (Width + 2) * Fine, down = (Height + 2) * Fine;
    Ink.resize(size_t(across) * down);
    for (int y = 0; y < down; y++)
    {
        const float fromTop = 0.5f + (float(y) + 0.5f) / Fine;
        const int top = int(fromTop);
        const float lower = fromTop - float(top);
        for (int x = 0; x < across; x++)
        {
            const float fromLeft = 0.5f + (float(x) + 0.5f) / Fine;
            const int left = int(fromLeft);
            const float right = fromLeft - float(left);
            const float* pixel = &Shades[top * (Width + 4) + left];
            const float shade = (pixel[0] * (1 - right) + pixel[1] * right) * (1 - lower)
                + (pixel[Width + 4] * (1 - right) + pixel[Width + 5] * right) * lower;
            // The outermost ones are clear, so that nobody has to look where the picture ends.
            Ink[y * across + x] = shade >= LeastInk && x > 0 && y > 0 && x < across - 1 && y < down - 1;
        }
    }
}

/// Takes layer after layer away from all sides, until every stroke is one pixel wide.
void SoftPen::Thin()
{
    static const auto Removable = ListRemovable();
    const int across = (Width + 2) * Fine;
    Skeleton = Ink;
    int next[8];
    for (int i = 0; i < 8; i++) next[i] = StepY[i] * across + StepX[i];
    const auto removable = [&](int pixel) {
        int around = 0;
        for (int i = 0; i < 8; i++) around |= Skeleton[pixel + next[i]] << i;
        return Removable[around];
    };
    std::vector<int> ink, layer;
    for (int i = 0; i < int(Skeleton.size()); i++)
        if (Skeleton[i]) ink.push_back(i);
    for (bool changed = true; changed;)
    {
        changed = false;
        for (const int side : {6, 2, 4, 0})
        {
            layer.clear();
            for (const int pixel : ink)
                if (Skeleton[pixel] && !Skeleton[pixel + next[side]] && removable(pixel)) layer.push_back(pixel);
            for (const int pixel : layer)
                if (removable(pixel)) Skeleton[pixel] = 0, changed = true;
        }
        ink.erase(std::remove_if(ink.begin(), ink.end(), [&](int pixel) { return !Skeleton[pixel]; }), ink.end());
    }
}

/// Follows the thin strokes and puts places on them.
void SoftPen::Trace()
{
    const int across = (Width + 2) * Fine;
    Places.clear();
    Lines.clear();
    std::vector<int> pixels, number(Skeleton.size(), -1);
    for (int i = 0; i < int(Skeleton.size()); i++)
        if (Skeleton[i]) number[i] = int(pixels.size()), pixels.push_back(i);
    std::vector<std::vector<int>> near(pixels.size());
    for (size_t i = 0; i < pixels.size(); i++)
        for (int direction = 0; direction < 8; direction++)
        {
            const int x = StepX[direction], y = StepY[direction] * across;
            const int other = number[pixels[i] + x + y];
            // A corner is no shortcut.
            if (other >= 0 && !(x && y && (Skeleton[pixels[i] + x] || Skeleton[pixels[i] + y]))) near[i].push_back(other);
        }
    const auto at = [&](int i) {
        return Point{(float(pixels[i] % across) + 0.5f) / Fine - 1, (float(pixels[i] / across) + 0.5f) / Fine - 1};
    };

    // Every end and every crossing is a place. A crossing can have several pixels.
    std::vector<int> hub(pixels.size(), -1);
    for (int first = 0; first < int(pixels.size()); first++)
    {
        if (near[first].size() == 2 || hub[first] >= 0) continue;
        std::vector<int> group = {first};
        hub[first] = int(Places.size());
        Point sum;
        for (size_t i = 0; i < group.size(); i++)
        {
            sum = sum + at(group[i]);
            if (near[first].size() < 3) break;
            for (const int other : near[group[i]])
                if (near[other].size() > 2 && hub[other] < 0) hub[other] = hub[first], group.push_back(other);
        }
        Places.push_back(sum * (1.f / float(group.size())));
    }

    std::vector<std::pair<int, int>> done;
    const auto follow = [&](int start, int from, int to) {
        // Goes on until the next end or crossing, or back to the start of a ring.
        std::vector<Point> points = {Places[hub[start]]};
        int last = from, now = to;
        while (hub[now] < 0)
        {
            points.push_back(at(now));
            const int next = near[now][0] == last ? near[now][1] : near[now][0];
            last = now, now = next;
        }
        points.push_back(Places[hub[now]]);
        done.push_back({now, last});
        AddLine(std::move(points), hub[start], hub[now]);
    };
    std::vector<bool> used(pixels.size());
    const auto mark = [&](int from, int to) {
        while (hub[to] < 0)
        {
            used[to] = true;
            const int next = near[to][0] == from ? near[to][1] : near[to][0];
            from = to, to = next;
        }
    };
    for (int i = 0; i < int(pixels.size()); i++)
    {
        if (hub[i] < 0) continue;
        for (const int other : near[i])
        {
            if (std::find(done.begin(), done.end(), std::make_pair(i, other)) != done.end()) continue;
            if (hub[other] == hub[i]) continue;
            mark(i, other);
            follow(i, i, other);
        }
    }
    for (int i = 0; i < int(pixels.size()); i++)
    {
        if (hub[i] >= 0 || used[i]) continue;
        // A ring without a crossing starts anywhere.
        hub[i] = int(Places.size());
        Places.push_back(at(i));
        mark(i, near[i][0]);
        follow(i, i, near[i][0]);
    }
}

/// Puts places on a line, about one DS pixel apart.
void SoftPen::AddLine(std::vector<Point> points, int from, int to)
{
    std::vector<float> along = {0};
    for (size_t i = 1; i < points.size(); i++) along.push_back(along.back() + Length(points[i].X - points[i - 1].X, points[i].Y - points[i - 1].Y));
    for (int round = 0; round < 4; round++)
    {
        Point before = points[0];
        for (size_t i = 1; i + 1 < points.size(); i++)
        {
            const Point here = points[i];
            points[i] = (before + here * 2 + points[i + 1]) * 0.25f;
            before = here;
        }
    }
    const int parts = std::max(from == to ? 3 : 1, int(along.back() + 0.5f));
    std::vector<int> line = {from};
    size_t next = 1;
    for (int part = 1; part < parts; part++)
    {
        const float where = along.back() * float(part) / float(parts);
        while (next + 1 < points.size() && along[next] < where) next++;
        const float t = (where - along[next - 1]) / std::max(along[next] - along[next - 1], 1e-6f);
        line.push_back(int(Places.size()));
        Places.push_back(points[next - 1] * (1 - t) + points[next] * t);
    }
    line.push_back(to);
    Lines.push_back(std::move(line));
}

int SoftPen::Next(int from, int middle) const
{
    for (const Way& way : Ways)
        if (way.From == from && way.Middle == middle) return way.To;
    return -1;
}

std::vector<int> SoftPen::CountEnds() const
{
    std::vector<int> count(Places.size());
    for (const auto& line : Lines) count[line.front()]++, count[line.back()]++;
    return count;
}

/// Where strokes go on through a crossing.
void SoftPen::FindWays()
{
    Ways.clear();
    const auto add = [this](int a, int middle, int b) { Ways.push_back({a, middle, b}), Ways.push_back({b, middle, a}); };
    std::vector<std::vector<int>> ends(Places.size());
    for (const auto& line : Lines)
    {
        for (size_t i = 1; i + 1 < line.size(); i++) add(line[i - 1], line[i], line[i + 1]);
        ends[line.front()].push_back(line[1]);
        ends[line.back()].push_back(line[line.size() - 2]);
    }
    struct Pair { float Angle; int A, B; };
    std::vector<Pair> pairs;
    for (int middle = 0; middle < int(ends.size()); middle++)
    {
        auto& all = ends[middle];
        pairs.clear();
        for (size_t i = 0; i < all.size(); i++)
            for (size_t j = i + 1; j < all.size(); j++)
            {
                const Point a = Places[all[i]] - Places[middle], b = Places[all[j]] - Places[middle];
                if (all[i] != all[j]) pairs.push_back({(a.X * b.X + a.Y * b.Y) / std::max(Length(a.X, a.Y) * Length(b.X, b.Y), 1e-6f), all[i], all[j]});
            }
        std::sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) { return a.Angle < b.Angle; });
        const float most = all.size() > 2 ? -0.75f : 0.3f;
        for (const Pair& pair : pairs)
        {
            if (pair.Angle > most) break;
            if (Next(pair.A, middle) < 0 && Next(pair.B, middle) < 0) add(pair.A, middle, pair.B);
        }
    }
}

/// Whether there is ink all the way between two places.
bool SoftPen::Inside(Point from, Point to) const
{
    const int across = (Width + 2) * Fine, down = (Height + 2) * Fine;
    const int steps = std::max(2, int(Length(to.X - from.X, to.Y - from.Y) * Fine * 1.5f));
    for (int i = 0; i <= steps; i++)
    {
        const Point point = from + (to - from) * (float(i) / float(steps));
        const int x = std::clamp(int((point.X + 1) * Fine), 0, across - 1), y = std::clamp(int((point.Y + 1) * Fine), 0, down - 1);
        if (!Ink[y * across + x]) return false;
    }
    return true;
}

/// Where a slanted stroke meets another one at a sharp corner, the ink between them makes the thin lines join too early.
/// Moves the joint to where the slanted stroke points. Returns whether there was such a corner.
bool SoftPen::MoveJoint()
{
    FindWays();
    const std::vector<int> count = CountEnds();
    for (size_t index = 0; index < Lines.size(); index++)
        for (const bool turned : {false, true})
        {
            std::vector<int> line = Lines[index];
            if (turned) std::reverse(line.begin(), line.end());
            const int joint = line[0];
            if (count[joint] != 3 || line.size() < 4 || Next(line[1], joint) >= 0) continue;
            // The other stroke, from the joint to both of its ends.
            std::vector<std::vector<int>> sides;
            std::vector<size_t> others;
            for (size_t i = 0; i < Lines.size(); i++)
            {
                if (i == index || (Lines[i].front() != joint && Lines[i].back() != joint)) continue;
                sides.push_back(Lines[i]);
                if (sides.back()[0] != joint) std::reverse(sides.back().begin(), sides.back().end());
                others.push_back(i);
            }
            if (sides.size() != 2) continue;

            // How much the line bends if it leaves out its first places and starts somewhere else.
            const auto bend = [&](int from, int first) {
                const Point a = Places[line[first]] - Places[from];
                const Point b = Places[line[std::min(size_t(first) + 2, line.size() - 1)]] - Places[line[first]];
                const float lengthA = Length(a.X, a.Y), lengthB = Length(b.X, b.Y);
                if (lengthA < 0.2f || lengthB < 1e-3f) return 9.f;
                return acosf(std::clamp((a.X * b.X + a.Y * b.Y) / (lengthA * lengthB), -1.f, 1.f));
            };
            float best = bend(joint, 1) - 0.35f;
            int place = -1, first = 0;
            for (const auto& side : sides)
            {
                float walked = 0;
                for (size_t i = 1; i < side.size(); i++)
                {
                    walked += Length(Places[side[i]].X - Places[side[i - 1]].X, Places[side[i]].Y - Places[side[i - 1]].Y);
                    if (walked > 3.6f) break;
                    for (const int skip : {1, 2})
                    {
                        if (size_t(skip) + 1 >= line.size() || !Inside(Places[side[i]], Places[line[skip]])) continue;
                        const float cost = bend(side[i], skip) + 0.03f * walked + 0.05f * float(skip - 1);
                        if (cost < best) best = cost, place = side[i], first = skip;
                    }
                }
            }
            if (place < 0) continue;

            std::vector<int> joined = {place}, whole(sides[0].rbegin(), sides[0].rend());
            whole.insert(whole.end(), sides[1].begin() + 1, sides[1].end());
            const Point from = Places[place], to = Places[line[first]];
            const int parts = int(Length(to.X - from.X, to.Y - from.Y) + 0.4f);
            for (int part = 1; part < parts; part++)
            {
                joined.push_back(int(Places.size()));
                Places.push_back(from + (to - from) * (float(part) / float(parts)));
            }
            joined.insert(joined.end(), line.begin() + first, line.end());

            const auto at = std::find(whole.begin(), whole.end(), place);
            Lines[index] = std::move(joined);
            if (at != whole.begin() && at + 1 != whole.end())
            {
                Lines[others[0]].assign(whole.begin(), at + 1);
                Lines[others[1]].assign(at, whole.end());
            }
            else
            {
                Lines[others[0]] = std::move(whole);
                Lines.erase(Lines.begin() + ptrdiff_t(others[1]));
            }
            return true;
        }
    return false;
}

/// Forgets the places that no line needs any more. A lone dot is a place without a line.
void SoftPen::DropUnused()
{
    std::vector<int> number(Places.size(), -1);
    std::vector<Point> kept;
    const auto keep = [&](int place) {
        if (number[place] < 0) number[place] = int(kept.size()), kept.push_back(Places[place]);
        return number[place];
    };
    if (Lines.empty()) return;
    std::vector<bool> joined(Places.size());
    for (const Way& way : Ways) joined[way.Middle] = joined[way.From] = true;
    for (auto& line : Lines)
        for (int& place : line) joined[place] = true, place = keep(place);
    for (int i = 0; i < int(Places.size()); i++)
        if (!joined[i]) keep(i);
    Places = std::move(kept);
}

/// Thinning takes half a pen off every end. Puts it back, as far as there is ink.
void SoftPen::Lengthen()
{
    const std::vector<int> count = CountEnds();
    for (const auto& line : Lines)
        for (const bool front : {true, false})
        {
            const int end = front ? line.front() : line.back();
            if (count[end] != 1) continue;
            const size_t before = std::min<size_t>(2, line.size() - 1);
            Point way = Places[end] - Places[front ? line[before] : line[line.size() - 1 - before]];
            const float size = Length(way.X, way.Y);
            if (size < 0.2f) continue;
            way = way * (1 / size);
            const float reach = 1 / Length(way.X / Pen.X, way.Y / Pen.Y);
            float more = 0;
            while (more < 1.6f && Inside(Places[end], Places[end] + way * (more + 0.1f + reach))) more += 0.1f;
            Places[end] = Places[end] + way * more;
        }
}

SoftPen::Near SoftPen::Nearest(Point point) const
{
    Near nearest;
    for (int i = 0; i < int(Strokes.size()); i++)
    {
        const Point a = Places[Strokes[i].A], b = Places[Strokes[i].B];
        const float wayX = (b.X - a.X) / Pen.X, wayY = (b.Y - a.Y) / Pen.Y;
        const float toX = (point.X - a.X) / Pen.X, toY = (point.Y - a.Y) / Pen.Y;
        const float length = wayX * wayX + wayY * wayY;
        const float along = length > 1e-9f ? std::clamp((toX * wayX + toY * wayY) / length, 0.f, 1.f) : 0.f;
        const float distance = Length(toX - wayX * along, toY - wayY * along);
        if (distance < nearest.Distance) nearest = {distance, along, i};
    }
    return nearest;
}

/// A bar that only just sticks out of another stroke has no middle line after thinning, like the left half of
/// the one of a small t. Ink that is far away from all lines gets a stroke of its own.
void SoftPen::AddArms()
{
    ListStrokes();
    const int across = (Width + 2) * Fine;
    const auto at = [&](int pixel) { return Point{(float(pixel % across) + 0.5f) / Fine - 1, (float(pixel / across) + 0.5f) / Fine - 1}; };
    std::vector<float> distance(Ink.size());
    for (int i = 0; i < int(Ink.size()); i++)
        if (Ink[i])
            if (const Near nearest = Nearest(at(i)); nearest.Distance > 1.1f) distance[i] = nearest.Distance;

    const size_t strokes = Strokes.size();
    std::vector<int> spot;
    for (int first = 0; first < int(Ink.size()); first++)
    {
        if (distance[first] <= 0) continue;
        spot = {first};
        std::vector<float> distances = {distance[first]};
        distance[first] = 0;
        for (size_t i = 0; i < spot.size(); i++)
            for (const int next : {1, -1, across, -across})
                if (float& other = distance[spot[i] + next]; other > 0) spot.push_back(spot[i] + next), distances.push_back(other), other = 0;
        const float farthest = *std::max_element(distances.begin(), distances.end());
        if (float(spot.size()) < 0.4f * Fine * Fine || farthest < 1.85f || strokes == 0) continue;

        Point tip;
        int count = 0;
        for (size_t i = 0; i < spot.size(); i++)
            if (distances[i] > farthest - 0.4f) tip = tip + at(spot[i]), count++;
        tip = tip * (1.f / float(count));
        const Near nearest = Nearest(tip);
        const Stroke stroke = Strokes[nearest.Stroke];
        const Point foot = Places[stroke.A] * (1 - nearest.Along) + Places[stroke.B] * nearest.Along;
        Point way = tip - foot;
        const float size = Length(way.X, way.Y);
        way = way * (1 / size);
        // The round end of the pen reaches the ink.
        const float reach = 1 / Length(way.X / Pen.X, way.Y / Pen.Y);
        Lines.push_back({nearest.Along < 0.5f ? stroke.A : stroke.B, int(Places.size())});
        Places.push_back(foot + way * std::max(size - reach * 0.6f, 0.5f));
    }
}

void SoftPen::ListStrokes()
{
    Strokes.clear();
    std::vector<bool> joined(Places.size());
    for (const auto& line : Lines)
        for (size_t i = 1; i < line.size(); i++)
        {
            Strokes.push_back({line[i - 1], line[i]});
            joined[line[i - 1]] = joined[line[i]] = true;
        }
    for (int i = 0; i < int(Places.size()); i++)
        if (!joined[i]) Strokes.push_back({i, i});
}

/// Looks up which stroke is next to each of the points on which the letters are compared.
void SoftPen::Compare()
{
    const int across = (Width + 2) * Grid, down = (Height + 2) * Grid;
    Samples.assign(size_t(across) * down, Near());
    const float reachX = Pen.X + Edge * 0.6f, reachY = Pen.Y + Edge * 0.6f;
    for (int i = 0; i < int(Strokes.size()); i++)
    {
        const Point a = Places[Strokes[i].A], b = Places[Strokes[i].B];
        const float wayX = (b.X - a.X) / Pen.X, wayY = (b.Y - a.Y) / Pen.Y;
        const float length = wayX * wayX + wayY * wayY, part = length > 1e-9f ? 1 / length : 0;
        const int left = std::max(0, int((std::min(a.X, b.X) + 1 - reachX) * Grid)), right = std::min(across - 1, int((std::max(a.X, b.X) + 1 + reachX) * Grid));
        const int top = std::max(0, int((std::min(a.Y, b.Y) + 1 - reachY) * Grid)), bottom = std::min(down - 1, int((std::max(a.Y, b.Y) + 1 + reachY) * Grid));
        for (int y = top; y <= bottom; y++)
        {
            const float toY = ((float(y) + 0.5f) / Grid - 1 - a.Y) / Pen.Y;
            for (int x = left; x <= right; x++)
            {
                const float toX = ((float(x) + 0.5f) / Grid - 1 - a.X) / Pen.X;
                const float along = std::clamp((toX * wayX + toY * wayY) * part, 0.f, 1.f);
                const float offX = toX - wayX * along, offY = toY - wayY * along;
                const float distance = sqrtf(offX * offX + offY * offY);
                Near& sample = Samples[size_t(y) * across + x];
                if (distance < sample.Distance) sample = {distance, along, i};
            }
        }
    }
}

/// Moves all places and changes the pen a little, so that the letter comes closer to the old one and its lines are even.
void SoftPen::Improve(Size usual, float tolerance)
{
    Compare();
    const int places = int(Places.size()), size = places * 2 + 2, pen = places * 2;
    Matrix.assign(size_t(size) * size, 0.f);
    Vector.assign(size, 0.f);

    // How each pixel would change if a place moved or the pen grew.
    const int across = (Width + 2) * Grid;
    Missing.resize(size_t(Width + 2) * (Height + 2));
    std::vector<float> change(size);
    std::vector<int> touched;
    const auto add = [&](int index, float value) {
        if (change[index] == 0 && value != 0) touched.push_back(index);
        change[index] += value;
    };
    for (int pixelY = 0; pixelY < Height + 2; pixelY++)
        for (int pixelX = 0; pixelX < Width + 2; pixelX++)
        {
            touched.clear();
            float drawn = 0;
            for (int i = 0; i < Grid * Grid; i++)
            {
                const int x = pixelX * Grid + i % Grid, y = pixelY * Grid + i / Grid;
                const Near& sample = Samples[size_t(y) * across + x];
                if (sample.Stroke < 0) continue;
                const Stroke stroke = Strokes[sample.Stroke];
                const Point a = Places[stroke.A], b = Places[stroke.B];
                const float offX = (float(x) + 0.5f) / Grid - 1 - a.X - (b.X - a.X) * sample.Along;
                const float offY = (float(y) + 0.5f) / Grid - 1 - a.Y - (b.Y - a.Y) * sample.Along;
                // Which way leads out of the pen, and how fast.
                const float distance = std::max(sample.Distance, 1e-4f);
                const float outX = offX / (Pen.X * Pen.X * distance), outY = offY / (Pen.Y * Pen.Y * distance);
                const float speed = std::max(Length(outX, outY), 1e-4f);
                const float ink = 0.5f + (1 - sample.Distance) / (speed * Edge);
                drawn += std::clamp(ink, 0.f, 1.f);
                if (ink <= 0 || ink >= 1) continue;
                constexpr float Weight = 1 / (Edge * Grid * Grid);
                const float byX = outX / speed * Weight, byY = outY / speed * Weight;
                add(stroke.A * 2, byX * (1 - sample.Along));
                add(stroke.A * 2 + 1, byY * (1 - sample.Along));
                add(stroke.B * 2, byX * sample.Along);
                add(stroke.B * 2 + 1, byY * sample.Along);
                add(pen, byX * offX / Pen.X);
                add(pen + 1, byY * offY / Pen.Y);
            }
            const float missing = Cover(pixelX - 1, pixelY - 1) - drawn / (Grid * Grid);
            Missing[pixelY * (Width + 2) + pixelX] = missing;
            // The shades are coarse. A difference that they cannot show is none.
            const float weight = std::max((fabsf(missing) - tolerance) / std::max(fabsf(missing), 1e-6f), 0.08f);
            for (const int i : touched)
            {
                Vector[i] += change[i] * weight * missing;
                for (const int j : touched) Matrix[size_t(i) * size + j] += change[i] * weight * change[j];
            }
            for (const int i : touched) change[i] = 0;
        }

    // A line that keeps its bend is a straight one or a part of a circle. At a real corner, nothing is even.
    Even.assign(places, 1.f);
    for (const Way& way : Ways)
    {
        const Point a = Places[way.Middle] - Places[way.From], b = Places[way.To] - Places[way.Middle];
        const float bend = Length(b.X - a.X, b.Y - a.Y) / std::max({Length(a.X, a.Y), Length(b.X, b.Y), 0.3f}) / 0.6f;
        Even[way.Middle] = std::min(Even[way.Middle], 1 / (1 + bend * bend * bend * bend));
    }
    const auto pull = [&](const int* indexes, const float* factors, int count, float strength) {
        for (int axis = 0; axis < 2; axis++)
        {
            float sum = 0;
            for (int i = 0; i < count; i++) sum += (axis ? Places[indexes[i]].Y : Places[indexes[i]].X) * factors[i];
            for (int i = 0; i < count; i++)
            {
                const int row = indexes[i] * 2 + axis;
                Vector[row] -= strength * factors[i] * sum;
                for (int j = 0; j < count; j++) Matrix[size_t(row) * size + indexes[j] * 2 + axis] += strength * factors[i] * factors[j];
            }
        }
    };
    for (const Way& way : Ways)
    {
        // Every way is there twice, once from each side.
        if (way.From < way.To)
        {
            const int three[] = {way.From, way.Middle, way.To};
            const float factors[] = {1, -2, 1};
            pull(three, factors, 3, 0.02f * Even[way.Middle]);
        }
        const int next = Next(way.Middle, way.To);
        if (next < 0 || next == way.From || way.From > next) continue;
        const int four[] = {way.From, way.Middle, way.To, next};
        const float factors[] = {1, -3, 3, -1};
        pull(four, factors, 4, 0.12f * Even[way.Middle] * Even[way.To]);
    }
    // Lines that are nearly upright or level become just that.
    const auto axisOf = [this](int place, int axis) -> float { return axis ? Places[place].Y : Places[place].X; };
    for (const auto& line : Lines)
        for (int axis = 0; axis < 2; axis++)
            for (size_t start = 0, end; start + 1 < line.size(); start = std::max(end - 1, start + 1))
            {
                float sum = axisOf(line[start], axis);
                for (end = start + 1; end < line.size(); end++)
                {
                    if (fabsf(axisOf(line[end], axis) - sum / float(end - start)) >= 0.16f) break;
                    sum += axisOf(line[end], axis);
                }
                if (end - start < 3 || fabsf(axisOf(line[start], 1 - axis) - axisOf(line[end - 1], 1 - axis)) < 2.6f) continue;
                for (size_t i = start; i < end; i++)
                {
                    const int row = line[i] * 2 + axis;
                    Matrix[size_t(row) * size + row] += 0.8f;
                    Vector[row] += 0.8f * (sum / float(end - start) - axisOf(line[i], axis));
                }
            }
    for (int i = 0; i < pen; i++) Matrix[size_t(i) * size + i] += 0.02f;
    Matrix[size_t(pen) * size + pen] += 2;
    Matrix[size_t(pen + 1) * size + pen + 1] += 2;
    Vector[pen] += 2 * (usual.Width - Pen.X);
    Vector[pen + 1] += 2 * (usual.Height - Pen.Y);

    // Solves the equations. The matrix is symmetric, and the part above its diagonal stays unused.
    for (int i = 0; i < size; i++)
    {
        float* row = &Matrix[size_t(i) * size];
        for (int j = 0; j <= i; j++)
        {
            const float* other = &Matrix[size_t(j) * size];
            float sum = row[j];
            for (int k = 0; k < j; k++) sum -= row[k] * other[k];
            row[j] = i == j ? sqrtf(std::max(sum, 1e-6f)) : sum / other[j];
        }
        float sum = Vector[i];
        for (int k = 0; k < i; k++) sum -= row[k] * Vector[k];
        Vector[i] = sum / row[i];
    }
    for (int i = size - 1; i >= 0; i--)
    {
        Vector[i] /= Matrix[size_t(i) * size + i];
        for (int k = 0; k < i; k++) Vector[k] -= Matrix[size_t(i) * size + k] * Vector[i];
    }
    for (int i = 0; i < places; i++)
        Places[i] = Places[i] + Point{std::clamp(Vector[i * 2], -0.35f, 0.35f), std::clamp(Vector[i * 2 + 1], -0.35f, 0.35f)};
    Pen.X = std::clamp(Pen.X + std::clamp(Vector[pen], -0.08f, 0.08f), 0.3f, 3.f);
    Pen.Y = std::clamp(Pen.Y + std::clamp(Vector[pen + 1], -0.08f, 0.08f), 0.3f, 3.f);
}

/// Makes curves through all places.
std::vector<SoftPen::Part> SoftPen::ListParts() const
{
    std::vector<Part> parts;
    for (const Dot& dot : Dots) parts.push_back({dot.Center, dot.Center, dot.Radius});

    // Which way the curve goes at a place, on the way to a neighbor.
    const auto direction = [&](int place, int to, Point& result) {
        const int back = Next(to, place);
        if (back < 0 || Even[place] < 0.5f) return false;
        const Point a = Places[place] - Places[back], b = Places[to] - Places[place];
        const float lengthA = std::max(Length(a.X, a.Y), 1e-4f), lengthB = std::max(Length(b.X, b.Y), 1e-4f);
        result = (a * (lengthB / lengthA) + b * (lengthA / lengthB)) * (1 / (lengthA + lengthB));
        return true;
    };
    for (const Stroke stroke : Strokes)
    {
        const Point from = Places[stroke.A], to = Places[stroke.B], way = to - from;
        const float length = Length(way.X, way.Y);
        if (length < 1e-3f)
        {
            parts.push_back({from, from, Pen});
            continue;
        }
        const Point straight = way * (1 / length);
        const auto mirrored = [&](Point other) { return straight * (2 * (straight.X * other.X + straight.Y * other.Y)) - other; };
        Point start, end;
        const bool atStart = direction(stroke.A, stroke.B, start), atEnd = direction(stroke.B, stroke.A, end);
        end = end * -1;
        if (!atStart && !atEnd) start = end = straight;
        else if (!atStart) start = mirrored(end);
        else if (!atEnd) end = mirrored(start);
        const Point bendA = start - straight, bendB = end - straight;
        const int count = fabsf(bendA.X) + fabsf(bendA.Y) + fabsf(bendB.X) + fabsf(bendB.Y) < 0.02f ? 1 : 6;
        Point last = from;
        for (int part = 1; part <= count; part++)
        {
            const float t = float(part) / float(count), t2 = t * t, t3 = t2 * t;
            const Point point = part == count ? to : from * (2 * t3 - 3 * t2 + 1) + start * (length * (t3 - 2 * t2 + t))
                + to * (3 * t2 - 2 * t3) + end * (length * (t3 - t2));
            parts.push_back({last, point, Pen});
            last = point;
        }
    }
    return parts;
}

std::vector<u8> SoftPen::Paint(const std::vector<Part>& parts, int width, int height, int scale)
{
    const float size = float(scale), pixel = 1 / size;
    const int across = (width + 2) * scale, down = (height + 2) * scale;
    std::vector<float> depth(size_t(across) * down, -9.f);
    for (const auto& [from, to, pen] : parts)
    {
        const float wayX = (to.X - from.X) / pen.X, wayY = (to.Y - from.Y) / pen.Y;
        const float length = wayX * wayX + wayY * wayY, part = length > 1e-9f ? 1 / length : 0;
        const int left = std::max(0, int((std::min(from.X, to.X) + 1 - pen.X - pixel) * size)), right = std::min(across - 1, int((std::max(from.X, to.X) + 1 + pen.X + pixel) * size));
        const int top = std::max(0, int((std::min(from.Y, to.Y) + 1 - pen.Y - pixel) * size)), bottom = std::min(down - 1, int((std::max(from.Y, to.Y) + 1 + pen.Y + pixel) * size));
        for (int y = top; y <= bottom; y++)
        {
            const float toY = ((float(y) + 0.5f) * pixel - 1 - from.Y) / pen.Y;
            float* line = &depth[size_t(y) * across];
            for (int x = left; x <= right; x++)
            {
                const float toX = ((float(x) + 0.5f) * pixel - 1 - from.X) / pen.X;
                const float along = std::clamp((toX * wayX + toY * wayY) * part, 0.f, 1.f);
                const float offX = toX - wayX * along, offY = toY - wayY * along;
                const float distance = sqrtf(offX * offX + offY * offY) + 1e-4f;
                // From parts of the pen to DS pixels.
                const float speed = sqrtf(offX * offX / (pen.X * pen.X) + offY * offY / (pen.Y * pen.Y)) / distance + 1e-4f;
                line[x] = std::max(line[x], (1 - distance) / speed);
            }
        }
    }

    std::vector<u8> result(depth.size());
    for (size_t i = 0; i < depth.size(); i++) result[i] = u8(std::clamp(depth[i] * size + 0.5f, 0.f, 1.f) * 255 + 0.5f);
    return result;
}

}

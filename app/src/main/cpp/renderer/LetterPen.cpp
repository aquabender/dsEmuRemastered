#include "LetterPen.h"

#include <algorithm>
#include <math.h>
#include <stdlib.h>

namespace Twinleaf
{

namespace
{
// Directions start on the right and go around by an eighth. Even ones are straight.
constexpr int StepX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
constexpr int StepY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

int Opposite(int direction) { return (direction + 4) & 7; }

// How strongly a place wants to stay at its pixel, and how strongly neighbors keep their distance.
constexpr float Stay = 0.03f, Together = 0.05f;
constexpr int Rounds = 60;
// A straight stroke is at least this long.
constexpr int LongRun = 4;
}

std::vector<u8> LetterPen::Draw(const u8* cover, int width, int height, int scale)
{
    Width = width;
    Height = height;
    Scale = scale;
    Across = width + Border * 2;
    Shades.assign(size_t(Across) * (height + Border * 2), 0.f);
    Plain = true;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++)
        {
            // Less than this is no ink.
            const u8 shade = cover[y * width + x] < 8 ? 0 : cover[y * width + x];
            Shades[(y + Border) * Across + x + Border] = float(shade) / 255;
            if (shade != 0 && shade != 255) Plain = false;
        }

    Place();
    Join();
    Straighten();
    Hold();
    Relax();
    Paint();

    std::vector<u8> result(Depth.size());
    for (size_t i = 0; i < Depth.size(); i++)
        result[i] = u8(std::clamp(Depth[i] * float(scale) + 0.5f, 0.f, 1.f) * 255 + 0.5f);
    return result;
}

/// Puts a place on every pixel. A pixel with little ink belongs to the edge of a stroke, so its place moves towards the ink.
void LetterPen::Place()
{
    Nodes.clear();
    Numbers.assign(Shades.size(), -1);
    for (int y = 0; y < Height; y++)
        for (int x = 0; x < Width; x++)
        {
            const float shade = Cover(x, y);
            if (shade <= 0) continue;
            const float toX = Cover(x + 1, y) - Cover(x - 1, y)
                + 0.25f * (Cover(x + 1, y + 1) + Cover(x + 1, y - 1) - Cover(x - 1, y + 1) - Cover(x - 1, y - 1));
            const float toY = Cover(x, y + 1) - Cover(x, y - 1)
                + 0.25f * (Cover(x + 1, y + 1) + Cover(x - 1, y + 1) - Cover(x + 1, y - 1) - Cover(x - 1, y - 1));
            const float slope = sqrtf(toX * toX + toY * toY);
            // Without a side that has more ink, the stroke is just thinner.
            const float side = std::min(1.f, slope / std::max(shade, 0.3f));
            const float shift = slope > 1e-6f ? (1 - shade) * side / slope : 0;

            Node node;
            node.X = x;
            node.Y = y;
            node.Home = node.At = {float(x) + 0.5f + toX * shift, float(y) + 0.5f + toY * shift};
            node.Radius = 0.5f * (shade + (1 - shade) * side);
            std::fill(node.Near, node.Near + 8, -1);
            node.Held = false;
            Numbers[(y + Border) * Across + x + Border] = int(Nodes.size());
            Nodes.push_back(node);
        }
}

void LetterPen::Join(int a, int b, int direction)
{
    Nodes[a].Near[direction] = b;
    Nodes[b].Near[Opposite(direction)] = a;
}

void LetterPen::Join()
{
    const auto number = [this](int x, int y) { return Numbers[(y + Border) * Across + x + Border]; };
    for (int i = 0; i < int(Nodes.size()); i++)
    {
        const int x = Nodes[i].X, y = Nodes[i].Y;
        if (Ink(x + 1, y)) Join(i, number(x + 1, y), 0);
        if (Ink(x, y + 1)) Join(i, number(x, y + 1), 2);
        for (const int side : {1, -1})
        {
            if (!Ink(x + side, y + 1)) continue;
            const bool beside = Ink(x + side, y), under = Ink(x, y + 1);
            if (beside && under) continue;
            // Two pixels that only touch at a corner are one stroke, unless they are only a trace of ink.
            // With a third pixel between them, they are on the edge of a slanted or round stroke, or at a real corner.
            const bool joined = beside == under
                ? Plain || std::min(Cover(x, y), Cover(x + side, y + 1)) > 0.5f
                : beside ? Notch(x, y + 1, x + side, y) : Notch(x + side, y, x, y + 1);
            if (joined) Join(i, number(x + side, y + 1), side > 0 ? 1 : 3);
        }
    }
}

/// Whether the edge of a stroke should run straight past an empty pixel with ink on two sides and, between them, a corner.
bool LetterPen::Notch(int emptyX, int emptyY, int cornerX, int cornerY) const
{
    const int toX = emptyX - cornerX, toY = emptyY - cornerY;
    // A thin stroke that turns. Straighten looks at those.
    if (Plain && Ink(cornerX + 1, cornerY) + Ink(cornerX - 1, cornerY) + Ink(cornerX, cornerY + 1) + Ink(cornerX, cornerY - 1) == 2)
        return false;

    // How far both edges go on in a straight line from here.
    int down = 0, right = 0;
    while (Ink(cornerX, cornerY + toY * (down + 1)) && !Ink(emptyX, cornerY + toY * (down + 1))) down++;
    while (Ink(cornerX + toX * (right + 1), cornerY) && !Ink(cornerX + toX * (right + 1), emptyY)) right++;
    if (down >= 2 && right >= 2) return false;
    // A gap of one pixel, which has to stay open.
    if (Ink(cornerX + toX * (right + 1), emptyY) && Ink(cornerX + toX * (right + 1), cornerY)) return false;
    if (Ink(emptyX, cornerY + toY * (down + 1)) && Ink(cornerX, cornerY + toY * (down + 1))) return false;
    // A bar that sticks out by a single pixel, like that of a small t.
    if (right == 1 && !Ink(cornerX + toX, cornerY - toY) && !Ink(cornerX + toX * 2, cornerY)) return false;
    if (down == 1 && !Ink(cornerX - toX, cornerY + toY) && !Ink(cornerX, cornerY + toY * 2)) return false;
    return true;
}

/// How many pixels of the same shade follow in a direction.
int LetterPen::Run(int x, int y, int direction) const
{
    const float shade = Cover(x, y);
    int length = 0;
    while (fabsf(Cover(x + StepX[direction] * (length + 1), y + StepY[direction] * (length + 1)) - shade) < 0.01f) length++;
    return length;
}

/// Two slanted steps meet at a right angle. In a V that is a real corner. In an s it is a part of a curve, which turns on
/// in the same way after it.
bool LetterPen::RoundCorner(int corner, int a, int b) const
{
    enum { Straight, Turned, Curve };
    const auto follow = [&](int from, int to) {
        // 1 if the way turns to the right at the corner, and 7 if it turns to the left.
        const int same = ((to - Opposite(from)) & 7) < 4 ? 1 : 7;
        int found = Straight, way = to;
        for (int place = Nodes[corner].Near[to], steps = 0; place != corner && steps < 40; place = Nodes[place].Near[way], steps++)
        {
            const Node& node = Nodes[place];
            if (std::count(node.Near, node.Near + 8, -1) != 6) return found;
            if (node.Near[way] >= 0) continue;
            int next = 0;
            while (node.Near[next] < 0 || next == Opposite(way)) next++;
            if (((next - way) & 7) != same) return found == Turned ? int(Straight) : found;
            if (found == Turned) return int(Curve);
            found = Turned;
            way = next;
        }
        return found;
    };
    const int one = follow(b, a), other = follow(a, b);
    return one == Curve || other == Curve || (one == Turned) != (other == Turned);
}

/// Lists which places should lie on one line.
void LetterPen::Straighten()
{
    if (Pulls.size() < Nodes.size()) Pulls.resize(Nodes.size());
    for (size_t i = 0; i < Nodes.size(); i++) Pulls[i].clear();
    const auto line = [this](int a, int middle, int b) {
        Pulls[middle].push_back({a, b, true});
        Pulls[a].push_back({middle, b, false});
        Pulls[b].push_back({middle, a, false});
    };
    // A stair goes on in the other direction after a single pixel. A corner does not.
    const auto stair = [this](const Node& corner, int out, int other) {
        if (Run(corner.X, corner.Y, out) != 1) return false;
        const Node& next = Nodes[corner.Near[out]];
        for (int direction = 0; direction < 8; direction++)
            if (next.Near[direction] >= 0 && direction != Opposite(out)
                && StepX[direction] * StepX[other] + StepY[direction] * StepY[other] < 0) return true;
        return false;
    };

    for (int i = 0; i < int(Nodes.size()); i++)
    {
        const Node& node = Nodes[i];
        const int joined = 8 - int(std::count(node.Near, node.Near + 8, -1));
        for (int a = 0; a < 8; a++)
        {
            if (node.Near[a] < 0) continue;
            for (int b = a + 2; b < 8; b++)
            {
                if (node.Near[b] < 0) continue;
                const int turn = b - a;
                if (turn >= 3 && turn <= 5) line(node.Near[a], i, node.Near[b]);
                else if (turn != 7 && Plain && joined == 2 && a % 2 == 0 && b % 2 == 0 && (stair(node, a, b) || stair(node, b, a)))
                    line(node.Near[a], i, node.Near[b]);
                else if (turn != 7 && Plain && joined == 2 && a % 2 == 1 && b % 2 == 1 && RoundCorner(i, a, b))
                    line(node.Near[a], i, node.Near[b]);
            }
        }
    }
}

/// Whether a straight stroke really ends at its last pixel, or at a corner or a crossing, instead of going over into a curve.
bool LetterPen::RealEnd(int x, int y, int direction) const
{
    const int index = Numbers[(y + Border) * Across + x + Border];
    const Node& node = Nodes[index];
    const int back = Opposite(direction);
    bool alone = true;
    for (int other = 0; other < 8; other++)
    {
        if (node.Near[other] < 0 || other == back) continue;
        alone = false;
        if (StepX[other] * StepX[direction] + StepY[other] * StepY[direction] > 0) return false;
    }
    if (alone || node.Near[back] < 0) return true;
    for (const Pull& pull : Pulls[index])
        if (pull.Middle && (pull.A == node.Near[back] || pull.B == node.Near[back])) return false;
    return true;
}

/// Straight strokes stay where they are, except close to where they become a curve.
void LetterPen::Hold()
{
    for (Node& node : Nodes)
        for (const int direction : {0, 2})
        {
            const int on = Run(node.X, node.Y, direction), back = Run(node.X, node.Y, Opposite(direction));
            if (on + back + 1 < LongRun) continue;
            if ((on >= 2 || RealEnd(node.X + StepX[direction] * on, node.Y + StepY[direction] * on, direction))
                && (back >= 2 || RealEnd(node.X - StepX[direction] * back, node.Y - StepY[direction] * back, Opposite(direction))))
                node.Held = true;
        }
    if (!Plain) return;

    // The hook at the end of a stroke, as in an f, points to the side and not half up.
    const auto at = [this](const Node& node, int direction, int steps) {
        return Numbers[(node.Y + StepY[direction] * steps + Border) * Across + node.X + StepX[direction] * steps + Border];
    };
    for (const Node& node : Nodes)
    {
        if (std::count(node.Near, node.Near + 8, -1) != 7) continue;
        const int direction = int(std::find_if(node.Near, node.Near + 8, [](int near) { return near >= 0; }) - node.Near);
        const int run = Run(node.X, node.Y, direction);
        if (direction % 2 || run > 2) continue;
        const Node& last = Nodes[at(node, direction, run)];
        if (std::count(last.Near, last.Near + 8, -1) != 6) continue;
        for (const int side : {1, -1})
            if (const int next = last.Near[(direction + side) & 7]; next >= 0 && Run(Nodes[next].X, Nodes[next].Y, (direction + side * 2) & 7) >= run)
                for (int i = 0; i <= run; i++) Nodes[at(node, direction, i)].Held = true;
    }
}

void LetterPen::Relax()
{
    const float limit = Plain ? 0.45f : 0.4f;
    for (int round = 0; round < Rounds; round++)
        for (size_t i = 0; i < Nodes.size(); i++)
        {
            Node& node = Nodes[i];
            if (node.Held) continue;
            Point sum = node.Home * Stay;
            float weight = Stay;
            for (const Pull& pull : Pulls[i])
            {
                if (pull.Middle) sum = sum + (Nodes[pull.A].At + Nodes[pull.B].At) * 2, weight += 4;
                else sum = sum + Nodes[pull.A].At * 2 - Nodes[pull.B].At, weight += 1;
            }
            for (const int other : node.Near)
                if (other >= 0) sum = sum + (Nodes[other].At + node.Home - Nodes[other].Home) * Together, weight += Together;
            node.At = {std::clamp(sum.X / weight, node.Home.X - limit, node.Home.X + limit),
                       std::clamp(sum.Y / weight, node.Home.Y - limit, node.Home.Y + limit)};
        }
}

/// Where a stroke from one place to the next goes on after it.
LetterPen::Point LetterPen::Beyond(int from, int to) const
{
    Point sum;
    int count = 0;
    for (const Pull& pull : Pulls[to])
        if (pull.Middle && (pull.A == from || pull.B == from))
        {
            sum = sum + Nodes[pull.A == from ? pull.B : pull.A].At;
            count++;
        }
    return count ? sum * (1.f / float(count)) : Nodes[to].At * 2 - Nodes[from].At;
}

void LetterPen::Paint()
{
    Depth.assign(size_t(Width + Margin * 2) * (Height + Margin * 2) * Scale * Scale, -9.f);
    for (int i = 0; i < int(Nodes.size()); i++)
    {
        const Node& node = Nodes[i];
        bool alone = true;
        for (int direction = 0; direction < 8; direction++)
        {
            const int j = node.Near[direction];
            if (j < 0) continue;
            alone = false;
            // Every pair once.
            if (direction >= 4) continue;
            const Node& next = Nodes[j];
            const Point before = Beyond(j, i), after = Beyond(i, j);
            // A curve through all places. Where it is straight, one line is enough.
            const Point bendA = before - node.At * 2 + next.At, bendB = node.At - next.At * 2 + after;
            const int parts = fabsf(bendA.X) + fabsf(bendA.Y) + fabsf(bendB.X) + fabsf(bendB.Y) < 0.02f ? 1 : 4;
            Point last = node.At;
            float lastRadius = node.Radius;
            for (int part = 1; part <= parts; part++)
            {
                const float t = float(part) / float(parts);
                const Point point = part == parts ? next.At : (node.At * 2 + (next.At - before) * t
                    + (before * 2 - node.At * 5 + next.At * 4 - after) * (t * t)
                    + (node.At * 3 - before - next.At * 3 + after) * (t * t * t)) * 0.5f;
                const float radius = node.Radius + (next.Radius - node.Radius) * t;
                Stroke(last, point, lastRadius, radius);
                last = point;
                lastRadius = radius;
            }
        }
        // A single dot would look smaller than its pixel.
        if (alone) Stroke(node.At, node.At, node.Radius + 0.06f, node.Radius + 0.06f);
    }

    // Close the small holes between four places, and between three on a soft edge.
    const auto number = [this](int x, int y) { return Numbers[(y + Border) * Across + x + Border]; };
    for (int y = 0; y + 1 < Height; y++)
        for (int x = 0; x + 1 < Width; x++)
        {
            const int around[4] = {number(x, y), number(x + 1, y), number(x + 1, y + 1), number(x, y + 1)};
            int present[4], count = 0;
            for (const int index : around)
                if (index >= 0) present[count++] = index;
            if (count == 4 || (count == 3 && !Plain)) Fill(present, count);
        }
}

/// Draws a line of the pen, from one width to another.
void LetterPen::Stroke(Point from, Point to, float startRadius, float endRadius)
{
    const float scale = float(Scale), pixel = 1.f / scale;
    const int across = (Width + Margin * 2) * Scale, lines = (Height + Margin * 2) * Scale;
    from = {from.X + Margin, from.Y + Margin};
    to = {to.X + Margin, to.Y + Margin};
    const float reach = std::max(startRadius, endRadius) + pixel;
    const int left = std::max(0, int((std::min(from.X, to.X) - reach) * scale));
    const int right = std::min(across - 1, int((std::max(from.X, to.X) + reach) * scale));
    const int top = std::max(0, int((std::min(from.Y, to.Y) - reach) * scale));
    const int bottom = std::min(lines - 1, int((std::max(from.Y, to.Y) + reach) * scale));
    const Point way = to - from;
    const float length = way.X * way.X + way.Y * way.Y, part = length > 1e-9f ? 1 / length : 0;
    for (int y = top; y <= bottom; y++)
    {
        const float dy = (float(y) + 0.5f) * pixel - from.Y;
        float* depth = &Depth[size_t(y) * across];
        for (int x = left; x <= right; x++)
        {
            const float dx = (float(x) + 0.5f) * pixel - from.X;
            const float t = std::clamp((dx * way.X + dy * way.Y) * part, 0.f, 1.f);
            const float offX = dx - way.X * t, offY = dy - way.Y * t;
            depth[x] = std::max(depth[x], startRadius + (endRadius - startRadius) * t - sqrtf(offX * offX + offY * offY));
        }
    }
}

void LetterPen::Fill(const int* corners, int count)
{
    const float scale = float(Scale), pixel = 1.f / scale;
    const int across = (Width + Margin * 2) * Scale, lines = (Height + Margin * 2) * Scale;
    Point points[4];
    float left = 1e9f, right = 0, top = 1e9f, bottom = 0, area = 0;
    for (int i = 0; i < count; i++)
    {
        points[i] = {Nodes[corners[i]].At.X + Margin, Nodes[corners[i]].At.Y + Margin};
        left = std::min(left, points[i].X), right = std::max(right, points[i].X);
        top = std::min(top, points[i].Y), bottom = std::max(bottom, points[i].Y);
    }
    for (int i = 0; i < count; i++)
    {
        const Point a = points[i], b = points[(i + 1) % count];
        area += a.X * b.Y - a.Y * b.X;
    }
    const float turn = area < 0 ? -1.f : 1.f;
    for (int y = std::max(0, int(top * scale)); y <= std::min(lines - 1, int(bottom * scale)); y++)
        for (int x = std::max(0, int(left * scale)); x <= std::min(across - 1, int(right * scale)); x++)
        {
            const Point here = {(float(x) + 0.5f) * pixel, (float(y) + 0.5f) * pixel};
            bool inside = true;
            for (int i = 0; i < count && inside; i++)
            {
                const Point a = points[i], b = points[(i + 1) % count];
                inside = ((b.X - a.X) * (here.Y - a.Y) - (b.Y - a.Y) * (here.X - a.X)) * turn >= 0;
            }
            if (inside) Depth[size_t(y) * across + x] = 1;
        }
}

}

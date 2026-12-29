#include "SunView.h"

#include <algorithm>
#include <cmath>

#include "GPU3D.h"

namespace Twinleaf
{

namespace
{
/// How far the sun stands above the ground, to the left of the player and behind them.
constexpr float High = 1, Left = 0.8f, Behind = 0.45f;
/// Shadows end at this many times the usual distance. Beyond that, one texel would be larger than what throws them.
constexpr float Reach = 3;
constexpr int Most = 2048;

struct Place { float X, Y, Z; };

Place operator-(const Place& a, const Place& b) { return {a.X - b.X, a.Y - b.Y, a.Z - b.Z}; }
Place operator+(const Place& a, const Place& b) { return {a.X + b.X, a.Y + b.Y, a.Z + b.Z}; }
Place operator*(const Place& a, float by) { return {a.X * by, a.Y * by, a.Z * by}; }
float dot(const Place& a, const Place& b) { return a.X * b.X + a.Y * b.Y + a.Z * b.Z; }
Place cross(const Place& a, const Place& b) { return {a.Y * b.Z - a.Z * b.Y, a.Z * b.X - a.X * b.Z, a.X * b.Y - a.Y * b.X}; }
Place unit(const Place& a) { return a * (1 / std::sqrt(std::max(dot(a, a), 1e-20f))); }

/// A surface that the sun can shine on.
struct Surface { Place Faces; float Area; };
struct Distance { float Away, Pixels; };

/// The direction that most surfaces around the given one have in common, and how large they are together.
float gather(const Surface* surfaces, int count, Place& up)
{
    Place sum {};
    float area = 0;
    for (int i = 0; i < count; i++)
    {
        // Goes to zero at about 25 degrees, so that a slope does not count all at once.
        const float close = dot(surfaces[i].Faces, up) - 0.9f;
        if (close <= 0) continue;
        const float weight = surfaces[i].Area * close * 10;
        sum = sum + surfaces[i].Faces * weight;
        area += weight;
    }
    if (area > 0) up = unit(sum);
    return area;
}
}

bool SunView::Find(const melonDS::Polygon* const* polygons, int count, int width, int height, const float (&lens)[2])
{
    static Surface surfaces[Most];
    static Distance distances[Most];
    int facing = 0, all = 0;
    const auto place = [&](const melonDS::Vertex& corner) {
        const float away = corner.Position[3] / 4096.f;
        return Place {(corner.HiresPosition[0] / (8.f * width) - 1) * lens[0] * away, (corner.HiresPosition[1] / (8.f * height) - 1) * lens[1] * away, away};
    };
    const auto counts = [](const melonDS::Polygon& polygon) {
        return !polygon.Degenerate && !polygon.Translucent && !polygon.IsShadowMask && polygon.NumVertices >= 3 && !ViewDepth::IsFlat(polygon);
    };
    for (int i = 0; i < count && all < Most; i++)
    {
        const melonDS::Polygon& polygon = *polygons[i];
        if (!counts(polygon)) continue;
        const Place first = place(*polygon.Vertices[0]);
        Place normal {}, last = place(*polygon.Vertices[1]) - first;
        float pixels = 0, away = first.Z;
        for (melonDS::u32 k = 1; k < polygon.NumVertices; k++)
        {
            const melonDS::Vertex& a = *polygon.Vertices[k];
            const melonDS::Vertex& b = *polygon.Vertices[k + 1 < polygon.NumVertices ? k + 1 : 0];
            pixels += float(a.FinalPosition[0]) * b.FinalPosition[1] - float(a.FinalPosition[1]) * b.FinalPosition[0];
            away += a.Position[3] / 4096.f;
            if (k + 1 == polygon.NumVertices) break;
            const Place next = place(b) - first;
            normal = normal + cross(last, next);
            last = next;
        }
        const melonDS::Vertex& a = *polygon.Vertices[0];
        const melonDS::Vertex& b = *polygon.Vertices[1];
        pixels += float(a.FinalPosition[0]) * b.FinalPosition[1] - float(a.FinalPosition[1]) * b.FinalPosition[0];
        distances[all++] = {away / polygon.NumVertices, std::abs(pixels) + 1};

        const float area = std::sqrt(dot(normal, normal));
        if (area <= 0) continue;
        normal = normal * ((dot(normal, first) > 0 ? -1 : 1) / area);
        // Up is where the numbers of the lines get smaller.
        if (normal.Y < -0.05f) surfaces[facing++] = {normal, area};
    }
    if (!facing)
    {
        Known = false;
        return false;
    }

    // The largest ones are candidates for the ground.
    const int candidates = std::min(facing, 12);
    std::partial_sort(surfaces, surfaces + candidates, surfaces + facing, [](const Surface& a, const Surface& b) { return a.Area > b.Area; });
    Place best {};
    float most = 0;
    for (int i = 0; i < candidates; i++)
    {
        Place up = surfaces[i].Faces;
        const float area = gather(surfaces, facing, up);
        if (area > most) most = area, best = up;
    }
    if (Known)
    {
        // The ground of the frame before stays the ground as long as there is still enough of it.
        Place same {Up[0], Up[1], Up[2]};
        float area = 0;
        for (int i = 0; i < 4; i++) area = gather(surfaces, facing, same);
        if (area > most * 0.5f) best = same;
    }
    for (int i = 0; i < 4; i++) gather(surfaces, facing, best);
    Up[0] = best.X, Up[1] = best.Y, Up[2] = best.Z;
    Known = true;

    const Place right = unit(cross({0, 0, 1}, best)) * -1, ahead = unit(cross(right, best));
    const Place forward = ahead.Z < 0 ? ahead * -1 : ahead, side = right.X < 0 ? right * -1 : right;
    const Place sun = unit(best * High - side * Left - forward * Behind);
    Sun[0] = sun.X, Sun[1] = sun.Y, Sun[2] = sun.Z;
    const Place across = unit(cross(sun, forward)), along = cross(sun, across);

    // Half of the picture is closer than the usual distance.
    std::sort(distances, distances + all, [](const Distance& a, const Distance& b) { return a.Away < b.Away; });
    float pixels = 0, limit = 0;
    for (int i = 0; i < all; i++) pixels += distances[i].Pixels;
    for (int i = 0; i < all && pixels > 0; i++) limit = distances[i].Away, pixels -= distances[i].Pixels * 2;
    limit *= Reach;

    float low[3] = {1e9f, 1e9f, 1e9f}, high[3] = {-1e9f, -1e9f, -1e9f};
    for (int i = 0; i < count; i++)
    {
        if (!counts(*polygons[i])) continue;
        for (melonDS::u32 k = 0; k < polygons[i]->NumVertices; k++)
        {
            Place at = place(*polygons[i]->Vertices[k]);
            if (at.Z > limit) at = at * (limit / at.Z);
            const float seen[3] = {dot(at, across), dot(at, along), -dot(at, sun)};
            for (int axis = 0; axis < 3; axis++)
            {
                low[axis] = std::min(low[axis], seen[axis]);
                high[axis] = std::max(high[axis], seen[axis]);
            }
        }
    }
    const Place ways[3] = {across, along, sun * -1};
    for (int axis = 0; axis < 3; axis++)
    {
        const float scale = 2 / std::max((high[axis] - low[axis]) * 1.02f, 1e-6f), middle = (high[axis] + low[axis]) / 2;
        Lines[axis][0] = ways[axis].X * scale;
        Lines[axis][1] = ways[axis].Y * scale;
        Lines[axis][2] = ways[axis].Z * scale;
        Lines[axis][3] = -middle * scale;
    }
    return true;
}

}

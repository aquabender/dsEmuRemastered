#include "ViewDepth.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "GPU3D.h"

namespace Twinleaf
{

namespace
{
/// The depth buffer has 24 bits, and W is 4096 at a distance of 1.
constexpr float DepthSteps = 1 << 24, One = 4096;
}

float ViewDepth::Distance(float depth) const
{
    return Straight ? depth * (DepthSteps / One) : 1 / std::max(Start + depth * Slope, 0.000001f);
}

bool ViewDepth::IsFlat(const melonDS::Polygon& polygon)
{
    // Without perspective W is the same everywhere, and a round number. With it, W is the distance.
    const melonDS::s32 w = polygon.Vertices[0]->Position[3];
    if (w <= 0 || (w & (w - 1))) return false;
    for (melonDS::u32 i = 1; i < polygon.NumVertices; i++)
        if (polygon.Vertices[i]->Position[3] != w) return false;
    return true;
}

std::optional<ViewDepth> ViewDepth::Find(const melonDS::Polygon* const* polygons, int count)
{
    if (count <= 0) return {};
    ViewDepth result;
    result.Straight = polygons[0]->WBuffer;

    // With perspective, 1 / W is a straight line over Z. All surfaces that a game draws through one lens share this
    // line, so the one that fits most of the picture counts.
    struct Line { float Start, Slope, Z[2], Near[2], Area; };
    static Line lines[2048];
    int found = 0;
    for (int i = 0; i < count && found < 2048; i++)
    {
        const melonDS::Polygon& polygon = *polygons[i];
        if (polygon.Degenerate || polygon.Translucent || polygon.IsShadowMask || polygon.NumVertices < 3) continue;
        melonDS::u32 low = 0, high = 0;
        int area = 0;
        for (melonDS::u32 k = 0; k < polygon.NumVertices; k++)
        {
            const melonDS::Vertex& one = *polygon.Vertices[k];
            const melonDS::Vertex& other = *polygon.Vertices[k + 1 < polygon.NumVertices ? k + 1 : 0];
            area += one.FinalPosition[0] * other.FinalPosition[1] - one.FinalPosition[1] * other.FinalPosition[0];
            if (one.Position[3] < polygon.Vertices[low]->Position[3]) low = k;
            if (one.Position[3] > polygon.Vertices[high]->Position[3]) high = k;
        }
        const float front = polygon.Vertices[low]->Position[3], back = polygon.Vertices[high]->Position[3];
        // Seen straight from the front, it says nothing about the line.
        if (front <= 0 || back < front * 1.02f) continue;
        if (result.Straight) return result;
        Line& line = lines[found];
        line.Z[0] = polygon.FinalZ[low] / DepthSteps;
        line.Z[1] = polygon.FinalZ[high] / DepthSteps;
        line.Near[0] = One / front;
        line.Near[1] = One / back;
        if (line.Z[1] <= line.Z[0]) continue;
        line.Slope = (line.Near[1] - line.Near[0]) / (line.Z[1] - line.Z[0]);
        line.Start = line.Near[0] - line.Slope * line.Z[0];
        line.Area = std::abs(area) + 1;
        found++;
    }
    if (!found) return {};

    const auto fits = [](const Line& line, const Line& other) {
        const auto close = [&](int end) {
            return std::abs(line.Start + line.Slope * other.Z[end] - other.Near[end]) < other.Near[end] * 0.03f;
        };
        return close(0) && close(1);
    };
    // The largest ones are candidates.
    const int candidates = std::min(found, 8);
    std::partial_sort(lines, lines + candidates, lines + found, [](const Line& a, const Line& b) { return a.Area > b.Area; });
    const Line* best = lines;
    float most = 0;
    for (int i = 0; i < candidates; i++)
    {
        float area = 0;
        for (int k = 0; k < found; k++)
            if (fits(lines[i], lines[k])) area += lines[k].Area;
        if (area <= most) continue;
        most = area;
        best = &lines[i];
    }

    // The DS rounds the depth of every corner, so all surfaces that fit know the line better than one alone.
    double sum = 0, z = 0, near = 0, squares = 0, products = 0;
    for (int k = 0; k < found; k++)
    {
        if (!fits(*best, lines[k])) continue;
        for (int end = 0; end < 2; end++)
        {
            const double weight = lines[k].Area, x = lines[k].Z[end], y = lines[k].Near[end];
            sum += weight;
            z += weight * x;
            near += weight * y;
            squares += weight * x * x;
            products += weight * x * y;
        }
    }
    const double spread = squares - z * z / sum;
    result.Slope = spread > 0 ? float((products - z * near / sum) / spread) : best->Slope;
    result.Start = float((near - result.Slope * z) / sum);
    return result;
}

}

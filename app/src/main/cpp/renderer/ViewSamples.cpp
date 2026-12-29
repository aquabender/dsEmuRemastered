#include "ViewSamples.h"

#include "Space.h"

namespace Twinleaf
{

using melonDS::Polygon;
using melonDS::u32;
using melonDS::Vertex;

namespace
{
/// How many times as far away as half of the ground the light still reaches.
constexpr float Reach = 4;
/// The DS cuts a polygon at the six sides of the view, so four corners can become ten.
constexpr u32 MostCorners = 10;
}

void ViewSamples::Find(const Polygon* const* polygons, int count, const float (&lens)[2], int width, int height)
{
    // One divided by the distance changes evenly over a surface.
    float near[Count] {};
    int seen[Count];
    for (int i = 0; i < count; i++)
    {
        const Polygon& polygon = *polygons[i];
        if (!isSolid(polygon)) continue;
        // In steps from one place to the next.
        float x[MostCorners], y[MostCorners], here[MostCorners];
        float left = Across, right = -1, top = Down, bottom = -1;
        for (u32 k = 0; k < polygon.NumVertices; k++)
        {
            const Vertex& corner = *polygon.Vertices[k];
            here[k] = 4096.f / std::max(corner.Position[3], 1);
            x[k] = corner.HiresPosition[0] * Across / (16.f * width) - .5f;
            y[k] = corner.HiresPosition[1] * Down / (16.f * height) - .5f;
            left = std::min(left, x[k]), right = std::max(right, x[k]);
            top = std::min(top, y[k]), bottom = std::max(bottom, y[k]);
        }
        const int fromX = int(std::ceil(std::max(left, 0.f))), toX = int(std::floor(std::min(right, Across - 1.f)));
        const int fromY = int(std::ceil(std::max(top, 0.f))), toY = int(std::floor(std::min(bottom, Down - 1.f)));
        for (int row = fromY; row <= toY; row++)
            for (int column = fromX; column <= toX; column++)
                for (u32 k = 2; k < polygon.NumVertices; k++)
                {
                    float second, third;
                    if (!isInside(column - x[0], row - y[0], x[k - 1] - x[0], y[k - 1] - y[0], x[k] - x[0], y[k] - y[0], second, third)) continue;
                    const float found = here[0] + (here[k - 1] - here[0]) * second + (here[k] - here[0]) * third;
                    const int at = row * Across + column;
                    if (found > near[at]) near[at] = found, seen[at] = i;
                    break;
                }
    }

    struct Distance { float Away, Weight; } distances[Count];
    int all = 0;
    float rest = 0;
    for (int at = 0; at < Count; at++)
    {
        All[at] = {};
        if (near[at] <= 0) continue;
        const float away = 1 / near[at];
        const Polygon& polygon = *polygons[seen[at]];
        const Place start = placeOf(*polygon.Vertices[0], lens, width, height);
        Place faces {};
        for (u32 k = 2; k < polygon.NumVertices; k++)
            faces = faces + cross(placeOf(*polygon.Vertices[k - 1], lens, width, height) - start, placeOf(*polygon.Vertices[k], lens, width, height) - start);
        const Place here = Place {((at % Across + .5f) / Across * 2 - 1) * lens[0], ((at / Across + .5f) / Down * 2 - 1) * lens[1], 1} * away;
        faces = unit(faces);
        if (dot(faces, here) > 0) faces = faces * -1;
        write(All[at].Place, here);
        write(All[at].Faces, faces);

        // The ground faces up in the picture. A sky or a wall does not, so it only counts where there is no ground.
        distances[all] = {away, .03f + std::clamp(-faces.Y * 3 - .3f, 0.f, 1.f)};
        rest += distances[all++].Weight;
    }
    if (!all) return;
    std::sort(distances, distances + all, [](const Distance& a, const Distance& b) { return a.Away < b.Away; });
    float now = 0;
    for (int i = 0; i < all && rest > 0; i++) now = distances[i].Away * Reach, rest -= distances[i].Weight * 2;
    // It moves slowly, so that no shadow far away comes and goes. Another scene can have another size.
    End = now > End * 2 || now < End / 2 ? now : End + (now - End) * .1f;
}

}

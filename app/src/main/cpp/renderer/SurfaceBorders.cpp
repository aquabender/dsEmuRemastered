#include "SurfaceBorders.h"

#include <algorithm>
#include <cstdlib>

#include "GPU3D.h"

namespace Twinleaf
{

namespace
{
constexpr int Texel = 16;
/// Games do not always place two pieces of one surface exactly. Many also end a texture a bit before its border, so
/// that the DS never shows the next texel, and more so the more often it repeats. So the same corner may differ by a
/// quarter of a pixel and by one texel.
constexpr int NearPixels = 4;
constexpr int NearTexels = Texel;
/// Corners are looked up by their place, in squares of two pixels.
constexpr int SquareShift = 5;
/// Where more corners than this lie on one spot, nobody can see how one of the surfaces ends.
constexpr int MostCorners = 64;

u64 Mix(u64 value)
{
    value = (value ^ value >> 32) * 0xD6E8FEB86659FD93ull;
    return value ^ value >> 32;
}

u64 Place(u64 texture, int x, int y)
{
    return Mix(Mix(u64(u32(x)) << 32 | u32(y)) + texture);
}

/// How a texture goes on at its own edges.
struct Axis
{
    int Size;
    bool Repeats, Mirrors;

    Axis(u32 param, int axis)
        : Size(Texel * 8 << (param >> (20 + 3 * axis) & 7)), Repeats(param >> (16 + axis) & 1), Mirrors(param >> (18 + axis) & 1)
    {
    }

    /// Whether two coordinates show nearly the same place of the texture.
    bool Near(int a, int b) const
    {
        int apart = std::abs(a - b);
        if (Repeats)
        {
            const int period = Size << Mirrors;
            apart &= period - 1;
            apart = std::min(apart, period - apart);
        }
        return apart <= NearTexels;
    }
};

bool Near(const melonDS::Vertex& a, const melonDS::Vertex& b, const Axis* axes)
{
    return std::abs(a.HiresPosition[0] - b.HiresPosition[0]) <= NearPixels && std::abs(a.HiresPosition[1] - b.HiresPosition[1]) <= NearPixels
        && axes[0].Near(a.TexCoords[0], b.TexCoords[0]) && axes[1].Near(a.TexCoords[1], b.TexCoords[1]);
}

/// Whether the edge of the screen cut off the surface here. Then nobody sees what comes after it.
bool CutOff(const melonDS::Vertex& a, const melonDS::Vertex& b)
{
    if (!a.Clipped || !b.Clipped) return false;
    for (int axis = 0; axis < 2; axis++)
    {
        const int at = a.HiresPosition[axis];
        if (at == b.HiresPosition[axis] && (at == 0 || at == (axis ? 192 : 256) * 16)) return true;
    }
    return false;
}
}

void SurfaceBorders::Clear()
{
    Surfaces.clear();
    Sorted = false;
    Next = 0;
}

void SurfaceBorders::Add(int number, const melonDS::Polygon& polygon)
{
    if (polygon.Type == 1) return;
    Surface surface {number, &polygon, u64(polygon.TexPalette) << 32 | (polygon.TexParam & 0x3FFFFFFF)};
    for (int axis = 0; axis < 2; axis++)
    {
        s16 low = 0x7FFF, high = -0x8000;
        for (u32 i = 0; i < polygon.NumVertices; i++)
        {
            low = std::min(low, polygon.Vertices[i]->TexCoords[axis]);
            high = std::max(high, polygon.Vertices[i]->TexCoords[axis]);
        }
        surface.Low[axis] = low;
        surface.High[axis] = high;
    }
    Surfaces.push_back(surface);
}

void SurfaceBorders::Sort()
{
    Sorted = true;
    Corners.clear();
    size_t room = 64;
    while (room < Surfaces.size() * 4) room *= 2;
    Places.assign(room, -1);
    for (size_t i = 0; i < Surfaces.size(); i++)
    {
        const melonDS::Polygon& polygon = *Surfaces[i].Polygon;
        for (u32 which = 0; which < polygon.NumVertices; which++)
        {
            const melonDS::Vertex& corner = *polygon.Vertices[which];
            const u64 place = Place(Surfaces[i].Texture, corner.HiresPosition[0] >> SquareShift, corner.HiresPosition[1] >> SquareShift);
            int& first = Places[place & (room - 1)];
            Corners.push_back({int(i), which, first});
            first = int(Corners.size()) - 1;
        }
    }
}

bool SurfaceBorders::GoesOn(int number, u32 corner, bool edge, int axis, bool low) const
{
    const Surface& surface = Surfaces[number];
    const melonDS::Polygon& polygon = *surface.Polygon;
    const melonDS::Vertex& a = *polygon.Vertices[corner];
    const melonDS::Vertex& b = *polygon.Vertices[(corner + 1) % polygon.NumVertices];
    const Axis axes[2] {{polygon.TexParam, 0}, {polygon.TexParam, 1}};
    const auto beyond = [&](const Surface& other, const melonDS::Vertex& at) {
        return low ? other.Low[axis] < at.TexCoords[axis] : other.High[axis] > at.TexCoords[axis];
    };

    // The same corner can lie in the next square.
    const int x = a.HiresPosition[0], y = a.HiresPosition[1];
    int looked = 0;
    for (int row = (y - NearPixels) >> SquareShift; row <= (y + NearPixels) >> SquareShift; row++)
    {
        for (int column = (x - NearPixels) >> SquareShift; column <= (x + NearPixels) >> SquareShift; column++)
        {
            for (int i = Places[Place(surface.Texture, column, row) & (Places.size() - 1)]; i >= 0; i = Corners[i].Next)
            {
                if (++looked > MostCorners) return true;
                const Surface& other = Surfaces[Corners[i].Of];
                if (Corners[i].Of == number || other.Texture != surface.Texture) continue;
                const melonDS::Vertex* const* corners = other.Polygon->Vertices;
                const u32 which = Corners[i].Which, count = other.Polygon->NumVertices;
                if (!beyond(other, *corners[which]) || !Near(a, *corners[which], axes)) continue;
                if (!edge) return true;
                for (const u32 end : {(which + 1) % count, (which + count - 1) % count})
                {
                    if (beyond(other, *corners[end]) && Near(b, *corners[end], axes)) return true;
                }
            }
        }
    }
    return false;
}

TextureLimits SurfaceBorders::Find(int number)
{
    if (!Sorted) Sort();
    TextureLimits limits = Everything;
    // They come in the order in which they were added.
    while (Next < Surfaces.size() && Surfaces[Next].Number < number) Next++;
    if (Next >= Surfaces.size() || Surfaces[Next].Number != number) return limits;

    const Surface& surface = Surfaces[Next];
    const melonDS::Polygon& polygon = *surface.Polygon;
    const u32 count = polygon.NumVertices;
    for (int axis = 0; axis < 2; axis++)
    {
        if (surface.Low[axis] == surface.High[axis])
        {
            // The DS stretches one texel over all of the surface. A filter would show a mix here, because most games
            // take the border between two texels for this.
            limits[axis] = limits[2 + axis] = s16((surface.Low[axis] & ~(Texel - 1)) + Texel / 2);
            continue;
        }
        const Axis own(polygon.TexParam, axis);
        for (const bool low : {true, false})
        {
            // Up to the middle of its last texel, a filter shows something of the next one. A corner may also lie a
            // sixteenth behind the border by mistake.
            const int at = low ? surface.Low[axis] : surface.High[axis];
            const int border = low ? (at + 1) & ~(Texel - 1) : (at + Texel - 2) & ~(Texel - 1);
            if (std::abs(at - border) >= Texel / 2) continue;
            // At its own edge, a texture that does not repeat goes on with the same texel. So does a mirrored one.
            if (!(border & (own.Size - 1)) && (!own.Repeats || own.Mirrors)) continue;

            bool goesOn = false;
            for (u32 i = 0; i < count && !goesOn; i++)
            {
                const melonDS::Vertex& corner = *polygon.Vertices[i];
                const melonDS::Vertex& next = *polygon.Vertices[(i + 1) % count];
                if (corner.TexCoords[axis] != at) continue;
                if (next.TexCoords[axis] == at)
                    goesOn = CutOff(corner, next) || GoesOn(int(Next), i, true, axis, low);
                else if (polygon.Vertices[(i + count - 1) % count]->TexCoords[axis] != at)
                    goesOn = corner.Clipped || GoesOn(int(Next), i, false, axis, low);
            }
            // From the middle of the last texel on, nothing of the next one can be seen.
            if (!goesOn) limits[low ? axis : 2 + axis] = s16(low ? border + Texel / 2 : border - Texel / 2);
        }
        // A surface that shows no more than the border itself.
        if (limits[axis] > limits[2 + axis]) limits[axis] = Everything[axis], limits[2 + axis] = Everything[2 + axis];
    }
    return limits;
}

}

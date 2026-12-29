// Several pictures often lie side by side in one texture. A filter also mixes colors where two of them meet, so a
// surface with one picture would end with a thin line of the next one. This finds out where a surface ends together
// with its picture, so that the renderer can stay inside of it.
#pragma once

#include <array>
#include <vector>

#include "types.h"

namespace melonDS { struct Polygon; }

namespace Twinleaf
{

using melonDS::s16;
using melonDS::u32;
using melonDS::u64;

/// The lowest and the highest texture coordinates that show only the picture of a surface: left, top, right and
/// bottom, in sixteenths of a texel like those of the DS.
using TextureLimits = std::array<s16, 4>;

class SurfaceBorders
{
public:
    static constexpr TextureLimits Everything {-0x8000, -0x8000, 0x7FFF, 0x7FFF};

    void Clear();
    /// All polygons of one frame that use filtered pictures. The number is theirs in the list of the renderer. They
    /// have to stay as they are until the last Find.
    void Add(int number, const melonDS::Polygon& polygon);
    /// Only when all of them are there, because another polygon can continue the picture. In the same order.
    TextureLimits Find(int number);

private:
    struct Surface
    {
        int Number;
        const melonDS::Polygon* Polygon;
        u64 Texture;
        /// The outermost texture coordinates of all corners.
        s16 Low[2], High[2];
    };

    struct Corner
    {
        int Of;
        u32 Which;
        /// The next corner in the same place, or -1.
        int Next;
    };

    void Sort();
    /// Whether another surface shows what lies beyond the outermost coordinate of one corner, or of the edge from
    /// this corner to the next.
    bool GoesOn(int surface, u32 corner, bool edge, int axis, bool low) const;

    std::vector<Surface> Surfaces;
    std::vector<Corner> Corners;
    /// The first corner of each place.
    std::vector<int> Places;
    bool Sorted = false;
    /// The surface that Find is asked about next.
    size_t Next = 0;
};

}

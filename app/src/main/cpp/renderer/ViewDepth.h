// Finds out how the depth of a frame turns into distance. No game says that, but its surfaces show it.

#pragma once

#include <optional>

#include "types.h"

namespace melonDS
{
struct Polygon;
}

namespace Twinleaf
{

struct ViewDepth
{
    /// With a W buffer the depth is the distance itself. With a Z buffer, 1 / distance = Start + Slope * depth.
    bool Straight = false;
    float Start = 0, Slope = 0;

    /// The distance for a depth from 0 to 1. One unit is 1.0 in the numbers of the game.
    float Distance(float depth) const;

    /// Looks for it in all surfaces of a frame. Empty if nothing there is drawn with perspective.
    static std::optional<ViewDepth> Find(const melonDS::Polygon* const* polygons, int count);

    /// Whether a polygon has no place in the space of the others, such as the numbers of a score.
    static bool IsFlat(const melonDS::Polygon& polygon);
};

}

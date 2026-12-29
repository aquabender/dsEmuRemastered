// What the player sees at a few places, spread evenly over the picture.

#pragma once

#include "ViewDepth.h"

namespace Twinleaf
{

class ViewSamples
{
public:
    static constexpr int Across = 16, Down = 12, Count = Across * Down;

    struct Sample
    {
        /// Where the surface is, seen by the player: right, down and away. If there is none, away is 0.
        float Place[3];
        /// Which way it faces, on the side that the player sees. The length is 1.
        float Faces[3];
    };
    Sample All[Count] {};

    /// The light ends at this distance, a few times as far away as most of the ground. What lies behind it is small, or
    /// it is the sky.
    float End = 0;

    /// Runs for every frame. The lens is half of the view at a distance of 1, to the side and down, and the size of the
    /// picture is in pixels of the DS.
    void Find(const melonDS::Polygon* const* polygons, int count, const float (&lens)[2], int width, int height);
};

}

// Puts a sun over a frame and looks at the frame from there. The DS has no sun, and only a few games say where theirs is.

#pragma once

#include "ViewDepth.h"

namespace Twinleaf
{

class SunView
{
public:
    /// Where the sun stands, seen by the player: right, down and away. The length is 1.
    float Sun[3] {};
    /// These lines turn a place in front of the player (right, down, away, 1) into one seen from the sun: across its
    /// picture, along it, and away from the sun. All three go from -1 to 1 where shadows are possible.
    float Lines[3][4] {};

    /// Looks for the ground of a frame, and keeps the sun at the same height over it. The picture of the frame has this
    /// many pixels of the DS on both axes, and the lens is half of the view at a distance of 1. False if there is no
    /// ground. It remembers the frame before, so that nothing jumps between two slopes.
    bool Find(const melonDS::Polygon* const* polygons, int count, int width, int height, const float (&lens)[2]);

    /// Starts over, as for another game.
    void Forget() { Known = false; }

private:
    float Up[3] {};
    bool Known = false;
};

}

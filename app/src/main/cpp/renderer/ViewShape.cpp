#include "Widescreen.h"

#include <cmath>
#include <cstring>

namespace Twinleaf
{
namespace
{
float length(float x, float y, float z) { return std::sqrt(x * x + y * y + z * z); }
}

void ViewShape::Want(float shape)
{
    Wanted = shape;
    Vote = Measure();
}

int ViewShape::Measure() const
{
    // The columns still have the lengths of a plain projection if the game multiplied its camera
    // into the matrix, because turning and moving a camera does not change them.
    const int32_t* m = Projection;
    const float x = length(m[0], m[4], m[8]), y = length(m[1], m[5], m[9]);
    if (x == 0 || Width == 0) return 0;

    // How much wider than its viewport the view is. DS pixels are square.
    const float stretch = y * Height / (x * Width);
    const float middle = (1 + Wanted) / 2;
    if (stretch >= middle && stretch < Wanted * 1.25f) return 1;
    // Flat layers without perspective are always drawn for 4:3, so they say nothing about the world.
    const bool perspective = m[3] || m[7] || m[11];
    return perspective && stretch > .8f && stretch < middle ? -1 : 0;
}

void ViewShape::Polygon(const int32_t* projection, uint32_t viewportWidth, uint32_t viewportHeight)
{
    if (viewportWidth != Width || viewportHeight != Height || memcmp(projection, Projection, sizeof(Projection)) != 0)
    {
        memcpy(Projection, projection, sizeof(Projection));
        Width = viewportWidth;
        Height = viewportHeight;
        Vote = Measure();
    }
    Building += Vote;
}

float ViewShape::Picture(bool visible, bool finished)
{
    const int votes = visible ? Shown : 0;
    if (votes != 0)
    {
        Shape = votes > 0 ? Wanted : 1;
        Quiet = 0;
    }
    // Games that show 3D on both LCDs draw each one every other frame. Do not flicker with them.
    else if (++Quiet >= 4) Shape = 1;

    if (finished)
    {
        Shown = Building;
        Building = 0;
    }
    return Shape;
}
}

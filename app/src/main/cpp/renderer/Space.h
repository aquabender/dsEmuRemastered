// Places and directions in front of the player: right, down and away.

#pragma once

#include <algorithm>
#include <cmath>

#include "GPU3D.h"
#include "ViewDepth.h"

namespace Twinleaf
{

struct Place { float X, Y, Z; };

inline Place operator-(const Place& a, const Place& b) { return {a.X - b.X, a.Y - b.Y, a.Z - b.Z}; }
inline Place operator+(const Place& a, const Place& b) { return {a.X + b.X, a.Y + b.Y, a.Z + b.Z}; }
inline Place operator*(const Place& a, float by) { return {a.X * by, a.Y * by, a.Z * by}; }
inline float dot(const Place& a, const Place& b) { return a.X * b.X + a.Y * b.Y + a.Z * b.Z; }
inline Place cross(const Place& a, const Place& b) { return {a.Y * b.Z - a.Z * b.Y, a.Z * b.X - a.X * b.Z, a.X * b.Y - a.Y * b.X}; }
inline Place unit(const Place& a) { return a * (1 / std::sqrt(std::max(dot(a, a), 1e-20f))); }
inline Place read(const float (&a)[3]) { return {a[0], a[1], a[2]}; }
inline void write(float (&to)[3], const Place& a) { to[0] = a.X, to[1] = a.Y, to[2] = a.Z; }

/// Whether a polygon belongs to the 3D world and hides what is behind it.
inline bool isSolid(const melonDS::Polygon& polygon)
{
    return !polygon.Degenerate && !polygon.Translucent && !polygon.IsShadowMask && polygon.NumVertices >= 3 && !ViewDepth::IsFlat(polygon);
}

/// Where a corner is. The lens is half of the view at a distance of 1, to the side and down, and the size of the picture
/// is in pixels of the DS.
inline Place placeOf(const melonDS::Vertex& corner, const float (&lens)[2], int width, int height)
{
    const float away = corner.Position[3] / 4096.f;
    return {(corner.HiresPosition[0] / (8.f * width) - 1) * lens[0] * away, (corner.HiresPosition[1] / (8.f * height) - 1) * lens[1] * away, away};
}

/// How much of the second and third corner of a triangle is in a point, if that lies inside. The point and these two
/// corners are measured from the first one.
inline bool isInside(float x, float y, float x1, float y1, float x2, float y2, float& second, float& third)
{
    const float area = x1 * y2 - y1 * x2;
    if (area == 0) return false;
    second = (x * y2 - y * x2) / area;
    third = (x1 * y - y1 * x) / area;
    return second >= 0 && third >= 0 && second + third <= 1;
}

}

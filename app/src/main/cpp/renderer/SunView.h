// Puts a sun over a frame and looks at the frame from there. The DS has no sun, and only a few games say where theirs is.
// When the camera of a game turns, the sun stays where it is in the world.

#pragma once

#include "ViewDepth.h"
#include "ViewSamples.h"

namespace melonDS
{
struct Vertex;
}

namespace Twinleaf
{

class SunView
{
public:
    /// The picture from the sun has this many texels on both axes.
    static constexpr int Texels = 2048;

    /// Where the sun stands, seen by the player: right, down and away. The length is 1.
    float Sun[3] {};
    /// These lines turn a place in front of the player (right, down, away, 1) into one seen from the sun: across its
    /// picture, along it, and away from the sun. All three go from -1 to 1 where shadows are possible.
    float Lines[3][4] {};
    /// There are no shadows beyond this distance.
    float End = 0;
    /// Half of the view at a distance of 1, to the side and down.
    float Lens[2] {};
    /// How much of the shadows there is at the moment, from 0 to 1. Without sun in the picture, there are none.
    float Strength = 1;

    /// One corner of a surface that throws a shadow: where it is in front of the player, its place in the texture, and
    /// what the shaders of the core want to know about the surface.
    struct Corner
    {
        float Place[3];
        melonDS::s16 Texture[2];
        melonDS::u32 Attributes[3];
    };
    /// More surfaces than this throw no shadow. A frame of the DS itself has room for 2048.
    static constexpr int MostSurfaces = 8192;

    /// Runs for every surface that a game sends, before the DS leaves out or cuts what the player does not see. A tree
    /// beside the picture still throws its shadow into it.
    static void OnSurface(const melonDS::Vertex* corners, int count, melonDS::u32 attributes, melonDS::u32 texture,
        melonDS::u32 palette, const melonDS::u32 (&viewport)[6]);
    /// Runs when a game has sent a whole frame, which is the one to draw from now on.
    static void OnFrame();
    /// Whether the surfaces of the next frames are needed.
    static void Watch(bool on);
    /// Whether all surfaces of the frame are known. This takes up to two frames.
    static bool Knows();

    /// Runs for every polygon that a game sends, with its number in the memory of the DS and the matrix of its corners.
    static void OnPolygon(int number, const melonDS::s32 (&matrix)[16]);

    /// Looks for the ground of a frame, and keeps the sun at the same height over it. The picture of the frame has this
    /// many pixels of the DS on both axes. False if there is no ground. The first polygon in the memory gives all others
    /// their numbers. The samples are new afterwards, with the lens of the frame.
    bool Find(const melonDS::Polygon* const* polygons, int count, const melonDS::Polygon* memory, ViewSamples& samples, int width, int height);

    /// Everything that throws a shadow into the picture, with four corners for each surface. Runs after Find, whose
    /// lines get room for what stands between the sun and the picture. Returns how many surfaces there are.
    int Throw(const ViewDepth& depth, Corner* corners);

    /// Starts over, as for another game.
    void Forget() { *this = {}; }

private:
    static constexpr int Kinds = 12;
    /// Where the three axes of a thing point, seen by the player, how much of the picture it fills, and the smallest
    /// step of its numbers.
    struct Turn
    {
        float Axis[3][3];
        float Weight, Step;
    };

    float FindTurn(const Turn* turns, int count, float (&turn)[3][3]) const;

    Turn Last[Kinds] {};
    int LastCount = 0;
    /// The lens of the picture that a DS shows. Before a game says it, this is a usual one.
    float Narrow[2] {0.4f * 4 / 3, 0.4f};
    float Up[3] {}, Ahead[3] {}, Size[3] {};
    /// Which way the ground faces on the whole. Then how far it turned together with the things on it, and how far
    /// those turned.
    float Ground[3] {}, Together = 0, Apart = 0;
    bool Known = false, Moves = false;
    /// What the player sees of the ground and of other surfaces that face the sun, seen from there.
    float Spots[ViewSamples::Count][3] {};
    int SpotCount = 0;
    /// Whether this is the first frame of a scene, and whether the sun shines through walls that it only sees from the
    /// outside.
    bool Fresh = true, Passes = false;
};

}

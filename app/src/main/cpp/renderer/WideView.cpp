#include "WideView.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <unordered_map>

#include "GPU3D_OpenGL.h"

namespace Twinleaf::WideView
{
using namespace melonDS;

namespace
{
// The app's request, picked up at the next vblank.
std::atomic_bool Wanted{false}, Replaced{false};
std::atomic<State> Current{Classic};

// Everything else belongs to the emulation thread.
bool Active = false; // the corners in the DS's memory have the wide format
bool Broken = false;

struct Picture
{
    int Polygons = 0, Corners = 0;         // on the LCD
    int SidePolygons = 0, SideCorners = 0; // only beside it
    u64 Bands = 0;                         // of the 3D world
};
Picture Building; // what the game sends now
Picture Finished; // what the renderer draws next

// The DS has memory for this many. What is beside the LCD may only use what the LCD leaves over.
constexpr int MaxPolygons = 2048, MaxCorners = 6144;
int UsedPolygons = 0, UsedCorners = 0;

struct
{
    WideGeometry::Kind Kind = WideGeometry::Kind::Overlay;
    bool Beside = false;
} Submitted; // the polygon that the game sends right now

bool TextureIsWide = false; // the picture that the renderer has drawn
int TextureBands = 0;
FrameInfo Info;
int ShownSides = 0; // as in SidesOf
constexpr int Settled = 30;
int Hidden = Settled; // frames since the last one with sides

std::mutex FrameLock;
std::unordered_map<const void*, int> Frames;

bool isWide() { return Submitted.Kind != WideGeometry::Kind::Overlay; }
}

void Reset()
{
    Wanted = Replaced = false;
    Current = Classic;
    Active = Broken = false;
    Building = Finished = {};
    UsedPolygons = UsedCorners = 0;
    Submitted = {};
    TextureIsWide = false;
    TextureBands = 0;
    Info = {};
    ShownSides = 0;
    Hidden = Settled;
    std::lock_guard<std::mutex> lock(FrameLock);
    Frames.clear();
}

void Set(bool on) { Wanted = on; }

State Status() { return Wanted ? Current.load() : Off; }

void MemoryReplaced() { Replaced = true; }

int SidesOf(const void* frame)
{
    std::lock_guard<std::mutex> lock(FrameLock);
    const auto found = Frames.find(frame);
    return found == Frames.end() ? 0 : found->second;
}

int OnFrameStart(int width)
{
    Info = {TextureIsWide, TextureBands, false};
    ShownSides = Info.Wide ? 1 : 0;
    return Info.Wide ? width * WideGeometry::Width / WideGeometry::Lcd : width;
}

void OnFrame(const void* frame)
{
    if (ShownSides > 1) Hidden = 0;
    else Hidden++;
    if (Current != NeedsOpenGl) Current = Hidden < Settled ? Wide : Classic;

    std::lock_guard<std::mutex> lock(FrameLock);
    Frames[frame] = ShownSides;
}

void OnVBlank(GPU3D& gpu, bool finished)
{
    if (!Wanted && !Active && !Replaced) return;

    if (finished)
    {
        // Games that draw both LCDs send two kinds of pictures in turn, so remember the larger one.
        UsedPolygons = std::max(Building.Polygons, UsedPolygons * 15 / 16);
        UsedCorners = std::max(Building.Corners, UsedCorners * 15 / 16);
        Finished = Building;
        Building = {};
    }

    const bool possible = !Broken && dynamic_cast<const GLRenderer*>(&gpu.GetCurrentRenderer());
    if (!possible) Current = NeedsOpenGl;
    else if (Current == NeedsOpenGl) Current = Classic;

    const bool active = Wanted && possible;
    const bool replaced = Replaced.exchange(false);
    if (active != Active || replaced)
        WideGeometry::Convert(gpu.VertexRAM, int(std::size(gpu.VertexRAM)), active);
    Active = active;
}

void OnCorners(Vertex* corners, int count, int& first, const s32* clipMatrix, const u32* viewport)
{
    if (!Active) return;
    Submitted = {};
    if (!WideGeometry::IsFull(viewport)) return;
    u32 moved;
    Submitted.Kind = WideGeometry::Prepare(corners, count, clipMatrix, moved);
    if (moved & 3) first = 0;
}

Cut::Cut(Vertex* corners, const int& count, bool polygon, const u32* viewport) :
    Corners(Active && (polygon ? isWide() : WideGeometry::IsFull(viewport)) ? corners : nullptr), Count(count)
{
    if (Corners) WideGeometry::Squeeze(Corners, Count);
}

Cut::~Cut()
{
    if (Corners) WideGeometry::Unsqueeze(Corners, Count);
}

bool Keep(const Vertex* corners, int count, int first)
{
    if (!Active || !isWide()) return true;
    bool left = true, right = true;
    for (int i = 0; i < count; i++)
    {
        left = left && corners[i].Position[0] < -corners[i].Position[3];
        right = right && corners[i].Position[0] > corners[i].Position[3];
    }
    Submitted.Beside = left || right;
    return !Submitted.Beside ||
        (Building.SidePolygons < MaxPolygons - 64 - UsedPolygons &&
         Building.SideCorners + count - first < MaxCorners - 256 - UsedCorners);
}

void Place(Vertex& corner, const u32* viewport)
{
    if (Active) WideGeometry::Place(corner, viewport);
}

bool OnPolygon(const Vertex* corners, int count, int first)
{
    if (!Active) return false;
    if (Submitted.Kind == WideGeometry::Kind::World) Building.Bands |= WideGeometry::Bands(corners, count);
    if (!Submitted.Beside)
    {
        Building.Polygons++;
        Building.Corners += count - first;
        return false;
    }
    Building.SidePolygons++;
    Building.SideCorners += count - first;
    return true;
}

int DrawnSide() { return Active ? WideGeometry::Side : 0; }

void OnDraw()
{
    TextureIsWide = Active;
    TextureBands = Active ? __builtin_popcountll(Finished.Bands) : 0;
}

void OnRendererGone()
{
    TextureIsWide = false;
    TextureBands = 0;
}

void OnCapture() { Info.Captured = true; }

const FrameInfo& Frame() { return Info; }

void OnSides(bool upper, bool lower) { ShownSides = 1 | (upper ? 2 : 0) | (lower ? 4 : 0); }

void GiveUp() { Broken = true; }
}

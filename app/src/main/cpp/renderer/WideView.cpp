#include "WideView.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <bitset>
#include <mutex>
#include <unordered_map>

#include "GPU.h"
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

// The DS has memory for this many. What is beside the LCD may only use what the LCD leaves over.
constexpr int MaxPolygons = 2048, MaxCorners = 6144;
int UsedPolygons = 0, UsedCorners = 0;

/// A flat picture with a texture that is as wide as the LCD. There is nothing more to see of it
/// beside the LCD, so what happens there depends on the rest of the scene.
struct Flat
{
    int Polygon = 0;
    WideGeometry::Reach Reach;
    bool Solid = false; // at its edges
    u32 MirrorFlags = 0;
};

struct Picture
{
    int Polygons = 0, Corners = 0;         // on the LCD
    int SidePolygons = 0, SideCorners = 0; // only beside it
    u64 Bands = 0;                         // of the 3D world
    std::bitset<MaxPolygons> World;        // the polygons with a part in these
    std::array<Flat, 16> Flats;
    int FlatCount = 0;
    std::array<WideGeometry::Reach, 192> Reach; // for each line
};
Picture Building; // what the game sends now
Picture Finished; // what the renderer draws next

struct
{
    WideGeometry::Kind Kind = WideGeometry::Kind::Overlay;
    bool Beside = false, HasFlat = false;
    Twinleaf::WideView::Flat Flat;
} Submitted; // the polygon that the game sends right now

bool TextureIsWide = false; // the picture that the renderer has drawn
int TextureBands = 0;
std::array<WideGeometry::Reach, 192> TextureReach;
FrameInfo Info;
int ShownSides = 0; // as in SidesOf
constexpr int Settled = 30;
int Hidden = Settled; // frames since the last one with sides

std::mutex FrameLock;
std::unordered_map<const void*, int> Frames;

bool isWide() { return Submitted.Kind != WideGeometry::Kind::Overlay; }

/// Whether nothing shines through a texture at this place, in sixteenths of a texel.
bool isSolid(const GPU& memory, u32 texture, int s, int t)
{
    const auto texel = [&](int at, int axis)
    {
        const int size = 8 << (texture >> (20 + 3 * axis) & 7);
        at >>= 4;
        if (!(texture >> (16 + axis) & 1)) return std::clamp(at, 0, size - 1);
        const bool back = (texture >> (18 + axis) & 1) && (at & size);
        return back ? size - 1 - (at & (size - 1)) : at & (size - 1);
    };
    const u32 x = texel(s, 0), y = texel(t, 1), width = 8 << (texture >> 20 & 7), start = (texture & 0xFFFF) << 3;
    const u32 at = y * width + x;
    const auto bits = [&](int count) { return memory.ReadVRAM_Texture<u8>(start + at * count / 8) >> (at * count % 8) & ((1 << count) - 1); };
    const bool holes = texture >> 29 & 1; // the first color of a palette is a hole
    switch (texture >> 26 & 7)
    {
    case 1: return bits(8) >> 5 == 7;
    case 2: return !holes || bits(2) != 0;
    case 3: return !holes || bits(4) != 0;
    case 4: return !holes || bits(8) != 0;
    case 5:
    {
        const u32 block = start + (y & ~3) * (width >> 2) + (x & ~3);
        const int value = memory.ReadVRAM_Texture<u8>(block + (y & 3)) >> (x & 3) * 2 & 3;
        const u16 palette = memory.ReadVRAM_Texture<u16>(0x20000 + ((block & 0x1FFFC) >> 1) + (block >= 0x40000 ? 0x10000 : 0));
        return value != 3 || palette >> 15;
    }
    case 6: return bits(8) >> 3 == 31;
    case 7: return memory.ReadVRAM_Texture<u16>(start + at * 2) >> 15;
    default: return true;
    }
}

/// Which parts of the sides show something of the world that this polygon hides on the LCD.
u64 hiddenBy(const GPU3D& gpu, const Polygon& front)
{
    const s32 depth = *std::max_element(front.FinalZ, front.FinalZ + front.NumVertices);
    u64 bands = 0;
    for (u32 i = 0; i < gpu.NumPolygons; i++)
    {
        const Polygon& polygon = gpu.CurPolygonRAM[i];
        if (!Building.World[i] || *std::min_element(polygon.FinalZ, polygon.FinalZ + polygon.NumVertices) <= depth) continue;
        Vertex corners[10];
        for (u32 j = 0; j < polygon.NumVertices; j++) corners[j] = *polygon.Vertices[j];
        bands |= WideGeometry::Bands(corners, int(polygon.NumVertices));
    }
    return bands;
}

/// A picture in front of the world, like a page of a story, ends the view at its own edges. One
/// behind the world is a sky and goes on like in a mirror.
void placeFlats(const GPU3D& gpu)
{
    for (int i = 0; i < Building.FlatCount; i++)
    {
        const Flat& flat = Building.Flats[i];
        Polygon& polygon = gpu.CurPolygonRAM[flat.Polygon];
        constexpr int Enough = 4;
        if (!flat.Solid || __builtin_popcountll(hiddenBy(gpu, polygon)) < Enough)
        {
            polygon.TexParam |= flat.MirrorFlags;
            continue;
        }
        for (int y = std::max<int>(polygon.YTop, 0); y < std::min<int>(polygon.YBottom, 192); y++)
        {
            WideGeometry::Reach& reach = Building.Reach[y];
            reach = {std::min(reach.Left, flat.Reach.Left), std::min(reach.Right, flat.Reach.Right)};
        }
    }
}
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
    TextureReach = {};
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
    Info = {TextureIsWide, TextureBands, TextureReach.data(), false};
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
        if (Active) placeFlats(gpu);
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

void OnCorners(const GPU3D& gpu, const GPU& memory, Vertex* corners, int count, int& first)
{
    if (!Active) return;
    Submitted = {};
    if (!WideGeometry::IsFull(gpu.Viewport)) return;
    const bool perspective = WideGeometry::HasPerspective(gpu.ProjMatrix) || WideGeometry::HasPerspective(gpu.ClipMatrix);
    const u32 texture = gpu.TexParam;
    Vertex before[4];
    std::copy(corners, corners + count, before);
    u32 moved;
    Submitted.Kind = WideGeometry::Prepare(corners, count, perspective, texture, moved);
    if (moved & 3) first = 0;
    if (Submitted.Kind != WideGeometry::Kind::Backdrop || !WideGeometry::HasTexture(texture) || !moved) return;

    Submitted.HasFlat = true;
    Submitted.Flat.Reach = WideGeometry::GetReach(before, count);
    Submitted.Flat.MirrorFlags = WideGeometry::MirrorFlags(before, count, texture);
    Submitted.Flat.Solid = (gpu.CurPolygonAttr >> 16 & 31) == 31 &&
        WideGeometry::HasSolidEdges(before, count, [&](int s, int t) { return isSolid(memory, texture, s, t); });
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

bool OnPolygon(int index, const Vertex* corners, int count, int first)
{
    if (!Active) return false;
    if (Submitted.Kind == WideGeometry::Kind::World)
    {
        const u64 bands = WideGeometry::Bands(corners, count);
        Building.Bands |= bands;
        Building.World[index] = bands != 0;
    }
    else if (Submitted.HasFlat && Building.FlatCount < int(Building.Flats.size()))
    {
        Submitted.Flat.Polygon = index;
        Building.Flats[Building.FlatCount++] = Submitted.Flat;
    }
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
    TextureReach = Finished.Reach;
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

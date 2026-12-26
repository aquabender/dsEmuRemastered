// Only for tests on this PC, never committed: writes everything a game draws in one frame to a file.
#pragma once
#include "GPU3D.h"
namespace Twinleaf::Recorder
{
using namespace melonDS;
void Polygon(const Vertex* corners, int count, const s32* projection, const s32* position, const s32* clip, const u32* viewport, u32 attr, u32 texture, u32 palette);
void Box(const u32* params, const s32* projection, const s32* position, const s32* clip, const u32* viewport);
void Frame();
void Picture(int width, int height);
void Lines(const u32* const screens[2], int which, int open, int painted, bool shown);
}

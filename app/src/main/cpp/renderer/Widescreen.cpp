#include "Widescreen.h"

#include <atomic>
#include <mutex>
#include <unordered_map>

#include "GPU.h"
#include "NDS.h"

namespace Twinleaf::Widescreen
{
namespace
{
struct MainMemory
{
    melonDS::NDS& Nds;
    uint16_t Read(uint32_t address) const { return Nds.ARM7Read16(address); }
    // The bus function also tells the JIT, in case the number is part of the code.
    void Write(uint32_t address, uint16_t value) const { Nds.ARM7Write16(address, value); }
};

// The app's request, picked up at the next vblank.
std::mutex RequestLock;
WidePatch RequestedPatch;
float RequestedShape = 1;
std::atomic_bool Requested{false}, Replaced{false};

// These belong to the emulation thread. Originals may use them while it is paused.
melonDS::NDS* Console = nullptr;
WidePatch Patch;
ViewShape View;
bool Enabled = false;
bool Used = false; // the patch was in place at some time in this session
float Shape = 1;

std::atomic<State> Current{Off};

std::mutex FrameLock;
std::unordered_map<const void*, float> Frames;
}

void Reset()
{
    RequestedPatch = Patch = {};
    RequestedShape = Shape = 1;
    Requested = Replaced = Enabled = Used = false;
    Console = nullptr;
    View = {};
    Current = Off;
    std::lock_guard<std::mutex> lock(FrameLock);
    Frames.clear();
}

void Set(WidePatch patch, float shape)
{
    std::lock_guard<std::mutex> lock(RequestLock);
    RequestedPatch = std::move(patch);
    RequestedShape = shape;
    Requested = true;
}

void MemoryReplaced() { Replaced = true; }

State Status() { return Current; }

float ShapeOf(const void* frame)
{
    std::lock_guard<std::mutex> lock(FrameLock);
    const auto found = Frames.find(frame);
    return found == Frames.end() ? 1 : found->second;
}

Originals::Originals()
{
    if (Console && Enabled) Patch.Restore(MainMemory{*Console});
}

Originals::~Originals()
{
    if (Console && Enabled) Patch.Apply(MainMemory{*Console});
}

void OnPolygon(const int32_t* projection, const uint32_t* viewport)
{
    if (Enabled || Used) View.Polygon(projection, viewport[4], viewport[5]);
}

void OnVBlank(melonDS::NDS& nds, bool finished)
{
    Console = &nds;
    const MainMemory memory{nds};
    if (Requested.exchange(false))
    {
        std::lock_guard<std::mutex> lock(RequestLock);
        if (Used) Patch.Restore(memory);
        Enabled = !RequestedPatch.Empty();
        // Turning it off keeps the patch, because a rewind can still bring its numbers back. The
        // measurement also goes on, because the game may use its wide camera until the next scene.
        if (Enabled)
        {
            Patch = std::move(RequestedPatch);
            View.Want(RequestedShape);
        }
    }
    if (Replaced.exchange(false) && Used && !Enabled) Patch.Restore(memory);
    if (!Enabled && !Used) return;

    // Engine A drives the upper LCD and shows the 3D layer, directly or through a capture.
    const uint32_t display = nds.GPU.GPU2D_A.DispCnt;
    const bool visible = (nds.PowerControl9 & 0x8000) && (display & 0x188) == 0x108 && (display & 0x30000);
    Shape = View.Picture(visible, finished);

    const bool applied = Enabled && Patch.Apply(memory);
    Used |= applied;
    Current = !Enabled ? Off : Shape > 1 ? Wide : applied ? Classic : Waiting;
}

void OnFrame(const void* frame)
{
    std::lock_guard<std::mutex> lock(FrameLock);
    Frames[frame] = Shape;
}
}

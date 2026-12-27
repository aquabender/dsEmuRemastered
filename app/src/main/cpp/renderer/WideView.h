// A wider 3D view for games without a widescreen patch.
//
// The game draws as always. Its 3D world is cut further out than on a DS, see WideGeometry.h, and the
// renderer makes a picture that is 43 DS pixels wider on each side. The 2D layers stay on the LCD.
// SideCompositor.h fills the space beside it, on whichever LCD shows the 3D world.
#pragma once

#include <cstdint>

#include "WideGeometry.h"

namespace Twinleaf::WideView
{
enum State { Off, NeedsOpenGl, Classic, Wide };

/// App: starts a new session with the feature off. No game may be running.
void Reset();
/// App: takes effect at the next vblank.
void Set(bool on);
State Status();
/// App: the memory now comes from a saved state, which may have been made with the other view.
void MemoryReplaced();

/// Display: bit 0 is set if a finished frame has space beside the LCDs, bit 1 if the upper LCD
/// uses it and bit 2 if the lower one does.
int SidesOf(const void* frame);

// Everything below is called from the core on the emulation thread. See app/CMakeLists.txt.

/// Starts a frame for an output of this width and returns the width it needs.
int OnFrameStart(int width);
void OnFrame(const void* frame);

void OnVBlank(melonDS::GPU3D& gpu, bool finished);

/// Looks at a new polygon. Sets first to 0 if its first two corners can no longer be shared with
/// the polygon before it.
void OnCorners(const melonDS::GPU3D& gpu, const melonDS::GPU& memory, melonDS::Vertex* corners, int count, int& first);

/// Moves the cut at the left and right border outwards while it exists.
class Cut
{
public:
    Cut(melonDS::Vertex* corners, const int& count, bool polygon, const melonDS::u32* viewport);
    ~Cut();
    Cut(const Cut&) = delete;
    Cut& operator=(const Cut&) = delete;

private:
    melonDS::Vertex* const Corners;
    const int& Count;
};

/// Returns false for a polygon beside the LCD that would take memory from the ones on it.
bool Keep(const melonDS::Vertex* corners, int count, int first);
void Place(melonDS::Vertex& corner, const melonDS::u32* viewport);
/// Returns whether the polygon lies beside the LCD, where the DS would have dropped it.
bool OnPolygon(int index, const melonDS::Vertex* corners, int count, int first);

// For the OpenGL renderer and its compositor.

/// DS pixels beside the LCD in the pictures that are drawn from now on: 0 or Side.
int DrawnSide();
/// The renderer draws the last finished picture now.
void OnDraw(const melonDS::GPU3D& gpu);
/// The renderer is gone and its picture with it.
void OnRendererGone();
/// The game keeps a copy of the picture on screen.
void OnCapture();

/// What the compositor has to know about the current frame.
struct FrameInfo
{
    bool Wide = false;     ///< the frame and the 3D picture have sides
    int Bands = 0;         ///< see WideGeometry::Bands, counted
    bool Lit = false;      ///< the 3D picture has a color other than black where the game draws nothing
    /// For each of the 192 lines, how much of the sides shows the 3D picture. The rest is black.
    const WideGeometry::Reach* Reaches = nullptr;
    bool Captured = false;
};
const FrameInfo& Frame();
/// The compositor has decided which LCDs show their sides.
void OnSides(bool upper, bool lower);
/// The compositor cannot work here. The view stays 4:3 from now on.
void GiveUp();
}

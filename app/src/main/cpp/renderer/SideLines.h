// What the 2D layers say about the space beside an LCD. The DS has no 2D picture there, so it is
// worked out from the line on the LCD. No OpenGL here, so it can be tested on its own.
#pragma once

#include <cstdint>

namespace Twinleaf
{
/// Values for one pixel, as the 2D engine stores them for the compositor.
struct SidePixel
{
    uint32_t Top;    ///< color of the topmost layer besides 3D
    uint32_t Below;  ///< color where the 3D layer is transparent
    uint32_t Effect; ///< how to combine them. See Mode.

    /// Bits 24 to 27 of Effect.
    enum Mode { Plain, Overlay, Brighter, Darker, Blend, Flat = 7 };
    /// Set in Effect if the overlay of the LCD goes on beside it, like a cloud layer.
    static constexpr uint32_t MirrorOverlay = 0x10000000;
};

struct SideLine
{
    SidePixel Left, Right;
    bool Live = false;                         ///< the 3D layer is on this line
    bool OpenLeft = false, OpenRight = false;  ///< it reaches this border, so nothing in front of it ends there
    bool Painted = false;                      ///< a 2D layer is behind it at a border
};

/// Reads one line of 769 values from the 2D engine.
SideLine ReadSides(const uint32_t* line);

/// Decides whether an LCD shows its sides. A scene at the limit would flicker without this.
class SideSwitch
{
public:
    /// Call for every picture with live 3D. Open counts the borders that 3D reaches, up to 384.
    /// Bands counts the parts of the sides with something to see, up to 48. With a painted
    /// background it takes more of them, because the background beside the LCD is only a mirror image.
    bool Update(int open, int bands, bool painted);

private:
    bool On = false;
    int Quiet = 0; // grows while there is little to see
};
}

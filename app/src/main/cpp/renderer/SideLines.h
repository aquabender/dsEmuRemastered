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
    /// Set in Effect of a Flat pixel if a window of the DS hides the 3D layer there.
    static constexpr uint32_t Windowed = 0x20000000;
};

/// What a line says about the space beside one border.
struct SideEnd
{
    SidePixel Pixel;      ///< goes on there
    bool Open = false;    ///< the 3D layer reaches this border, by more than MaxHidden pixels
    uint8_t Hidden = 0;   ///< pixels at this border that a window hides, up to MaxHidden
    uint8_t Closed = 0;   ///< pixels at this border with nothing in them, up to 255
    bool Cut = false;     ///< the 3D layer begins right behind them
    uint8_t Reach = 255;  ///< pixels beside the LCD that belong to the view. See EndCircle.
    bool Covered = false; ///< the cover of the line reaches this border. See SideLine.
    SidePixel Clear;      ///< for Pixel without the cover

    /// Films in Phantom Hourglass hide one pixel at each border. More than this is a real window. The
    /// other way round, the pockets in Animal Crossing cover all but one pixel at each border, because
    /// a window of the DS cannot include the last one.
    static constexpr int MaxHidden = 4;
};

struct SideLine
{
    SideEnd Left, Right;
    bool Live = false;    ///< the 3D layer is on this line
    bool Painted = false; ///< a 2D layer is behind it at a border
    bool Lit = false;     ///< something behind it is not black
    bool Covered = false; ///< most of it is behind a layer that one can see through, like clouds, a fade or a text box
};

/// Reads one line of 769 values from the 2D engine.
SideLine ReadSides(const uint32_t* line);

/// Clouds and fades go on beside the LCD, even on a line where they have a gap at the border. A text
/// box ends on the LCD. Lines on their own cannot tell, so call this with all lines of an LCD.
void EndBoxes(SideLine* lines, int count);

/// A black circle that closes around the scene goes beyond the borders of the LCD at first. Its arcs in
/// the corners tell how far. Call this with all lines of an LCD.
void EndCircle(SideLine* lines, int count);

/// What one sees beside the LCD where the 3D world has nothing to show.
enum class Empty
{
    Black,   ///< like an LCD without sides, so the smallest thing there may show
    Plain,   ///< a color
    Painted, ///< a 2D background, which is only a mirror image there
};

/// Decides whether an LCD shows its sides. A scene at the limit would flicker without this.
class SideSwitch
{
public:
    /// Call for every picture with live 3D. Open counts the borders that 3D reaches, up to 384.
    /// Bands counts the parts of the sides with something to see, up to 48.
    bool Update(int open, int bands, Empty empty);

private:
    bool On = false;
    int Quiet = 0; // grows while there is little to see
};
}

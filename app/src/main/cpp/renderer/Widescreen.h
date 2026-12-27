// Widescreen for games that were made for 4:3.
//
// A patch changes the view ratio in the game's own memory, so the game itself draws more of its
// world into the same 256 by 192 pixels. Separately, every picture is measured: its projection
// matrix says how much wider than 4:3 it has to be shown for circles to stay round. The screen
// follows this measurement only. A flat menu, a film scene or a game that has not read the new
// ratio yet therefore always keeps its right shape.
//
// Wide 3D uses the first half too, for games that would leave out what lies beside the LCD.
// Such a patch only moves the limits of the game's own view, so nothing is shown in another shape.
#pragma once

#include <cstdint>
#include <utility>
#include <vector>

namespace melonDS { class NDS; }

namespace Twinleaf
{
/// A 16-bit number in main memory, as the game has it and as widescreen needs it.
struct WideValue
{
    uint32_t Address;
    uint16_t Original;
    uint16_t Wide;
};

class WidePatch
{
public:
    /// Values that only make sense together.
    using Group = std::vector<WideValue>;

    WidePatch() = default;
    explicit WidePatch(std::vector<Group> groups) : Groups(std::move(groups)) {}

    bool Empty() const { return Groups.empty(); }

    /// Writes the wide numbers and returns whether any group is in place.
    template <typename Memory> bool Apply(const Memory& memory) const { return Write(memory, &WideValue::Wide); }
    /// Puts the game's own numbers back.
    template <typename Memory> void Restore(const Memory& memory) const { Write(memory, &WideValue::Original); }

private:
    template <typename Memory> bool Write(const Memory& memory, uint16_t WideValue::*wanted) const
    {
        bool found = false;
        for (const Group& group : Groups)
        {
            // Any other number means that this part of the game is not loaded. Then nothing is written.
            bool known = true;
            for (const WideValue& value : group)
            {
                const uint16_t now = memory.Read(value.Address);
                known = known && (now == value.Original || now == value.Wide);
            }
            if (!known) continue;
            for (const WideValue& value : group)
                if (memory.Read(value.Address) != value.*wanted) memory.Write(value.Address, value.*wanted);
            found = true;
        }
        return found;
    }

    std::vector<Group> Groups;
};

/// Measures how much wider than 4:3 the upper LCD has to be shown.
class ViewShape
{
public:
    /// The shape to look for: 1.2 is 16:10 and 4/3 is 16:9.
    void Want(float shape);
    /// A polygon entered the next picture. The matrix is 4.12 fixed point with row vectors.
    void Polygon(const int32_t* projection, uint32_t viewportWidth, uint32_t viewportHeight);
    /// A picture was shown, with its 3D layer on the upper LCD if visible.
    /// If finished, the polygons since the last call make up the next picture.
    /// Returns the shape of the picture that was shown.
    float Picture(bool visible, bool finished);

private:
    int Measure() const;

    float Wanted = 1, Shape = 1;
    int32_t Projection[16] = {};
    uint32_t Width = 0, Height = 0;
    int Vote = 0;              // of the current matrix: 1 is wide, -1 is 4:3 and 0 says nothing
    int Building = 0;          // votes for the next picture
    int Shown = 0;             // votes for the picture on screen
    int Quiet = 0;             // pictures in a row without a vote
};

/// Connects both halves to the running game.
namespace Widescreen
{
enum State { Off, Waiting, Classic, Wide };

/// App: starts a new session with the feature off. No game may be running.
void Reset();
/// App: turns the patch on, or off if it is empty. The game's picture gets this much wider by it.
/// Takes effect at the next vblank.
void Set(WidePatch patch, float shape);
/// App: the memory now comes from a saved state.
void MemoryReplaced();
State Status();
/// Display: the shape of a finished frame.
float ShapeOf(const void* frame);

/// While this exists, a paused game has its own numbers in memory. Saved states stay clean this way.
struct Originals
{
    Originals();
    ~Originals();
};

// Called from the core on the emulation thread. See app/CMakeLists.txt.
void OnPolygon(const int32_t* projection, const uint32_t* viewport);
void OnVBlank(melonDS::NDS& nds, bool finished);
void OnFrame(const void* frame);
}
}

// Keeps something from one frame to the next, for each LCD. Some games draw their 3D world for both by turns, and then
// one picture says nothing about the next one.

#pragma once

#include <algorithm>

namespace Twinleaf
{

template <class Kept>
class EachLcd
{
public:
    /// Runs for every frame, with the LCD that shows it. Returns what belongs there.
    Kept& Next(int lcd)
    {
        // A picture that was on the other LCD for longer has only moved.
        if (lcd != Shown && Frames > Turn) All[lcd] = All[Shown];
        Frames = lcd == Shown ? std::min(Frames + 1, Turn + 1) : 1;
        Shown = lcd;
        return All[lcd];
    }

    /// The same without a new frame, to change it or only to read it.
    Kept& Now() { return All[Shown]; }
    const Kept& Now() const { return All[Shown]; }

    void Forget() { *this = {}; }

private:
    /// With turns, no LCD gets more frames than this in a row.
    static constexpr int Turn = 4;

    Kept All[2] {};
    int Shown = 0, Frames = 0;
};

}

// Letters without stairs, as the player chooses them for a game.
//
// The letters come from the game file. This reads them a little in every frame while the game starts, whatever the
// choice is, so that the menu only offers it where the app can read something.
#pragma once

#include <atomic>
#include <memory>

#include "GameLetters.h"

namespace melonDS { class NDS; }

namespace Twinleaf
{

class SmoothLetters
{
public:
    /// App: the player's choice. Counts from the next frame.
    static void Choose(LetterLook look);
    static std::atomic<LetterLook> Look;
    /// How many letters of the game the app knows, or -1 as long as it is still reading.
    static std::atomic<int> Known;
    /// How many of them it draws on the screens right now.
    static std::atomic<int> Drawn;
    /// Whether letters on the screens still have the look of the game, only because nobody has drawn them yet.
    static std::atomic<bool> Unfinished;
    /// The typeface that letters are drawn with. Set it before the first game.
    static GameLetters::Typeface Typeface;

    /// Forgets the game. Call it while no game runs.
    static void Reset();

    // Emulation thread.

    static void OnVBlank(const melonDS::NDS& nds);
    /// The letters to draw, or null.
    static std::shared_ptr<GameLetters> Current();
};

}

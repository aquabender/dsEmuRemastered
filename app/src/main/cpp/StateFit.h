#pragma once

#include <cstddef>
#include <cstdint>

/// Tells what a state on disk has to do with the game that has just been loaded. The core itself loads a
/// state of another game without an error, and it always replaces the save file with the copy in the state.
namespace Twinleaf::StateFit
{
enum Result
{
    None,      ///< Damaged, or from another game, console, GBA slot or version of the core
    SameSave,  ///< Holds the same save files as the game has now
    OtherSave, ///< Loading it would replace a save file with another one
};

/// Both are whole states, one from disk and one of the game that is loaded now.
Result Compare(const uint8_t* state, size_t length, const uint8_t* game, size_t gameLength);
}

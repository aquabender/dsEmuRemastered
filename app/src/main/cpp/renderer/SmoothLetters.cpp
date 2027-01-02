#include "SmoothLetters.h"

#include <chrono>
#include <future>

#include "NDS.h"

namespace Twinleaf
{

std::atomic<LetterLook> SmoothLetters::Look = LetterLook::None;
std::atomic<int> SmoothLetters::Known = -1;
std::atomic<int> SmoothLetters::Drawn = 0;
std::atomic<bool> SmoothLetters::Unfinished = false;
GameLetters::Typeface SmoothLetters::Typeface;

namespace
{
// Long enough to be done before a game shows its first text, and short enough for the frame.
constexpr int SliceMicroseconds = 4000;

/// The game that Reader and Letters belong to. A DSi game from the memory of the DS has no file here.
const u8* Rom = nullptr;
bool Started = false;
std::unique_ptr<FontReader> Reader;
/// A font with thousands of signs takes longer than a frame here, so this happens beside the game.
std::future<std::shared_ptr<GameLetters>> Sorting;
std::shared_ptr<GameLetters> Letters;
}

void SmoothLetters::Reset()
{
    Started = false;
    Reader = nullptr;
    Sorting = {};
    Letters = nullptr;
    Look = LetterLook::None;
    Known = -1;
    Drawn = 0;
    Unfinished = false;
}

void SmoothLetters::Choose(LetterLook look)
{
    // Until the renderer has seen the choice, nobody knows better.
    Unfinished = look != LetterLook::None;
    Look = look;
}

void SmoothLetters::OnVBlank(const melonDS::NDS& nds)
{
    const auto* cart = nds.NDSCartSlot.GetCart();
    const u8* rom = cart ? cart->GetROM() : nullptr;
    if (!Started || rom != Rom)
    {
        Started = true;
        Rom = rom;
        Sorting = {};
        Letters = nullptr;
        Known = rom ? -1 : 0;
        Reader = rom ? std::make_unique<FontReader>(rom, cart->GetROMLength()) : nullptr;
    }
    if (Reader && Reader->Continue(SliceMicroseconds))
    {
        Sorting = std::async(std::launch::async, [fonts = std::move(Reader->Fonts)] { return std::make_shared<GameLetters>(fonts, Typeface); });
        Reader = nullptr;
    }
    if (!Sorting.valid() || Sorting.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;

    Letters = Sorting.get();
    if (Letters->GetFonts().empty()) Letters = nullptr;
    Known = Letters ? Letters->Count() : 0;
}

std::shared_ptr<GameLetters> SmoothLetters::Current()
{
    if (Look == LetterLook::None || !Letters)
    {
        Unfinished = false;
        return nullptr;
    }
    Letters->Prepare();
    return Letters;
}

}

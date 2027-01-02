// Draws letters again in place of those on the finished 2D screens: the ones of an HD pack first, then the
// letters that SmoothLetters has read from the game.
#pragma once

#include <future>
#include <memory>
#include <unordered_map>
#include <vector>

#include "GameLetters.h"
#include "GlyphFinder.h"
#include "PlatformOGL.h"
#include "TexturePack.h"

namespace melonDS { class GLCompositor; }

namespace Twinleaf
{

class ScreenLetters
{
public:
    /// The state that goes with a compositor, or null while there are no letters to draw.
    static ScreenLetters* For(const melonDS::GLCompositor* owner);
    static void Drop(const melonDS::GLCompositor* owner);

    ScreenLetters() = default;
    ScreenLetters(const ScreenLetters&) = delete;
    ScreenLetters& operator=(const ScreenLetters&) = delete;
    ~ScreenLetters();

    /// Finds letters and points both screens at copies without them.
    void Find(const melonDS::u32* screens[2], int scale);

    /// Draws the letters over the finished picture. The LCDs start at this column.
    void Draw(int scale, int left);

private:
    /// Where a letter goes, in DS pixels, and which part of which texture it is.
    struct Piece
    {
        size_t Sheet;
        int X, Y, Width, Height;
        int Left, Top, Right, Bottom;
        u32 Ink, Shadow;
    };

    struct Sheet
    {
        GLuint Texture;
        int Width, Height;
        /// How many pixels of the texture make one DS pixel.
        int Scale;
    };

    struct Screen
    {
        std::vector<u32> Original, Cleaned;
        std::vector<Piece> Pieces;
        /// Some letters were not drawn yet and still have their old look.
        bool Unfinished = false;
    };

    struct Place { int X, Y; };

    bool Prepare(std::shared_ptr<TexturePack> pack, std::shared_ptr<GameLetters> game);
    bool Build();
    void Clear();
    void AddPackSheet(const PackFont& font);
    /// Where a letter of the game lies in the last sheet. Draws it if there is still time in this frame. Null if not.
    const Place* FindPlace(const GlyphFinder::Letter& letter);
    void EmptyShelves();

    std::shared_ptr<TexturePack> Pack;
    std::shared_ptr<GameLetters> Game;
    /// A font with thousands of signs takes longer than a frame to get ready, so the finder is made beside the game.
    std::future<std::unique_ptr<GlyphFinder>> NextFinder;
    std::unique_ptr<GlyphFinder> Finder;
    std::vector<Sheet> Sheets;
    Screen Screens[2];

    /// The letters of the game that are in the last sheet, line by line, all drawn for the same scale and in one look.
    std::unordered_map<u32, Place> Places;
    int DrawnScale = 0;
    LetterLook DrawnLook = LetterLook::Smooth;
    int ShelfX = 0, ShelfY = 0, ShelfHeight = 0;
    bool Full = false;
    int MicrosecondsLeft = 0;

    enum : u8 { Untried, Ready, Broken } State = Untried;
    GLuint Program = 0;
    GLint DetailLocation = -1;
    GLuint VertexArray = 0, VertexBuffer = 0;
};

}

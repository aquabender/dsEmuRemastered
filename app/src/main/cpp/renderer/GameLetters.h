// The letters of a game, ready to be found on its screens and to be drawn again without stairs.
//
// GameFonts reads the pictures from the file. Here it turns out what their shades stand for: ink, the soft edge
// of the ink, or a shadow. Only the palette of the game would tell for sure, so fonts that are not clear about it
// are left out, and their letters keep the look that the game gives them.
//
// The typeface of the device draws the letters it knows, or the app's own alphabet does. The others, such as the
// pictures of buttons, are drawn after the pixels of the game. No OpenGL here.
#pragma once

#include <atomic>
#include <functional>
#include <thread>
#include <utility>
#include <vector>

#include "Alphabet.h"
#include "GameFonts.h"
#include "GlyphFinder.h"
#include "LetterPen.h"
#include "SoftPen.h"
#include "TypefacePen.h"

namespace Twinleaf
{

/// How the letters of a game are drawn again. Remastered has the alphabet of the app, and ReGame has the same letters
/// with strokes as thick as those of the game. The numbers are those of the setting, where 0 is the look of the game.
enum class LetterLook : u8 { None, Smooth, Remastered, ReGame };

class GameLetters
{
public:
    /// Gives the outline of a character in the typeface of the device, or nothing if it has none. Several threads ask.
    using Typeface = std::function<TypefacePen::Outline(u16 character, GameFont::Encoding numbers)>;

    explicit GameLetters(const std::vector<GameFont>& fonts, Typeface typeface = {});
    GameLetters(const GameLetters&) = delete;
    GameLetters& operator=(const GameLetters&) = delete;
    ~GameLetters();

    /// What to look for on the screens. The cells are only as wide as their letters.
    [[nodiscard]] const std::vector<LetterFont>& GetFonts() const { return Fonts; }
    /// How many different letters there are.
    [[nodiscard]] int Count() const;

    /// Draws a letter. Two bytes for each pixel say how much ink and how much shadow it has. The picture is
    /// LetterPen::Margin DS pixels larger than the cell on every side. It is empty while Prepare is at this letter.
    std::vector<u8> Draw(int font, int cell, int scale, LetterLook look = LetterLook::Smooth);

    /// Finds out beside the game how to draw all the letters. That takes the most time of drawing one, and a text should
    /// not have to wait for it. Only the first call does something.
    void Prepare();

private:
    struct Offset { int X, Y; };

    /// What the shades of a font stand for, in the way LetterFont numbers them.
    struct Meaning
    {
        u8 Numbers[256] = {};
        std::vector<float> Cover;
        std::vector<Offset> Shadow;
    };

    /// A character and how the game numbers it.
    struct Character { u16 Number; GameFont::Encoding Numbers; };

    /// What to draw for a letter: the one in the typeface of the device, or else the strokes of one with soft edges.
    /// Neither for one that LetterPen draws.
    struct Form
    {
        enum : u8 { Unknown, Busy, Known };

        std::atomic<u8> State = Unknown;
        TypefacePen::Letter Letter;
        std::vector<SoftPen::Part> Strokes;
    };

    [[nodiscard]] static bool Understand(const GameFont& font, Meaning& meaning);
    [[nodiscard]] static std::vector<Offset> FindShadow(const GameFont& font, int ink, int other);
    [[nodiscard]] static bool SoftEdges(const GameFont& font);
    /// Whether the edges of the letters of a font are soft.
    [[nodiscard]] bool IsSoft(size_t font) const;
    [[nodiscard]] std::vector<u8> CoverOf(int font, int cell) const;
    /// The letter in the typeface of the device and how much it looks like the one of the game. No lines if there is none.
    [[nodiscard]] std::pair<TypefacePen::Letter, float> FromTypeface(int font, int cell) const;
    /// The letter in the alphabet of the app. No lines if it has none.
    [[nodiscard]] TypefacePen::Letter FromAlphabet(int font, int cell, LetterLook look) const;
    /// Whether the characters of a font are what the game says they are.
    [[nodiscard]] bool HasCharacters(int font) const;
    /// Null while the other thread is at this letter.
    const Form* FormOf(int font, int cell, SoftPen& pen);
    /// Draws a letter after the pixels of the game.
    [[nodiscard]] std::vector<u8> DrawPixels(int font, int cell, int scale);

    Typeface Device;
    std::vector<LetterFont> Fonts;
    /// For each cell of each font. Empty if the typeface of the device does not draw this font.
    std::vector<std::vector<Character>> Characters;
    std::vector<TypefacePen> TypefacePens;
    std::vector<Alphabet> Alphabets;
    /// For each font, where the shadow of a dot of ink falls.
    std::vector<std::vector<Offset>> Shadows;
    /// For each font, where its cells start in LetterFont::Pixels.
    std::vector<std::vector<size_t>> Starts;
    /// For each font, how large the pen was that drew it, if it has soft edges.
    std::vector<SoftPen::Size> Pens;
    std::vector<std::vector<Form>> Forms;
    LetterPen Pen;
    SoftPen Soft;

    std::thread Ahead;
    std::atomic<bool> Stop = false;
};

}

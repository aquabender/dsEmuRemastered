// The letters of a game, ready to be found on its screens and to be drawn again without stairs.
//
// GameFonts reads the pictures from the file. Here it turns out what their shades stand for: ink, the soft edge
// of the ink, or a shadow. Only the palette of the game would tell for sure, so fonts that are not clear about it
// are left out, and their letters keep the look that the game gives them. No OpenGL here.
#pragma once

#include <vector>

#include "GameFonts.h"
#include "GlyphFinder.h"
#include "LetterPen.h"
#include "SoftPen.h"

namespace Twinleaf
{

class GameLetters
{
public:
    explicit GameLetters(const std::vector<GameFont>& fonts);

    /// What to look for on the screens. The cells are only as wide as their letters.
    [[nodiscard]] const std::vector<LetterFont>& GetFonts() const { return Fonts; }
    /// How many different letters there are.
    [[nodiscard]] int Count() const;

    /// Draws a letter. Two bytes for each pixel say how much ink and how much shadow it has. The picture is
    /// LetterPen::Margin DS pixels larger than the cell on every side.
    std::vector<u8> Draw(int font, int cell, int scale);

private:
    struct Offset { int X, Y; };

    /// What the shades of a font stand for, in the way LetterFont numbers them.
    struct Meaning
    {
        u8 Numbers[256] = {};
        std::vector<float> Cover;
        std::vector<Offset> Shadow;
    };

    [[nodiscard]] static bool Understand(const GameFont& font, Meaning& meaning);
    [[nodiscard]] static std::vector<Offset> FindShadow(const GameFont& font, int ink, int other);
    [[nodiscard]] static bool SoftEdges(const GameFont& font);
    /// Whether the edges of the letters of a font are soft.
    [[nodiscard]] bool IsSoft(size_t font) const;
    [[nodiscard]] std::vector<u8> CoverOf(int font, int cell) const;
    [[nodiscard]] std::vector<u8> DrawInk(int font, int cell, int scale);

    std::vector<LetterFont> Fonts;
    /// For each font, where the shadow of a dot of ink falls.
    std::vector<std::vector<Offset>> Shadows;
    /// For each font, where its cells start in LetterFont::Pixels.
    std::vector<std::vector<size_t>> Starts;
    /// For each font with soft edges, how large the pen was that drew it.
    std::vector<SoftPen::Size> Pens;
    LetterPen Pen;
    SoftPen Soft;
};

}

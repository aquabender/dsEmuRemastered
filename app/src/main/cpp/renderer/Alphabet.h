// The letters of the looks Remastered and Re-Game.
//
// They are our own drawing, and tools/letters/alphabet.py writes their outlines into Alphabet.inc. Here they get into
// the places of the letters of a game. They keep their shape, and all letters of a font have one size: the font of the
// game says on which line they stand, how high its small and its capital letters are, and how wide it runs.
// No OpenGL here.
#pragma once

#include <vector>

#include "GameFonts.h"
#include "TypefacePen.h"

namespace Twinleaf
{

/// For one font of a game.
class Alphabet
{
public:
    /// The character that a game means with a number, or 0 if the alphabet does not have it.
    static u16 CharacterOf(u16 number, GameFont::Encoding numbers);

    /// Looks at a letter of the font, given like that for LetterPen::Draw, to know where its letters stand and how
    /// large they are.
    void Learn(u16 character, const u8* cover, int width, int height);
    /// Call it after the last letter and before the first Fit.
    void Finish();

    /// Puts a letter of the alphabet in the place of the one of the game. Its strokes get about as thick as `stroke`, in
    /// DS pixels, or stay as thick as they are drawn if that is 0. The result has no lines if the letter does not fit.
    [[nodiscard]] TypefacePen::Letter Fit(u16 character, const u8* cover, int width, int height, float stroke) const;

private:
    /// What the letters of the font say, one value for each of them.
    std::vector<float> Lines, CapitalTops, DigitTops, SmallTops, Widths;

    /// The line that letters stand on and the upper ends of capital and of small letters, in DS pixels from above.
    float Line = 0, Top = 0, Small = 0;
    /// How many DS pixels a unit of the drawings is, up and across.
    float High = 0, Wide = 0;
};

}

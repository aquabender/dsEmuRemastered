// Draws a letter of a game again with the typeface of the device.
//
// The app gives the outline of the same character in a very thin cut of the typeface. It is stretched until it fills
// the place of the game's letter, and a round pen as thick as the strokes of the game follows it. So the strokes of a
// font are equally thick, and their ends are round. No OpenGL here.
#pragma once

#include <array>
#include <vector>

#include "types.h"

namespace Twinleaf
{

using melonDS::u8;

/// For one font of a game.
class TypefacePen
{
public:
    struct Point { float X = 0, Y = 0; };

    /// Closed lines with Y going down, as large as the typeface is where its letters are one unit high. What they go
    /// around is ink, unless another line goes around it the other way.
    using Outline = std::vector<std::vector<Point>>;

    /// An outline at its place in the cell, in DS pixels, and half the size of the pen. Without lines there is no letter.
    /// A pen of less than nothing takes ink away along the outline.
    struct Letter
    {
        Outline Lines;
        Point Pen;
        /// A sign at the letter can have its own pen. Its lines are those from this one on, unless this is 0.
        size_t Sign = 0;
        Point SignPen = {};
    };

    /// Looks at a letter of the font, given like that for LetterPen::Draw, to know how thick and how large they are.
    void Learn(const u8* cover, int width, int height);

    /// How thick the strokes have to be for as much ink as in the game, in DS pixels.
    [[nodiscard]] float Thickness() const { return Thickness(Stroke()); }

    /// Puts an outline in the place of a letter of the font. The result is empty if the letter is much too thick for it.
    [[nodiscard]] Letter Fit(const Outline& outline, const u8* cover, int width, int height) const;

    /// How much a letter looks like the one of the game, up to 1. Letters that have nothing to do with each other are at about 0.6.
    static float Likeness(const Letter& letter, const u8* cover, int width, int height);

    /// Makes the same kind of picture as LetterPen::Draw. `more` makes the pen larger on every side, in DS pixels.
    static std::vector<u8> Paint(const Letter& letter, int width, int height, int scale, float more = 0);

private:
    [[nodiscard]] static float Thickness(float stroke) { return 0.25f + 0.65f * stroke; }
    /// How thick most strokes are, in DS pixels.
    [[nodiscard]] float Stroke() const;
    /// How many DS pixels a unit of the outlines usually is.
    [[nodiscard]] float Size() const;

    /// How much ink belongs to strokes of each thickness, in quarters of a DS pixel.
    std::array<float, 64> Ink = {};
    /// How many letters have each height.
    std::array<int, 64> Heights = {};
};

}

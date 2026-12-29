// Draws a letter with soft edges again, larger and without its stairs.
//
// The shades at the edge of a stroke tell where the stroke ran before the letter was made for the DS. This looks for
// the middle lines of the strokes and then moves them until one pen of a constant size leaves the same shades on the
// pixels of the DS. On the way, the lines become even: straight ones straight and round ones round. No OpenGL here.
#pragma once

#include <utility>
#include <vector>

#include "types.h"

namespace Twinleaf
{

using melonDS::u8;

class SoftPen
{
public:
    /// How wide the upright strokes of a font are, and how high the level ones, in DS pixels.
    struct Size { float Width = 1.2f, Height = 1.2f; };

    /// Adds the strokes of a letter that clearly are upright or level to what Usual looks at.
    void Learn(const u8* cover, int width, int height);
    [[nodiscard]] Size Usual() const;

    struct Point
    {
        float X = 0, Y = 0;

        Point operator+(Point other) const { return {X + other.X, Y + other.Y}; }
        Point operator-(Point other) const { return {X - other.X, Y - other.Y}; }
        Point operator*(float factor) const { return {X * factor, Y * factor}; }
    };

    /// A straight part of a stroke, in DS pixels from the corner of the cell, and half the size of the pen.
    struct Part { Point From, To, Pen; };

    /// Looks for the strokes of a letter, given like that for LetterPen::Draw. `usual` is the pen of the font, and `step`
    /// how far its shades are apart, from 0 to 1. The result is empty if the letter does not look as if it was drawn
    /// with such a pen.
    std::vector<Part> Fit(const u8* cover, int width, int height, Size usual, float step);
    /// Makes the same kind of picture as LetterPen::Draw. This is a lot faster than finding the strokes.
    static std::vector<u8> Paint(const std::vector<Part>& parts, int width, int height, int scale);

private:
    /// From one place to a neighbor. A lone dot has the same place twice.
    struct Stroke { int A, B; };
    /// Whoever comes from From to Middle goes on to To.
    struct Way { int From, Middle, To; };
    struct Dot { Point Center, Radius; };
    /// The nearest point on a stroke, and how far away it is, as a part of the pen.
    struct Near { float Distance = 9, Along = 0; int Stroke = -1; };

    [[nodiscard]] float Cover(int x, int y) const { return Shades[(y + 2) * (Width + 4) + x + 2]; }
    [[nodiscard]] bool Inside(Point from, Point to) const;
    [[nodiscard]] Near Nearest(Point point) const;
    [[nodiscard]] int Next(int from, int middle) const;
    [[nodiscard]] std::vector<int> CountEnds() const;
    [[nodiscard]] bool IsFilled() const;
    void TakeDots();
    void Refine();
    void Thin();
    void Trace();
    void AddLine(std::vector<Point> points, int from, int to);
    void FindWays();
    bool MoveJoint();
    void DropUnused();
    void Lengthen();
    void AddArms();
    void ListStrokes();
    void Compare();
    void Improve(Size usual, float tolerance);
    [[nodiscard]] std::vector<Part> ListParts() const;

    int Width = 0, Height = 0;
    std::vector<float> Shades;
    /// The letter Fine times as large, with a DS pixel of space around it: whether there is ink.
    std::vector<u8> Ink;
    /// Its strokes, one pixel wide.
    std::vector<u8> Skeleton;
    std::vector<Point> Places;
    /// Places in a row, from one end or crossing to the next. A ring ends where it starts.
    std::vector<std::vector<int>> Lines;
    std::vector<Way> Ways;
    std::vector<Stroke> Strokes;
    /// Round parts of the letter that stand alone, such as that of an i. They are no strokes.
    std::vector<Dot> Dots;
    /// Half the size of the pen.
    Point Pen;

    /// For each of the points on which the letters are compared.
    std::vector<Near> Samples;
    /// For each DS pixel, how much ink is missing. Negative where there is too much.
    std::vector<float> Missing;
    /// For each place, 1 on an even line and nearly 0 at a corner.
    std::vector<float> Even;
    /// The equations for the next step.
    std::vector<float> Matrix, Vector;
    std::vector<float> Widths, Heights;
};

}

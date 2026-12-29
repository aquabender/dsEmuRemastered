// Draws a letter of a DS font again, larger and without its stairs, as if a round pen had followed it.
//
// Every pixel of the letter is a place where the pen has been. Its shade tells how far the stroke reaches into the
// pixel. Neighbors are joined by lines. Then the places move by less than half a pixel, until stairs have become
// straight lines and curves. Straight strokes and real corners stay where they are. No OpenGL here.
#pragma once

#include <vector>

#include "types.h"

namespace Twinleaf
{

using melonDS::u8;
using melonDS::u16;
using melonDS::u32;

class LetterPen
{
public:
    /// The new picture is larger than the cell of the letter by this many DS pixels on every side,
    /// because a curve can reach a little out of its cell.
    static constexpr int Margin = 1;

    /// `cover` says how much ink each pixel of the letter has, from 0 to 255, line by line.
    /// The result says the same for the new pixels. It is (width + 2 * Margin) * scale wide.
    std::vector<u8> Draw(const u8* cover, int width, int height, int scale);

private:
    struct Point
    {
        float X = 0, Y = 0;

        Point operator+(Point other) const { return {X + other.X, Y + other.Y}; }
        Point operator-(Point other) const { return {X - other.X, Y - other.Y}; }
        Point operator*(float factor) const { return {X * factor, Y * factor}; }
    };

    /// A place of the pen.
    struct Node
    {
        int X, Y;
        Point Home, At;
        float Radius;
        /// The places it is joined with, by direction, or -1.
        int Near[8];
        bool Held;
    };

    /// Three places in a row that should lie on a line, seen from one of them.
    struct Pull
    {
        /// The middle and the far end, or both ends if the node itself is the middle.
        int A, B;
        bool Middle;
    };

    [[nodiscard]] float Cover(int x, int y) const { return Shades[(y + Border) * Across + x + Border]; }
    [[nodiscard]] bool Ink(int x, int y) const { return Cover(x, y) > 0; }
    [[nodiscard]] int Run(int x, int y, int direction) const;
    [[nodiscard]] bool RealEnd(int x, int y, int direction) const;
    [[nodiscard]] bool RoundCorner(int corner, int a, int b) const;
    [[nodiscard]] bool Notch(int emptyX, int emptyY, int cornerX, int cornerY) const;
    [[nodiscard]] Point Beyond(int from, int to) const;
    void Place();
    void Join();
    void Join(int a, int b, int direction);
    void Straighten();
    void Hold();
    void Relax();
    void Paint();
    void Stroke(Point from, Point to, float startRadius, float endRadius);
    void Fill(const int* corners, int count);

    // Clear pixels around the letter, so that nobody has to look where it ends.
    static constexpr int Border = 4;

    int Width = 0, Height = 0, Across = 0, Scale = 1;
    /// Whether the letter has no shades between clear and full ink.
    bool Plain = true;
    std::vector<float> Shades;
    std::vector<int> Numbers;
    std::vector<Node> Nodes;
    std::vector<std::vector<Pull>> Pulls;
    /// How far each new pixel is inside a stroke, in DS pixels. Negative outside.
    std::vector<float> Depth;
};

}

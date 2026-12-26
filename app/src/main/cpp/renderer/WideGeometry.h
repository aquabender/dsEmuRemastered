// The geometry behind a wider 3D view for any game. It has no state, so it can be tested on its own.
//
// A DS game sends the hardware more of its world than fits on the LCD, and the hardware cuts off
// what lies outside. Here the cut moves outwards by 43 DS pixels on each side. The 256 pixels in the
// middle stay the picture that the game asked for.
//
// Squeezing X before the cut is the idea of WideMelon, https://github.com/pruefsumme/widemelon
// (GPL-3.0-or-later).
#pragma once

#include <array>
#include <functional>

#include "GPU3D.h"

namespace Twinleaf::WideGeometry
{
using melonDS::s32;
using melonDS::u8;
using melonDS::u32;
using melonDS::u64;
using melonDS::Vertex;

constexpr int Lcd = 256;                 // width of an LCD
constexpr int Side = 43;                 // more on each side, which makes 16:9
constexpr int Width = Lcd + 2 * Side;

enum class Kind
{
    World,    ///< Part of a 3D world. It goes on beside the LCD.
    Backdrop, ///< A flat picture that has to fill the wide view too, like a sky or a fade. It is stretched.
    Overlay,  ///< Any other flat picture, like a health bar. It is cut at the border of the LCD, as usual.
};

/// Looks at the corners of a polygon before any cut, in clip space. Texture has its texture parameters.
/// Afterwards, moved has a bit for every corner that is somewhere else now.
Kind Prepare(Vertex* corners, int count, bool perspective, u32 texture, u32& moved);

/// Whether the scene has perspective. Look at the projection matrix too: a sprite that always faces
/// the camera, like a bush or a coin, often has no depth in its own matrix or in the product of both.
inline bool HasPerspective(const s32* matrix) { return matrix[3] || matrix[7] || matrix[11]; }

inline bool HasTexture(u32 texture) { return texture >> 26 & 7; }

/// Flags for a texture that ends, so that it goes on like in a mirror.
u32 MirrorFlags(const Vertex* corners, int count, u32 texture);

/// Whether a flat polygon looks the same from left to right.
bool IsPlain(const Vertex* corners, int count, u32 texture);

/// Whether nothing shines through a texture at a place, in sixteenths of a texel. Read gives a byte
/// of the texture memory.
bool IsSolid(u32 texture, int s, int t, const std::function<u8(u32 address)>& read);

/// How many DS pixels a flat polygon reaches beyond the left or right border of the LCD. It has to
/// hide what is behind its edge there. A mask does, even if most of it is a hole. Otherwise it is -1.
/// Solid tells whether nothing shines through at a place in the texture, in sixteenths of a texel.
int ReachBeyond(const Vertex* corners, int count, bool right, const std::function<bool(int s, int t)>& solid);

/// A flat picture in front of the world, from one line to another, with its reach at both borders.
struct Cover { int Top, Bottom, Left, Right; };
/// How many DS pixels of the sides belong to the view.
struct Reach { int Left = Side, Right = Side; };
/// Where the view ends in every line. Pictures may hide a border of the LCD together, like the page
/// of a story or the black around a hole that closes. Then there is nothing to see beyond them. One
/// can look past anything smaller, like a button or a bar.
std::array<Reach, 192> EndsOf(const Cover* covers, int count);

/// Surround the cut at the left and right border, which then happens at the borders of the wide view.
void Squeeze(Vertex* corners, int count);
void Unsqueeze(Vertex* corners, int count);

/// Sets the position in the wide picture of a corner that has its position on the LCD already.
void Place(Vertex& corner, const u32* viewport);

/// Which parts of the sides a finished polygon may cover. Every bit stands for 8 lines,
/// the lower 24 bits for the left side and the next 24 for the right side.
u64 Bands(const Vertex* corners, int count);

/// Brings finished corners into the wide or into the usual format, whichever they have now.
void Convert(Vertex* corners, int count, bool wide);

/// Only a view over the whole width of the LCD gets wider.
inline bool IsFull(const u32* viewport) { return viewport[0] == 0 && viewport[4] == Lcd; }
}

// The geometry behind a wider 3D view for any game. It has no state, so it can be tested on its own.
//
// A DS game sends the hardware more of its world than fits on the LCD, and the hardware cuts off
// what lies outside. Here the cut moves outwards by 43 DS pixels on each side. The 256 pixels in the
// middle stay the picture that the game asked for.
//
// Squeezing X before the cut is the idea of WideMelon, https://github.com/pruefsumme/widemelon
// (GPL-3.0-or-later).
#pragma once

#include "GPU3D.h"

namespace Twinleaf::WideGeometry
{
using melonDS::s32;
using melonDS::u32;
using melonDS::u64;
using melonDS::Vertex;

constexpr int Lcd = 256;                 // width of an LCD
constexpr int Side = 43;                 // more on each side, which makes 16:9
constexpr int Width = Lcd + 2 * Side;

enum class Kind
{
    World,    ///< Part of a 3D world. It goes on beside the LCD.
    Backdrop, ///< A flat picture as wide as the LCD, like a sky or a fade. It is stretched to the wide view.
    Overlay,  ///< Any other flat picture, like a health bar. It is cut at the border of the LCD, as usual.
};

/// Looks at the corners of a polygon before any cut, in clip space.
/// Afterwards, moved has a bit for every corner that is somewhere else now.
Kind Prepare(Vertex* corners, int count, const s32* clipMatrix, u32& moved);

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

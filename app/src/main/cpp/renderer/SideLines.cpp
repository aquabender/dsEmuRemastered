#include "SideLines.h"

namespace Twinleaf
{
namespace
{
constexpr int Lcd = 256;
constexpr uint32_t PureBackdrop = 0x20; // marks a pixel without any layer
constexpr uint32_t Color = 0x3F3F3F;

int mode(uint32_t effect) { return effect >> 24 & 0xF; }
SidePixel flat(uint32_t color) { return {color, 0, uint32_t(SidePixel::Flat) << 24}; }
}

SideLine ReadSides(const uint32_t* line)
{
    SideLine result;
    result.Left.Pixel = result.Right.Pixel = flat(0);
    // Not made of layers. The LCD is off or shows a picture from memory.
    if ((line[Lcd * 3] >> 16 & 3) != 1) return result;

    const uint32_t *top = line, *below = line + Lcd, *effect = line + Lcd * 2;
    const auto at = [&](int x) { return SidePixel{top[x], below[x], effect[x]}; };

    // A tint or a fade covers most of the line with one color. Find it as the majority.
    int overlays = 0, common = 0, votes = 0;
    bool uniform = true;
    for (int x = 0; x < Lcd; x++)
    {
        const int kind = mode(effect[x]);
        result.Live = result.Live || kind <= SidePixel::Blend;
        result.Lit = result.Lit || (kind <= SidePixel::Blend && (below[x] & Color) != 0);
        uniform = uniform && ((top[x] ^ top[0]) & 0xFFFFFF) == 0;
        if (kind != SidePixel::Overlay) continue;
        overlays++;
        const bool same = top[x] == top[common] && effect[x] == effect[common];
        if (votes == 0) common = x, votes = 1;
        else votes += same ? 1 : -1;
    }
    bool tinted = false;
    if (overlays >= Lcd / 2)
    {
        int same = 0;
        for (int x = 0; x < Lcd; x++) same += top[x] == top[common] && effect[x] == effect[common];
        tinted = same >= Lcd / 2;
    }
    const uint32_t mirror = overlays >= Lcd * 3 / 4 ? SidePixel::MirrorOverlay : 0;
    result.Covered = tinted || mirror;

    const auto read = [&](SideEnd& end, int border, int step)
    {
        // The world goes on beside the LCD if a window only trims its border a little.
        const auto empty = [&](int x) { return mode(effect[x]) > SidePixel::Blend && top[x] >> 24 == PureBackdrop; };
        int trimmed = 0;
        while (trimmed <= SideEnd::MaxHidden && empty(border + trimmed * step)) trimmed++;
        const bool closed = trimmed > SideEnd::MaxHidden;
        if (!closed && mode(effect[border + trimmed * step]) <= SidePixel::Blend)
        {
            end.Hidden = uint8_t(trimmed);
            border += trimmed * step;
        }

        const int kind = mode(effect[border]);
        const bool world = kind <= SidePixel::Blend;
        int visible = 0;
        while (visible <= SideEnd::MaxHidden && mode(effect[border + visible * step]) <= SidePixel::Blend) visible++;
        end.Open = visible > SideEnd::MaxHidden;
        end.Covered = kind == SidePixel::Overlay || !world;
        result.Painted = result.Painted || (world && below[border] >> 24 != PureBackdrop);

        // Look past everything that ends at the border, like a health bar.
        end.Clear = {0, 0, SidePixel::Plain};
        for (int x = border; x >= 0 && x < Lcd; x += step)
        {
            const int found = mode(effect[x]);
            if (found > SidePixel::Blend || found == SidePixel::Overlay) continue;
            end.Clear = at(x);
            break;
        }

        // A window has closed the view here, or the picture has bars. A few empty pixels may also be
        // the ragged edge of a layer, like the map in Phantom Hourglass while it slides in.
        if (closed) end.Pixel = end.Clear = flat(top[border]);
        else if (tinted) end.Pixel = at(common);
        else if (!result.Live && uniform) end.Pixel = flat(top[0]);
        else
        {
            end.Pixel = end.Clear;
            end.Pixel.Effect |= mirror;
        }
    };
    read(result.Left, 0, 1);
    read(result.Right, Lcd - 1, -1);
    return result;
}

void EndBoxes(SideLine* lines, int count)
{
    for (int from = 0, to; from < count; from = to + 1)
    {
        int left = 0, right = 0;
        for (to = from; to < count && lines[to].Covered; to++)
        {
            left += lines[to].Left.Covered;
            right += lines[to].Right.Covered;
        }
        for (int i = from; i < to; i++)
        {
            if (left * 2 < to - from) lines[i].Left.Pixel = lines[i].Left.Clear;
            if (right * 2 < to - from) lines[i].Right.Pixel = lines[i].Right.Clear;
        }
    }
}

bool SideSwitch::Update(int open, int bands, Empty empty)
{
    // Clearly wide to begin with, clearly not wide to end it.
    if (open < (On ? 32 : 96)) On = false;
    else if (bands >= (empty == Empty::Black ? 1 : On ? 4 : empty == Empty::Painted ? 20 : 12))
    {
        On = true;
        Quiet = 0;
    }
    else if ((Quiet += bands > 0 ? 1 : 4) > 60) On = false; // after a second, or a quarter with nothing at all
    return On;
}
}

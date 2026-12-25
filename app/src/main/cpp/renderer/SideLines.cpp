#include "SideLines.h"

namespace Twinleaf
{
namespace
{
constexpr int Lcd = 256;
constexpr uint32_t PureBackdrop = 0x20; // marks a pixel without any layer

int mode(uint32_t effect) { return effect >> 24 & 0xF; }
SidePixel flat(uint32_t color) { return {color, 0, uint32_t(SidePixel::Flat) << 24}; }
}

SideLine ReadSides(const uint32_t* line)
{
    SideLine result{flat(0), flat(0)};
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

    const auto side = [&](int border, int step, bool& open) -> SidePixel
    {
        const int kind = mode(effect[border]);
        open = kind <= SidePixel::Blend;
        result.Painted = result.Painted || (open && below[border] >> 24 != PureBackdrop);
        // A window has closed the view here, or the picture has bars.
        if (!open && top[border] >> 24 == PureBackdrop) return flat(top[border]);
        if (tinted) return at(common);
        // Look past everything that ends at the border, like a health bar.
        for (int x = border; x >= 0 && x < Lcd; x += step)
        {
            const int found = mode(effect[x]);
            if (found > SidePixel::Blend || found == SidePixel::Overlay) continue;
            SidePixel pixel = at(x);
            pixel.Effect |= mirror;
            return pixel;
        }
        if (!result.Live && uniform) return flat(top[0]);
        return {0, 0, mirror};
    };
    result.Left = side(0, 1, result.OpenLeft);
    result.Right = side(Lcd - 1, -1, result.OpenRight);
    return result;
}

bool SideSwitch::Update(int open, int bands, bool painted)
{
    // Clearly wide to begin with, clearly not wide to end it.
    if (open < (On ? 32 : 96)) On = false;
    else if (bands >= (On ? 4 : painted ? 20 : 12))
    {
        On = true;
        Quiet = 0;
    }
    else if ((Quiet += bands > 0 ? 1 : 4) > 60) On = false; // after a second, or a quarter with nothing at all
    return On;
}
}

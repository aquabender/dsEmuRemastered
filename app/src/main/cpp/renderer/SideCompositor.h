// Draws the frame of a wide view in place of the core's compositor. The LCDs look as always. Beside
// them the 3D world goes on, with the effects that the 2D engine has on it.
#pragma once

#include "PlatformOGL.h"
#include "SideLines.h"

namespace melonDS { class GLCompositor; }

namespace Twinleaf
{

class SideCompositor
{
public:
    /// The state that goes with a compositor, or null when the current frame has no sides.
    static SideCompositor* For(const melonDS::GLCompositor* owner);
    static void Drop(const melonDS::GLCompositor* owner);

    SideCompositor();
    SideCompositor(const SideCompositor&) = delete;
    SideCompositor& operator=(const SideCompositor&) = delete;
    ~SideCompositor();

    /// Reads both LCDs and selects the program that replaces the core's, or the one for packs.
    void Use(const uint32_t* const screens[2], int scale, bool fullColor);

    /// Call with the picture drawn. Games with 3D on both LCDs draw each of them every other frame
    /// and show a copy in between. Its sides come from here, because the copy has none.
    void Finish(GLuint output, int scale);

private:
    struct Shader
    {
        GLuint Program = 0;
        GLint Scale = -1, Sides = -1;
    };
    struct Screen
    {
        SideSwitch Switch;
        bool Live = false, Shown = false;
        int HiddenLeft = 0, HiddenRight = 0; // the most of all lines
        GLuint Kept = 0;  // the sides of the last live picture
        int KeptScale = 0, KeptLeft = 0, KeptRight = 0;
        int Age = 0;      // frames since then, or 0 if there is none
    };

    Shader Exact, FullColor;
    Screen Screens[2];
    GLuint Lines = 0, Framebuffer = 0;
};

}

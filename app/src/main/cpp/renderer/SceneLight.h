// Adds light to the 3D world that a DS does not have: soft shadows where surfaces meet, also known as ambient occlusion,
// a thin rim of light along the edges of things, and a sun with shadows.
// It works with the depth of the opaque surfaces of a frame, before the see-through ones and before what a game draws flat.

#pragma once

#include <atomic>
#include <string>
#include <vector>

#include "EachLcd.h"
#include "PlatformOGL.h"
#include "SunView.h"

namespace melonDS
{
struct Polygon;
}

namespace Twinleaf
{

class SceneLight
{
public:
    /// How strong the soft shadows are: 0 is off, 1 soft and 2 strong. Any thread may change it.
    static std::atomic<int> Shadows;
    /// The same for the rim light.
    static std::atomic<int> Rim;
    /// The same for the shadows of the sun.
    static std::atomic<int> Sun;

    ~SceneLight();

    /// Whether the frame with these polygons gets light. Without perspective there is no space for it.
    /// The size of its picture is in pixels of the DS, and the LCD that shows it has the number 0 or 1. For the rest, see
    /// SunView.
    bool BeginFrame(const melonDS::Polygon* const* polygons, int count, const melonDS::Polygon* memory, int width, int height, int lcd);

    /// If the frame has a sun, this draws what throws shadows as the sun sees it. It needs the fragment shader of the core
    /// for opaque pixels, with its textures. The caller sets its framebuffer, viewport, program and vertex array again
    /// if this returns true.
    bool DrawSun(const std::string& fragment);

    /// Changes the first color buffer of the framebuffer. The vertex array has two triangles that cover the picture.
    /// The caller sets its own state again: program, vertex array, textures 0 and 1, color masks, depth and stencil
    /// functions.
    void Draw(GLuint framebuffer, GLuint depth, GLuint corners, int width, int height);

private:
    enum { Shade, Smooth, Apply, Programs };

    bool Prepare(int width, int height);
    void PrepareSun(const std::string& fragment);
    void Use(GLuint program) const;
    void DrawShadows();

    GLuint Program[Programs] {};
    /// Shadow and depth, in fewer pixels than the picture. They take turns.
    GLuint Texture[2] {}, Framebuffer[2] {};
    /// What the picture shows before it gets light.
    GLuint Color = 0;
    int Width = 0, Height = 0, Step = 1;
    bool Tried = false, Ready = false;

    int Dark = 0, Bright = 0, Shine = 0;
    ViewDepth Depth;
    /// Half of the view at a distance of 1, to the side and down.
    float View[2] {};
    EachLcd<ViewSamples> Samples;

    EachLcd<SunView> Suns;
    GLuint SunProgram = 0, SunMap = 0, SunFramebuffer = 0;
    /// The surfaces that throw shadows, and the order of their corners.
    std::vector<SunView::Corner> Surfaces;
    GLuint SurfaceArray = 0, SurfaceBuffers[2] {};
    bool SunTried = false;
};

}

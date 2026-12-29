// Adds light to the 3D world that a DS does not have: soft shadows where surfaces meet, also known as ambient occlusion,
// and a thin rim of light along the edges of things.
// It works with the depth of the opaque surfaces of a frame, before the see-through ones and before what a game draws flat.

#pragma once

#include <atomic>

#include "PlatformOGL.h"
#include "ViewDepth.h"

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

    ~SceneLight();

    /// Whether the frame with these polygons gets light. Without perspective there is no space for it.
    bool BeginFrame(const melonDS::Polygon* const* polygons, int count);

    /// Changes the first color buffer of the framebuffer. The caller sets its own state again: program, vertex array,
    /// textures 0 and 1, color masks, depth and stencil functions.
    void Draw(GLuint framebuffer, GLuint depth, int width, int height);

private:
    enum { Shade, Smooth, Apply, Programs };

    bool Prepare(int width, int height);
    void Use(int program) const;
    void DrawShadows();

    GLuint Program[Programs] {};
    /// Shadow and depth, in fewer pixels than the picture. They take turns.
    GLuint Texture[2] {}, Framebuffer[2] {};
    int Width = 0, Height = 0, Step = 1;
    bool Tried = false, Ready = false;

    int Dark = 0, Bright = 0;
    ViewDepth Depth;
};

}

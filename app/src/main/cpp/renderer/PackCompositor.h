// What a pack adds to the core's compositor: 3D at full color depth.
#pragma once

#include "PlatformOGL.h"

namespace melonDS { class GLCompositor; }

namespace Twinleaf
{

class PackCompositor
{
public:
    /// The state that goes with a compositor, or null when it should draw as the core does.
    static PackCompositor* For(const melonDS::GLCompositor* owner);
    static void Drop(const melonDS::GLCompositor* owner);

    PackCompositor();
    PackCompositor(const PackCompositor&) = delete;
    PackCompositor& operator=(const PackCompositor&) = delete;
    ~PackCompositor();

    /// Selects the program that replaces the core's.
    void Use(int scale) const;

private:
    GLuint Program = 0;
    GLint ScaleLocation = -1;
};

}

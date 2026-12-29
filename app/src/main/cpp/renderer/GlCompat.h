// The pinned core targets OpenGL ES 3.2. These helpers let the same renderer run on 3.1,
// which is all the Android simulator offers. On 3.2 they make the calls the core made.
#pragma once

#include <initializer_list>
#include <string>

#include "OpenGLSupport.h"
#include "PlatformOGL.h"
#include <GLES2/gl2ext.h>

namespace Twinleaf::Gl
{

/// Reads the version of the current context. Call once before the other functions.
void Detect();

/// Core shader source, relabeled for the current context. No core shader needs a 3.2 feature.
std::string Source(const std::string& text);

/// Builds a program from shaders that the core does not have. If the graphics chip of this device refuses them, the game
/// goes on without that part, and the reason is kept for TakeProblem.
bool Build(GLuint& program, const std::string& vertex, const std::string& fragment, const char* name,
    const std::initializer_list<melonDS::OpenGL::AttributeTarget>& inputs, const std::initializer_list<melonDS::OpenGL::AttributeTarget>& outputs);

/// Why the last Build failed, or nothing if it did not or if somebody has asked already. Any thread may call this.
std::string TakeProblem();

/// glColorMaski for the two scene buffers, color (0) and attributes (1).
void ColorMaski(GLuint buffer, GLboolean r, GLboolean g, GLboolean b, GLboolean a);

/// Lets every channel of the bound framebuffer's first buffer be written.
void FullColorMask();

/// Attaches level 0 of a 2D texture, or detaches when texture is 0.
void Attach(GLenum attachment, GLuint texture);

/// Largest anisotropy the driver supports, or 1.
float MaxAnisotropy();

}

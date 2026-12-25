#include "GlCompat.h"

#include <EGL/egl.h>
#include <string.h>

namespace Twinleaf::Gl
{

namespace
{
bool Es32;
float Anisotropy = 1;
PFNGLCOLORMASKIPROC IndexedMask;
bool Whole[2] = {true, true};

bool HasExtension(const char* name)
{
    GLint count = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &count);
    for (GLint i = 0; i < count; i++)
    {
        auto extension = reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS, i));
        if (extension && !strcmp(extension, name)) return true;
    }
    return false;
}
}

void Detect()
{
    GLint major = 0, minor = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    Es32 = major > 3 || (major == 3 && minor >= 2);

    IndexedMask = nullptr;
    if (Es32)
        IndexedMask = glColorMaski;
    else if (HasExtension("GL_EXT_draw_buffers_indexed"))
        IndexedMask = reinterpret_cast<PFNGLCOLORMASKIPROC>(eglGetProcAddress("glColorMaskiEXT"));
    else if (HasExtension("GL_OES_draw_buffers_indexed"))
        IndexedMask = reinterpret_cast<PFNGLCOLORMASKIPROC>(eglGetProcAddress("glColorMaskiOES"));

    Anisotropy = 1;
    if (HasExtension("GL_EXT_texture_filter_anisotropic"))
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &Anisotropy);
}

std::string Source(const std::string& text)
{
    const std::string core = "#version 320 es";
    if (Es32 || text.compare(0, core.size(), core) != 0) return text;
    return "#version 310 es" + text.substr(core.size());
}

void ColorMaski(GLuint buffer, GLboolean r, GLboolean g, GLboolean b, GLboolean a)
{
    if (IndexedMask)
    {
        IndexedMask(buffer, r, g, b, a);
        return;
    }

    // Without an indexed mask each buffer is written whole or not at all. Extra writes land in
    // channels nobody reads. The one loss is that translucent pixels keep the fog flag of
    // whatever is behind them.
    Whole[buffer] = r && g;
    const GLenum targets[2] = {
        GLenum(Whole[0] ? GL_COLOR_ATTACHMENT0 : GL_NONE),
        GLenum(Whole[1] ? GL_COLOR_ATTACHMENT1 : GL_NONE),
    };
    glDrawBuffers(2, targets);
}

void FullColorMask()
{
    // The fallback above never narrows the mask itself.
    if (IndexedMask) IndexedMask(0, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
}

void Attach(GLenum attachment, GLuint texture)
{
    glFramebufferTexture2D(GL_FRAMEBUFFER, attachment, GL_TEXTURE_2D, texture, 0);
}

float MaxAnisotropy()
{
    return Anisotropy;
}

}

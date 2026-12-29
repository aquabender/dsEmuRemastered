#include "PackCompositor.h"

#include <memory>
#include <unordered_map>

#include "GlCompat.h"
#include "OpenGLSupport.h"
#include "Platform.h"
#include "TexturePack.h"

namespace Twinleaf
{

using namespace melonDS;

namespace
{
// Never destroyed, so an exiting process makes no OpenGL calls.
auto& Compositors = *new std::unordered_map<const GLCompositor*, std::unique_ptr<PackCompositor>>;

const char* const VertexShader = R"(#version 320 es

in vec2 vPosition;
in vec2 vTexcoord;

smooth out vec2 fTexcoord;

void main()
{
    gl_Position = vec4(vPosition, 0.0, 1.0);
    fTexcoord = vTexcoord;
}
)";

// Follows the core's kCompositorFS_Nearest. That one cuts 3D to the six bits per channel of a
// DS screen, which would show as bands in HD art. Pixels without 3D come out exactly the same.
const char* const FragmentShader = R"(#version 320 es

precision highp float;
precision highp int;
precision highp usampler2D;

uniform uint u3DScale;

uniform usampler2D ScreenTex;
uniform highp sampler2D _3DTex;

smooth in vec2 fTexcoord;

layout(location = 0) out vec4 oColor;

void main()
{
    ivec2 position = ivec2(fTexcoord);
    ivec4 pixel = ivec4(texelFetch(ScreenTex, position, 0));
    ivec4 control = ivec4(texelFetch(ScreenTex, ivec2(256*3, position.y), 0));
    int dispmode = control.b & 0x3;
    int mode = 7;

    vec3 color = vec3(pixel.rgb);
    bool has3D = false;

    if (dispmode == 1)
    {
        ivec4 effect = ivec4(texelFetch(ScreenTex, position + ivec2(512,0), 0));
        mode = effect.a & 0xF;

        if (mode <= 4)
        {
            float xpos = fTexcoord.x + float(control.a - ((control.b & 0x80) * 2));
            float ypos = mod(fTexcoord.y, 192.0);
            vec4 scene = texelFetch(_3DTex, ivec2(vec2(xpos, ypos) * float(u3DScale)), 0).bgra
                       * vec4(63.0, 63.0, 63.0, 31.0);
            has3D = scene.a >= 1.0;

            if (!has3D)
                color = vec3(texelFetch(ScreenTex, position + ivec2(256,0), 0).rgb);
            else if (mode == 4)
                color = mix(color, scene.rgb, (floor(scene.a) + 1.0) / 32.0);
            else if (mode == 1)
                color = min((color * float(effect.g) + scene.rgb * float(effect.b)) / 16.0, 63.0);
            else
            {
                float amount = float(effect.g) / 16.0;
                color = scene.rgb;
                if      (mode == 2) color += (63.0 - color) * amount;
                else if (mode == 3) color -= color * amount;
            }
        }
    }

    if (dispmode != 0)
    {
        int brightmode = control.g >> 6;
        float amount = float(min(control.r & 0x1F, 16));
        if (brightmode == 1)
        {
            vec3 change = (63.0 - color) * amount;
            color += has3D ? change / 16.0 : floor(change / 16.0);
        }
        else if (brightmode == 2)
        {
            vec3 change = color * amount;
            color -= has3D ? change / 16.0 : floor((change + 15.0) / 16.0);
        }
    }

    color = has3D ? color / 63.0 : (color * 4.0 + floor(color / 16.0)) / 255.0;
    oColor = vec4(color.bgr, 1.0);
}
)";
}

PackCompositor* PackCompositor::For(const GLCompositor* owner)
{
    if (!TexturePack::Current()) return nullptr;
    auto& state = Compositors[owner];
    if (!state) state = std::make_unique<PackCompositor>();
    return state->Program ? state.get() : nullptr;
}

void PackCompositor::Drop(const GLCompositor* owner)
{
    Compositors.erase(owner);
}

PackCompositor::PackCompositor()
{
    if (!OpenGL::CompileVertexFragmentProgram(Program, Gl::Source(VertexShader), Gl::Source(FragmentShader),
            "PackCompositor", {{"vPosition", 0}, {"vTexcoord", 1}}, {{"oColor", 0}}))
    {
        Platform::Log(Platform::LogLevel::Error, "HD packs lose some colors because their shader failed to build\n");
        Program = 0;
        return;
    }
    ScaleLocation = glGetUniformLocation(Program, "u3DScale");
    glUseProgram(Program);
    glUniform1i(glGetUniformLocation(Program, "ScreenTex"), 0);
    glUniform1i(glGetUniformLocation(Program, "_3DTex"), 1);
}

PackCompositor::~PackCompositor()
{
    glDeleteProgram(Program);
}

void PackCompositor::Use(int scale) const
{
    glUseProgram(Program);
    glUniform1ui(ScaleLocation, GLuint(scale));
}

}

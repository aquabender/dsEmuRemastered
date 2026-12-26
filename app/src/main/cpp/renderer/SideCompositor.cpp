#include "SideCompositor.h"

#include <algorithm>
#include <memory>
#include <string>
#include <unordered_map>

#include "Recorder.h" // RECORDER
#include "GlCompat.h"
#include "OpenGLSupport.h"
#include "Platform.h"
#include "WideView.h"

namespace Twinleaf
{

using namespace melonDS;
using WideGeometry::Lcd;
using WideGeometry::Side;

namespace
{
// Never destroyed, so an exiting process makes no OpenGL calls.
auto& Compositors = *new std::unordered_map<const GLCompositor*, std::unique_ptr<SideCompositor>>;

constexpr int Height = 192, Gap = 2; // the picture holds both LCDs with two blank lines between them

/// One line of LineTex. Every four bytes are a texel.
struct LineData
{
    SidePixel Left, Right;
    u8 HiddenLeft, HiddenRight, ReachLeft, ReachRight;
};
static_assert(sizeof(LineData) == 7 * sizeof(u32));
constexpr int LineUnit = 3;          // units 0 to 2 are taken by the 2D layers, the 3D picture and packs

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

// On the LCD this follows the core's kCompositorFS_Nearest, or the shader in PackCompositor.cpp for
// packs, which keeps the full color depth of 3D.
const char* const FragmentShader = R"(
precision highp float;
precision highp int;
precision highp usampler2D;

uniform uint u3DScale;
uniform uvec2 Sides;

uniform usampler2D ScreenTex;
uniform highp sampler2D _3DTex;
uniform usampler2D LineTex;

smooth in vec2 fTexcoord;

layout(location = 0) out vec4 oColor;

const float Side = 43.0;

void main()
{
    // In DS pixels, counted from the left border of the LCD.
    float x = fTexcoord.x * (342.0 / 256.0) - Side;
    int line = int(fTexcoord.y);
    bool wide = Sides[line / 192] != 0u;
    // Beside an LCD without sides its border goes on, because smoothing filters look there.
    if (!wide) x = clamp(x, 0.0, 256.0 - 0.5 / float(u3DScale));
    int column = int(floor(x));
    // A window may hide a few pixels at the border. The sides start there.
    ivec4 ends = wide ? ivec4(texelFetch(LineTex, ivec2(6, line), 0)) : ivec4(0);
    bool left = column < ends.x, beside = left || column > 255 - ends.y;

    ivec4 control = ivec4(texelFetch(ScreenTex, ivec2(256*3, line), 0));
    int dispmode = control.b & 0x3;
    // A game can shift the 3D layer.
    float at = x + float(control.a - ((control.b & 0x80) * 2));
    int mode = 7;
    ivec4 top, below, effect;
    if (beside)
    {
        int texel = left ? 0 : 3;
        top = ivec4(texelFetch(LineTex, ivec2(texel, line), 0));
        below = ivec4(texelFetch(LineTex, ivec2(texel + 1, line), 0));
        effect = ivec4(texelFetch(LineTex, ivec2(texel + 2, line), 0));
        mode = effect.a & 0xF;
        if (mode != 7 && (at < -float(ends.z) || at >= 256.0 + float(ends.w)))
        {
            // A picture hides the world on the LCD and ends here.
            top = ivec4(0);
            mode = 7;
        }
        if (mode != 7)
        {
            // Behind the 3D world the 2D layers go on like in a mirror, except for what is in front.
            ivec2 mirror = ivec2(left ? 2 * ends.x - 1 - column : 511 - 2 * ends.y - column, line);
            ivec4 found = ivec4(texelFetch(ScreenTex, mirror + ivec2(512,0), 0));
            int other = found.a & 0xF;
            if (other <= 4 && (other != 1 || (effect.a & 0x10) != 0))
            {
                top = ivec4(texelFetch(ScreenTex, mirror, 0));
                below = ivec4(texelFetch(ScreenTex, mirror + ivec2(256,0), 0));
                effect = found;
                mode = other;
            }
        }
    }
    else
    {
        top = ivec4(texelFetch(ScreenTex, ivec2(column, line), 0));
        if (dispmode == 1)
        {
            below = ivec4(texelFetch(ScreenTex, ivec2(column + 256, line), 0));
            effect = ivec4(texelFetch(ScreenTex, ivec2(column + 512, line), 0));
            mode = effect.a & 0xF;
        }
    }

    vec4 scene = vec4(0.0);
    if (mode <= 4)
    {
        // What comes in from beside the LCD is only right with sides.
        float reach = wide ? Side : 0.0;
        if (at >= -reach && at < 256.0 + reach)
            scene = texelFetch(_3DTex, ivec2(vec2(at + Side, mod(fTexcoord.y, 192.0)) * float(u3DScale)), 0).bgra
                  * vec4(63.0, 63.0, 63.0, 31.0);
    }

#ifdef FULL_COLOR
    vec3 color = vec3(top.rgb);
    bool has3D = scene.a >= 1.0;
    if (mode <= 4)
    {
        if (!has3D)
            color = vec3(below.rgb);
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
#else
    ivec3 pixel = top.rgb;
    ivec4 scene6 = ivec4(scene);
    if (mode <= 4)
    {
        if (scene6.a <= 0)
            pixel = below.rgb;
        else if (mode == 4)
        {
            int eva = (scene6.a & 0x1F) + 1;
            pixel = min((scene6.rgb * eva + pixel * (32 - eva) + 0x10) >> 5, 0x3F);
        }
        else if (mode == 1)
            pixel = min((pixel * effect.g + scene6.rgb * effect.b + 0x8) >> 4, 0x3F);
        else
        {
            pixel = scene6.rgb;
            if      (mode == 2) pixel += ((0x3F - pixel) * effect.g + 0x8) >> 4;
            else if (mode == 3) pixel -= (pixel * effect.g + 0x7) >> 4;
        }
    }
    if (dispmode != 0)
    {
        int brightmode = control.g >> 6;
        int amount = min(control.r & 0x1F, 16);
        if      (brightmode == 1) pixel += ((0x3F - pixel) * amount) >> 4;
        else if (brightmode == 2) pixel -= (pixel * amount + 0xF) >> 4;
    }
    pixel <<= 2;
    pixel |= pixel >> 6;
    vec3 color = vec3(pixel) / 255.0;
#endif
    oColor = vec4(color.bgr, 1.0);
}
)";
}

SideCompositor* SideCompositor::For(const GLCompositor* owner)
{
    if (!WideView::Frame().Wide)
    {
        // Start afresh when the sides come back.
        if (const auto known = Compositors.find(owner); known != Compositors.end())
            for (Screen& screen : known->second->Screens)
            {
                screen.Switch = {};
                screen.Age = 0;
            }
        return nullptr;
    }
    auto& state = Compositors[owner];
    if (!state) state = std::make_unique<SideCompositor>();
    if (state->Exact.Program && state->FullColor.Program) return state.get();
    Platform::Log(Platform::LogLevel::Error, "The wide view is off because its shaders failed to build\n");
    WideView::GiveUp();
    return nullptr;
}

void SideCompositor::Drop(const GLCompositor* owner)
{
    Compositors.erase(owner);
}

SideCompositor::SideCompositor()
{
    const auto build = [](Shader& shader, const char* setting)
    {
        if (!OpenGL::CompileVertexFragmentProgram(shader.Program, Gl::Source(VertexShader),
                Gl::Source(std::string("#version 320 es\n") + setting + FragmentShader),
                "SideCompositor", {{"vPosition", 0}, {"vTexcoord", 1}}, {{"oColor", 0}}))
        {
            shader.Program = 0;
            return;
        }
        shader.Scale = glGetUniformLocation(shader.Program, "u3DScale");
        shader.Sides = glGetUniformLocation(shader.Program, "Sides");
        glUseProgram(shader.Program);
        glUniform1i(glGetUniformLocation(shader.Program, "ScreenTex"), 0);
        glUniform1i(glGetUniformLocation(shader.Program, "_3DTex"), 1);
        glUniform1i(glGetUniformLocation(shader.Program, "LineTex"), LineUnit);
    };
    build(Exact, "");
    build(FullColor, "#define FULL_COLOR\n");

    glGenFramebuffers(1, &Framebuffer);
    glActiveTexture(GL_TEXTURE0 + LineUnit);
    glGenTextures(1, &Lines);
    glBindTexture(GL_TEXTURE_2D, Lines);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8UI, sizeof(LineData) / sizeof(u32), Height * 2);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

SideCompositor::~SideCompositor()
{
    glDeleteProgram(Exact.Program);
    glDeleteProgram(FullColor.Program);
    glDeleteFramebuffers(1, &Framebuffer);
    glDeleteTextures(1, &Lines);
    for (const Screen& screen : Screens) glDeleteTextures(1, &screen.Kept);
}

void SideCompositor::Use(const u32* const screens[2], int scale, bool fullColor)
{
    LineData lines[Height * 2];
    for (int i = 0; i < 2; i++)
    {
        SideLine read[Height];
        for (int y = 0; y < Height; y++) read[y] = ReadSides(screens[i] + y * (Lcd * 3 + 1));
        EndBoxes(read, Height);

        int live = 0, open = 0, painted = 0;
        Screens[i].HiddenLeft = Screens[i].HiddenRight = 0;
        for (int y = 0; y < Height; y++)
        {
            const SideEnd &left = read[y].Left, &right = read[y].Right;
            const WideGeometry::Reach reach = WideView::Frame().Reaches[y];
            lines[i * Height + y] = {left.Pixel, right.Pixel, left.Hidden, right.Hidden, u8(reach.Left), u8(reach.Right)};
            Screens[i].HiddenLeft = std::max<int>(Screens[i].HiddenLeft, left.Hidden);
            Screens[i].HiddenRight = std::max<int>(Screens[i].HiddenRight, right.Hidden);
            live += read[y].Live;
            open += left.Open + right.Open;
            painted += read[y].Painted;
        }
        Screens[i].Live = live > 0;
        Screens[i].Shown = live > 0 && Screens[i].Switch.Update(open, WideView::Frame().Bands, painted > Height / 2);
        Recorder::Lines(screens, i, open, painted, Screens[i].Shown); // RECORDER
    }

    glActiveTexture(GL_TEXTURE0 + LineUnit);
    glBindTexture(GL_TEXTURE_2D, Lines);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, sizeof(LineData) / sizeof(u32), Height * 2, GL_RGBA_INTEGER, GL_UNSIGNED_BYTE, lines);

    const Shader& shader = fullColor ? FullColor : Exact;
    glUseProgram(shader.Program);
    glUniform1ui(shader.Scale, GLuint(scale));
    glUniform2ui(shader.Sides, Screens[0].Shown, Screens[1].Shown);
}

void SideCompositor::Finish(GLuint output, int scale)
{
    // With the few pixels of the LCD that a window can hide at its border.
    constexpr int Extra = SideEnd::MaxHidden;
    const int width = (Side + Extra) * scale, height = Height * scale, far = (Side + Lcd - Extra) * scale;
    glActiveTexture(GL_TEXTURE0 + LineUnit);
    for (int i = 0; i < 2; i++)
    {
        Screen& screen = Screens[i];
        const int top = i * (Height + Gap) * scale;
        if (screen.Live)
        {
            screen.Age = 0;
            if (!screen.Shown || !WideView::Frame().Captured) continue;

            // The next frame may show a copy of this picture, without sides.
            if (!screen.Kept) glGenTextures(1, &screen.Kept);
            glBindTexture(GL_TEXTURE_2D, screen.Kept);
            if (screen.KeptScale != scale)
            {
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2 * width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                screen.KeptScale = scale;
            }
            glBindFramebuffer(GL_READ_FRAMEBUFFER, output);
            glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, top, width, height);
            glCopyTexSubImage2D(GL_TEXTURE_2D, 0, width, 0, far, top, width, height);
            screen.KeptLeft = screen.HiddenLeft;
            screen.KeptRight = screen.HiddenRight;
            screen.Age = 1;
        }
        else if (screen.Age > 0 && screen.Age <= 6 && screen.KeptScale == scale && Screens[1 - i].Live)
        {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, Framebuffer);
            glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, screen.Kept, 0);
            const int left = (Side + screen.KeptLeft) * scale, skip = (Extra - screen.KeptRight) * scale;
            glBlitFramebuffer(0, 0, left, height, 0, top, left, top + height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            glBlitFramebuffer(width + skip, 0, 2 * width, height, far + skip, top, far + width, top + height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            screen.Shown = true;
            screen.Age++;
        }
        else screen.Age = 0;
    }
    { GLint now; glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &now); glBindFramebuffer(GL_READ_FRAMEBUFFER, output); Recorder::Picture((Lcd + 2 * Side) * scale, (Height * 2 + Gap) * scale); glBindFramebuffer(GL_READ_FRAMEBUFFER, now); } // RECORDER
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glActiveTexture(GL_TEXTURE1);
    WideView::OnSides(Screens[0].Shown, Screens[1].Shown);
}

}

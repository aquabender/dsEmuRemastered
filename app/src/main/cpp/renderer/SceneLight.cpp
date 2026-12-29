#include "SceneLight.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "GlCompat.h"
#include "OpenGLSupport.h"
#include "Platform.h"

namespace Twinleaf
{

using namespace melonDS;

std::atomic<int> SceneLight::Shadows = 0;
std::atomic<int> SceneLight::Rim = 0;

namespace
{
/// How far a shadow reaches, in pixels of the DS.
constexpr float Reach = 14;
/// Half of the view at a distance of 1, from the middle to the upper edge. A game does not have to say this, and any
/// lens from a wide to a narrow one gives nearly the same shadows.
constexpr float Lens = 0.4f;
constexpr int Places = 12;
/// Where the rim light comes from, seen by the player: from above and a little from the left. Its width is in pixels of
/// the DS. The renderer has the upper line of the picture first.
constexpr float RimWay[2] = {-0.5f, -0.87f}, RimWidth = 1.5f;

const char* Header = R"(#version 320 es
precision highp float;
precision highp int;

uniform highp sampler2D Depth;
uniform sampler2D Shadow;
// The size of the picture, how many of its pixels one pixel of the shadows stands for, and an axis for the second pass.
uniform ivec4 uSize;
// Turns depth into distance.
uniform vec3 uDepth;
)";

const char* Common = R"(
// One divided by the distance. Over an even surface, it changes evenly from pixel to pixel.
float Near(float depth)
{
    return uDepth.z > 0.0 ? 1.0 / max(depth * 4096.0, 0.000001) : max(uDepth.x + depth * uDepth.y, 0.000001);
}

vec4 Pack(float shadow, float depth)
{
    uint whole = uint(depth * 16777215.0 + 0.5);
    return vec4(shadow, vec3(whole >> 16, whole >> 8 & 255u, whole & 255u) / 255.0);
}

float DepthOf(vec4 texel)
{
    return dot(floor(texel.gba * 255.0 + 0.5), vec3(65536.0, 256.0, 1.0)) / 16777215.0;
}

// How well a place fits to what is expected there, if both belong to the same surface.
float Fits(float near, float expected)
{
    return max(1.0 - abs(near - expected) / (expected * 0.04), 0.0);
}
)";

const char* VertexShader = R"(#version 320 es
void main()
{
    gl_Position = vec4(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0, 0.0, 1.0);
}
)";

const char* ShadeShader = R"(
uniform vec4 uView;  // half of the view at a distance of 1, reach in pixels, strength
uniform vec2 uPlaces[12];
out vec4 oColor;

const int Turns[16] = int[16](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);

vec3 Place(ivec2 at)
{
    at = clamp(at, ivec2(0), uSize.xy - 1);
    vec2 view = (vec2(at) + 0.5) / vec2(uSize.xy) * 2.0 - 1.0;
    return vec3(view * uView.xy, 1.0) / Near(texelFetch(Depth, at, 0).r);
}

// The neighbor with the smaller step lies on the same surface.
vec3 Along(vec3 here, ivec2 at, ivec2 way)
{
    vec3 next = Place(at + way) - here, last = here - Place(at - way);
    return abs(next.z) < abs(last.z) ? next : last;
}

void main()
{
    ivec2 at = min(ivec2(gl_FragCoord.xy) * uSize.z + uSize.z / 2, uSize.xy - 1);
    float depth = texelFetch(Depth, at, 0).r;
    oColor = Pack(1.0, depth);
    // Nothing is there. The DS clears its depth to the last of 16777216 steps.
    if (depth > 0.9999998) return;

    vec3 here = Place(at);
    int side = uSize.z + 1;
    vec3 up = cross(Along(here, at, ivec2(side, 0)), Along(here, at, ivec2(0, side)));
    up = normalize(dot(up, here) > 0.0 ? -up : up);

    float reach = uView.z / float(uSize.y) * 2.0 * uView.y * here.z;
    ivec2 cell = ivec2(gl_FragCoord.xy) & 3;
    float angle = float(Turns[cell.y * 4 + cell.x]) / 16.0 * 6.2831853;
    mat2 turn = mat2(cos(angle), sin(angle), -sin(angle), cos(angle));
    float dark = 0.0;
    for (int i = 0; i < 12; i++)
    {
        vec3 way = (Place(at + ivec2(round(turn * uPlaces[i] * uView.z))) - here) / reach;
        float apart = dot(way, way);
        float near = max(1.0 - apart, 0.0);
        // Depth has steps, so nothing counts that only stands out a little.
        dark += near * near * near * max((dot(way, up) - 0.03) / (apart + 0.0001), 0.0);
    }
    oColor.r = clamp(1.0 - uView.w * dark * 5.0 / 12.0, 0.0, 1.0);
}
)";

// The places turn from pixel to pixel and repeat after four. So the mean of four on each axis has all of them.
const char* SmoothShader = R"(
out vec4 oColor;

void main()
{
    ivec2 at = ivec2(gl_FragCoord.xy), last = textureSize(Shadow, 0) - 1;
    ivec2 way = uSize.w == 0 ? ivec2(1, 0) : ivec2(0, 1);
    vec4 texels[4];
    float near[4];
    for (int i = 0; i < 4; i++)
    {
        texels[i] = texelFetch(Shadow, clamp(at + way * (i - 1), ivec2(0), last), 0);
        near[i] = Near(DepthOf(texels[i]));
    }
    // The smaller step is the one that stays on the surface.
    float before = near[1] - near[0], after = near[2] - near[1];
    float slope = abs(before) < abs(after) ? before : after;
    float sum = 0.0, weights = 0.0;
    for (int i = 0; i < 4; i++)
    {
        float weight = Fits(near[i], max(near[1] + slope * float(i - 1), 0.000001));
        sum += texels[i].r * weight;
        weights += weight;
    }
    oColor = vec4(sum / weights, texels[1].gba);
}
)";

const char* ApplyShader = R"(
uniform vec4 uRim;  // the way to the light, as long as the rim is wide, its strength, and whether there are shadows
out vec4 oColor;

float NearAt(ivec2 at)
{
    return Near(texelFetch(Depth, clamp(at, ivec2(0), uSize.xy - 1), 0).r);
}

// How much of the way from a place leads out of the surface, to something far behind it.
float Open(ivec2 at, float near, vec2 way)
{
    // A blade of grass or a leaf is all rim, so it gets none.
    float solid = clamp(2.0 - (near - NearAt(at - ivec2(round(way * 1.5)))) / (near * 0.05), 0.0, 1.0);
    if (solid == 0.0) return 0.0;
    float open = 0.0;
    for (int i = 1; i <= 4; i++)
    {
        ivec2 far = ivec2(round(way * float(i) * 0.25));
        // A floor goes on into the distance too, but evenly.
        float expected = min(near * 2.0 - NearAt(at - far), near);
        open += clamp((expected - NearAt(at + far)) / (near * 0.08) - 0.5, 0.0, 1.0);
    }
    return open * 0.25 * solid;
}

float Shadows(float near)
{
    // The second pass took one pixel before and two after each one, so its result lies half a pixel further.
    vec2 place = gl_FragCoord.xy / float(uSize.z) - 1.0;
    ivec2 corner = ivec2(floor(place)), last = textureSize(Shadow, 0) - 1;
    vec2 part = place - vec2(corner);
    float sum = 0.0, weights = 0.0;
    for (int i = 0; i < 4; i++)
    {
        ivec2 next = ivec2(i & 1, i >> 1);
        vec4 texel = texelFetch(Shadow, clamp(corner + next, ivec2(0), last), 0);
        vec2 close = mix(1.0 - part, part, vec2(next));
        // Something too thin for the smaller picture takes what is around it.
        float weight = (close.x * close.y + 0.001) * (Fits(Near(DepthOf(texel)), near) + 0.001);
        sum += texel.r * weight;
        weights += weight;
    }
    return sum / weights;
}

void main()
{
    ivec2 at = ivec2(gl_FragCoord.xy);
    float depth = texelFetch(Depth, at, 0).r, near = Near(depth), rim = 0.0;
    if (uRim.z > 0.0 && depth < 0.9999998)
    {
        // From three sides, so that an edge gets less light the more it turns away.
        const mat2 turn = mat2(0.574, 0.819, -0.819, 0.574);
        rim = Open(at, near, uRim.xy) * 0.4 + (Open(at, near, turn * uRim.xy) + Open(at, near, uRim.xy * turn)) * 0.3;
    }
    // The light is added to the color and the shadow multiplies it, see the blending.
    oColor = vec4(vec3(1.0, 0.97, 0.9) * rim * uRim.z, uRim.w > 0.0 ? Shadows(near) : 1.0);
}
)";
}

SceneLight::~SceneLight()
{
    for (const GLuint program : Program)
        if (program) glDeleteProgram(program);
    glDeleteFramebuffers(2, Framebuffer);
    glDeleteTextures(2, Texture);
}

bool SceneLight::BeginFrame(const melonDS::Polygon* const* polygons, int count)
{
    Dark = Shadows;
    Bright = Rim;
    if (Dark <= 0 && Bright <= 0) return false;
    const auto found = ViewDepth::Find(polygons, count);
    if (!found) return false;
    Depth = *found;
    return true;
}

bool SceneLight::Prepare(int width, int height)
{
    if (!Tried)
    {
        Tried = true;
        const char* parts[Programs] = {ShadeShader, SmoothShader, ApplyShader};
        Ready = true;
        for (int i = 0; i < Programs && Ready; i++)
        {
            Ready = OpenGL::CompileVertexFragmentProgram(Program[i], Gl::Source(VertexShader), Gl::Source(std::string(Header) + Common + parts[i]),
                "SceneLight", {}, {{"oColor", 0}});
            if (!Ready) break;
            glUseProgram(Program[i]);
            glUniform1i(glGetUniformLocation(Program[i], "Depth"), 0);
            glUniform1i(glGetUniformLocation(Program[i], "Shadow"), 1);
        }
        if (!Ready) Platform::Log(Platform::LogLevel::Error, "There is no light because its shaders failed to build\n");
        else
        {
            // A spiral, so that the places are spread over all directions and distances.
            float places[Places][2];
            for (int i = 0; i < Places; i++)
            {
                const float far = (i + 0.5f) / Places, angle = far * 7 * 2 * float(M_PI);
                places[i][0] = far * std::cos(angle);
                places[i][1] = far * std::sin(angle);
            }
            glUseProgram(Program[Shade]);
            glUniform2fv(glGetUniformLocation(Program[Shade], "uPlaces"), Places, places[0]);
            glGenTextures(2, Texture);
            glGenFramebuffers(2, Framebuffer);
        }
    }
    if (!Ready) return false;
    if (width == Width && height == Height) return true;

    Width = width;
    Height = height;
    // The shadows are soft, so 384 to 576 lines are enough for them.
    Step = std::max(height / 384, 1);
    for (int i = 0; i < 2; i++)
    {
        glBindTexture(GL_TEXTURE_2D, Texture[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (width + Step - 1) / Step, (height + Step - 1) / Step, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        for (const GLenum filter : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, filter, GL_NEAREST);
        for (const GLenum wrap : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glTexParameteri(GL_TEXTURE_2D, wrap, GL_CLAMP_TO_EDGE);
        glBindFramebuffer(GL_FRAMEBUFFER, Framebuffer[i]);
        Gl::Attach(GL_COLOR_ATTACHMENT0, Texture[i]);
    }
    return true;
}

void SceneLight::Use(int program) const
{
    glUseProgram(Program[program]);
    glUniform4i(glGetUniformLocation(Program[program], "uSize"), Width, Height, Step, 0);
    glUniform3f(glGetUniformLocation(Program[program], "uDepth"), Depth.Start, Depth.Slope, Depth.Straight ? 1.f : 0.f);
}

void SceneLight::Draw(GLuint framebuffer, GLuint depth, int width, int height)
{
    glActiveTexture(GL_TEXTURE1);
    if (!Prepare(width, height)) return;

    glBindVertexArray(0);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, depth);
    glActiveTexture(GL_TEXTURE1);

    if (Dark > 0) DrawShadows();

    // The last pass reads the depth of the picture that it draws into, so that must not be attached meanwhile.
    glViewport(0, 0, width, height);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    Gl::Attach(GL_DEPTH_STENCIL_ATTACHMENT, 0);
    glBindTexture(GL_TEXTURE_2D, Texture[0]);
    Gl::ColorMaski(0, GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
    Gl::ColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    // Light is added where there is still room for it, so that nothing gets brighter than white.
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(GL_ONE_MINUS_DST_COLOR, GL_SRC_ALPHA, GL_ZERO, GL_ONE);
    Use(Apply);
    const float rim = RimWidth * height / 192;
    glUniform4f(glGetUniformLocation(Program[Apply], "uRim"), RimWay[0] * rim, RimWay[1] * rim, Bright > 1 ? 0.5f : Bright > 0 ? 0.25f : 0.f, Dark > 0 ? 1.f : 0.f);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    Gl::Attach(GL_DEPTH_STENCIL_ATTACHMENT, depth);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_STENCIL_TEST);
}

void SceneLight::DrawShadows()
{
    glViewport(0, 0, (Width + Step - 1) / Step, (Height + Step - 1) / Step);
    glBindFramebuffer(GL_FRAMEBUFFER, Framebuffer[0]);
    Gl::FullColorMask();
    glBindTexture(GL_TEXTURE_2D, 0);
    Use(Shade);
    glUniform4f(glGetUniformLocation(Program[Shade], "uView"), Lens * Width / Height, Lens, Reach * Height / 192, Dark > 1 ? 1.6f : 0.9f);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    Use(Smooth);
    for (int axis = 0; axis < 2; axis++)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, Framebuffer[1 - axis]);
        glBindTexture(GL_TEXTURE_2D, Texture[axis]);
        glUniform4i(glGetUniformLocation(Program[Smooth], "uSize"), Width, Height, Step, axis);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
}

}

#include "SceneLight.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>

#include "GlCompat.h"
#include "OpenGLSupport.h"
#include "Platform.h"

namespace Twinleaf
{

using namespace melonDS;

std::atomic<int> SceneLight::Shadows = 0;
std::atomic<int> SceneLight::Rim = 0;
std::atomic<int> SceneLight::Sun = 0;

namespace
{
/// How far a shadow reaches, in pixels of the DS.
constexpr float Reach = 14;
/// Half of the view at a distance of 1, from the middle to the upper edge. A game does not have to say this, and any
/// lens from a wide to a narrow one gives nearly the same shadows.
constexpr float Lens = 0.4f;
constexpr int Places = 12;
/// The picture from the sun has this many texels on both axes. Its unit is one that nobody else uses.
constexpr int SunSize = SunView::Texels, SunUnit = 5;
/// Where the rim light comes from, seen by the player: from above and a little from the left. Its width is in pixels of
/// the DS. The renderer has the upper line of the picture first.
constexpr float RimWay[2] = {-0.5f, -0.87f}, RimWidth = 2;

const char* Header = R"(#version 320 es
precision highp float;
precision highp int;

// Turns depth into distance.
uniform vec3 uDepth;
// Turn a place in front of the player into one seen from the sun.
uniform vec4 uSun[3];

// One divided by the distance. Over an even surface, it changes evenly from pixel to pixel.
float Near(float depth)
{
    return uDepth.z > 0.0 ? 1.0 / max(depth * 4096.0, 0.000001) : max(uDepth.x + depth * uDepth.y, 0.000001);
}

vec3 FromSun(vec3 place)
{
    return vec3(dot(uSun[0], vec4(place, 1.0)), dot(uSun[1], vec4(place, 1.0)), dot(uSun[2], vec4(place, 1.0)));
}
)";

const char* Common = R"(
uniform highp sampler2D Depth;
uniform sampler2D Shadow;
// The size of the picture, how many of its pixels one pixel of the shadows stands for, and an axis for the second pass.
uniform ivec4 uSize;

// How much light the corners leave, how much a surface faces the sun, and how near it is. That has a wide range, so
// its logarithm is kept.
vec4 Pack(vec2 light, float near)
{
    uint whole = uint(clamp((log2(near) + 20.0) / 28.0, 0.0, 1.0) * 65535.0 + 0.5);
    return vec4(light, vec2(whole >> 8, whole & 255u) / 255.0);
}

float NearOf(vec4 texel)
{
    return exp2(dot(floor(texel.ba * 255.0 + 0.5), vec2(256.0, 1.0)) / 65535.0 * 28.0 - 20.0);
}

// How well a place fits to what is expected there, if both belong to the same surface.
float Fits(float near, float expected)
{
    return max(1.0 - abs(near - expected) / (expected * 0.04), 0.0);
}
)";

const char* VertexShader = R"(#version 320 es
in vec2 vPosition;

void main()
{
    gl_Position = vec4(vPosition, 0.0, 1.0);
}
)";
/// Two triangles cover the picture. The simulator of Android draws nothing without a list of corners.
constexpr int Corners = 6;

const char* ShadeShader = R"(
uniform vec4 uView;  // half of the view at a distance of 1, reach in pixels, how much light a corner can lose
uniform vec4 uToSun;  // the direction, and whether there is a sun
uniform vec2 uPlaces[12];
out vec4 oColor;

const int Turns[16] = int[16](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);

vec3 Place(ivec2 at)
{
    at = clamp(at, ivec2(0), uSize.xy - 1);
    vec2 view = (vec2(at) + 0.5) / vec2(uSize.xy) * 2.0 - 1.0;
    return vec3(view * uView.xy, 1.0) / Near(texelFetch(Depth, at, 0).r);
}

// The neighbor with the smaller step lies on the same surface. The edge of the picture only has one.
vec3 Along(vec3 here, ivec2 at, ivec2 way)
{
    vec3 next = Place(at + way) - here, last = here - Place(at - way);
    if (any(lessThan(at - way, ivec2(0)))) return next;
    if (any(greaterThanEqual(at + way, uSize.xy))) return last;
    return abs(next.z) < abs(last.z) ? next : last;
}

void main()
{
    ivec2 at = min(ivec2(gl_FragCoord.xy) * uSize.z + uSize.z / 2, uSize.xy - 1);
    float depth = texelFetch(Depth, at, 0).r;
    oColor = Pack(vec2(1.0), Near(depth));
    // Nothing is there. The DS clears its depth to the last of 16777216 steps.
    if (depth > 0.9999998) return;

    vec3 here = Place(at);
    int side = uSize.z + 1;
    vec3 up = cross(Along(here, at, ivec2(side, 0)), Along(here, at, ivec2(0, side)));
    up = normalize(dot(up, here) > 0.0 ? -up : up);
    if (uToSun.w > 0.0) oColor.g = smoothstep(0.0, 0.3, dot(up, uToSun.xyz));
    if (uView.w == 0.0) return;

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
        // Depth has steps, so nothing counts that only stands out a little. A picture on a wall does not either.
        dark += near * near * near * max((dot(way, up) - 0.03) / (apart + 0.02), 0.0);
    }
    oColor.r = 1.0 - uView.w * (1.0 - exp(-dark * 0.6));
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
        near[i] = NearOf(texels[i]);
    }
    // The smaller step is the one that stays on the surface.
    float before = near[1] - near[0], after = near[2] - near[1];
    float slope = abs(before) < abs(after) ? before : after;
    vec2 sum = vec2(0.0);
    float weights = 0.0;
    for (int i = 0; i < 4; i++)
    {
        float weight = Fits(near[i], max(near[1] + slope * float(i - 1), 0.000001));
        sum += texels[i].rg * weight;
        weights += weight;
    }
    oColor = vec4(sum / weights, texels[1].ba);
}
)";

const char* ApplyShader = R"(
uniform vec4 uRim;  // the way to the light, as long as the rim is wide, its strength, and whether there are shadows
uniform vec4 uShine;  // half of the view at a distance of 1, how dark the shadows of the sun are, how soft their edges
uniform float uEnd;  // the distance where they end
uniform highp sampler2DShadow SunMap;
out vec4 oColor;

float NearAt(ivec2 at)
{
    return Near(texelFetch(Depth, clamp(at, ivec2(0), uSize.xy - 1), 0).r);
}

// How much of the way from a place leads out of the surface, to something far behind it.
float Open(ivec2 at, float near, vec2 way)
{
    // A blade of grass or a leaf is all rim, so it gets none.
    float solid = clamp(2.0 - (near - NearAt(at - ivec2(round(way * 1.5)))) / (near * 0.015), 0.0, 1.0);
    if (solid == 0.0) return 0.0;
    float open = 0.0;
    for (int i = 1; i <= 4; i++)
    {
        ivec2 far = ivec2(round(way * float(i) * 0.25));
        // A floor goes on into the distance too, but evenly.
        float expected = min(near * 2.0 - NearAt(at - far), near);
        open += clamp((expected - NearAt(at + far)) / (near * 0.03) - 0.7, 0.0, 1.0);
    }
    return open * 0.25 * solid;
}

// How much of the sun arrives at a place.
float Lit(ivec2 at, float near)
{
    vec2 view = (vec2(at) + 0.5) / vec2(uSize.xy) * 2.0 - 1.0;
    vec3 place = FromSun(vec3(view * uShine.xy, 1.0) / near) * 0.5 + 0.5;
    if (clamp(place, 0.0, 1.0) != place) return 1.0;
    float sum = 0.0;
    for (int y = -1; y < 2; y++)
        for (int x = -1; x < 2; x++) sum += texture(SunMap, vec3(place.xy + vec2(x, y) * uShine.w, place.z));
    return mix(1.0, sum / 9.0, clamp((near * uEnd - 1.0) * 4.0, 0.0, 1.0));
}

vec2 Shadows(float near)
{
    // The second pass took one pixel before and two after each one, so its result lies half a pixel further.
    vec2 place = gl_FragCoord.xy / float(uSize.z) - 1.0;
    ivec2 corner = ivec2(floor(place)), last = textureSize(Shadow, 0) - 1;
    vec2 part = place - vec2(corner);
    vec2 sum = vec2(0.0);
    float weights = 0.0;
    for (int i = 0; i < 4; i++)
    {
        ivec2 next = ivec2(i & 1, i >> 1);
        vec4 texel = texelFetch(Shadow, clamp(corner + next, ivec2(0), last), 0);
        vec2 close = mix(1.0 - part, part, vec2(next));
        // Something too thin for the smaller picture takes what is around it.
        float weight = (close.x * close.y + 0.001) * (Fits(NearOf(texel), near) + 0.001);
        sum += texel.rg * weight;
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
        rim = smoothstep(0.0, 0.8, rim);
    }
    vec2 light = uRim.w > 0.0 ? Shadows(near) : vec2(1.0);
    // What faces away from the sun stays as the game shows it. A game has light of its own for that.
    if (uShine.z > 0.0) light.r *= 1.0 - uShine.z * (1.0 - Lit(at, near)) * light.g;
    // The light is added to the color and the shadow multiplies it, see the blending.
    oColor = vec4(vec3(1.0, 0.97, 0.9) * rim * uRim.z, light.r);
}
)";
}

namespace
{
// Draws a surface as the sun sees it. The rest comes from the core, so that the holes of a texture stay holes.
const char* SunVertexShader = R"(
in vec3 vPlace;
in ivec2 vTexcoord;
in ivec3 vPolygonAttr;

smooth out vec4 fColor;
smooth out vec2 fTexcoord;
flat out ivec3 fPolygonAttr;

void main()
{
    gl_Position = vec4(FromSun(vPlace), 1.0);
    fColor = vec4(1.0);
    fTexcoord = vec2(vTexcoord) / 16.0;
    fPolygonAttr = vPolygonAttr;
}
)";
}

SceneLight::~SceneLight()
{
    if (SunProgram) glDeleteProgram(SunProgram);
    glDeleteFramebuffers(1, &SunFramebuffer);
    glDeleteTextures(1, &SunMap);
    glDeleteVertexArrays(1, &SurfaceArray);
    glDeleteBuffers(2, SurfaceBuffers);
    for (const GLuint program : Program)
        if (program) glDeleteProgram(program);
    glDeleteFramebuffers(2, Framebuffer);
    glDeleteTextures(2, Texture);
}

bool SceneLight::BeginFrame(const melonDS::Polygon* const* polygons, int count, const melonDS::Polygon* memory, int width, int height)
{
    Dark = Shadows;
    Bright = Rim;
    Shine = Sun;
    SunView::Watch(Shine > 0);
    if (Shine <= 0) FromSun.Forget();
    else if (!SunView::Knows()) Shine = 0;
    if (Dark <= 0 && Bright <= 0 && Shine <= 0) return false;
    const auto found = ViewDepth::Find(polygons, count);
    if (!found) return false;
    Depth = *found;
    View[0] = Lens * width / height;
    View[1] = Lens;
    if (Shine > 0 && !FromSun.Find(polygons, count, memory, width, height)) Shine = 0;
    if (Shine > 0) std::copy_n(FromSun.Lens, 2, View);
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
                "SceneLight", {{"vPosition", 0}}, {{"oColor", 0}});
            if (!Ready) break;
            glUseProgram(Program[i]);
            glUniform1i(glGetUniformLocation(Program[i], "Depth"), 0);
            glUniform1i(glGetUniformLocation(Program[i], "Shadow"), 1);
            glUniform1i(glGetUniformLocation(Program[i], "SunMap"), SunUnit);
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

void SceneLight::Use(GLuint program) const
{
    glUseProgram(program);
    glUniform4i(glGetUniformLocation(program, "uSize"), Width, Height, Step, 0);
    glUniform3f(glGetUniformLocation(program, "uDepth"), Depth.Start, Depth.Slope, Depth.Straight ? 1.f : 0.f);
    if (Shine > 0) glUniform4fv(glGetUniformLocation(program, "uSun"), 3, FromSun.Lines[0]);
}

void SceneLight::PrepareSun(const std::string& fragment)
{
    if (SunTried) return;
    SunTried = true;
    if (!OpenGL::CompileVertexFragmentProgram(SunProgram, Gl::Source(std::string(Header) + SunVertexShader), Gl::Source(fragment), "SunMap",
            {{"vPlace", 0}, {"vTexcoord", 1}, {"vPolygonAttr", 2}}, {{"oColor", 0}, {"oAttr", 1}}))
    {
        SunProgram = 0;
        Platform::Log(Platform::LogLevel::Error, "There is no sun because its shaders failed to build\n");
        return;
    }
    glUniformBlockBinding(SunProgram, glGetUniformBlockIndex(SunProgram, "uConfig"), 0);
    glUseProgram(SunProgram);
    glUniform1i(glGetUniformLocation(SunProgram, "TexMem"), 0);
    glUniform1i(glGetUniformLocation(SunProgram, "TexPalMem"), 1);

    glGenTextures(1, &SunMap);
    glActiveTexture(GL_TEXTURE0 + SunUnit);
    glBindTexture(GL_TEXTURE_2D, SunMap);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, SunSize, SunSize, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    for (const GLenum filter : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, filter, GL_LINEAR);
    for (const GLenum wrap : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glTexParameteri(GL_TEXTURE_2D, wrap, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glActiveTexture(GL_TEXTURE1);
    glGenFramebuffers(1, &SunFramebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, SunFramebuffer);
    Gl::Attach(GL_DEPTH_ATTACHMENT, SunMap);
    const GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glReadBuffer(GL_NONE);

    // Each surface has two triangles. If it is one itself, its last corner is there twice.
    Surfaces.resize(SunView::MostSurfaces * 4);
    std::vector<u16> order;
    for (int i = 0; i < SunView::MostSurfaces * 4; i += 4)
        for (const int corner : {0, 1, 2, 0, 2, 3}) order.push_back(u16(i + corner));
    glGenVertexArrays(1, &SurfaceArray);
    glBindVertexArray(SurfaceArray);
    glGenBuffers(2, SurfaceBuffers);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, SurfaceBuffers[1]);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, order.size() * sizeof(u16), order.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, SurfaceBuffers[0]);
    const auto from = [](size_t start) { return reinterpret_cast<const void*>(start); };
    for (int i = 0; i < 3; i++) glEnableVertexAttribArray(i);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(SunView::Corner), from(offsetof(SunView::Corner, Place)));
    glVertexAttribIPointer(1, 2, GL_SHORT, sizeof(SunView::Corner), from(offsetof(SunView::Corner, Texture)));
    glVertexAttribIPointer(2, 3, GL_INT, sizeof(SunView::Corner), from(offsetof(SunView::Corner, Attributes)));
}

bool SceneLight::DrawSun(const std::string& fragment)
{
    if (Shine <= 0) return false;
    PrepareSun(fragment);
    if (!SunProgram)
    {
        Shine = 0;
        return false;
    }
    const int count = FromSun.Throw(Depth, Surfaces.data());
    glBindVertexArray(SurfaceArray);
    glBindBuffer(GL_ARRAY_BUFFER, SurfaceBuffers[0]);
    glBufferData(GL_ARRAY_BUFFER, count * 4 * sizeof(SunView::Corner), Surfaces.data(), GL_STREAM_DRAW);

    glBindFramebuffer(GL_FRAMEBUFFER, SunFramebuffer);
    glViewport(0, 0, SunSize, SunSize);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
    glClearDepthf(1);
    glClear(GL_DEPTH_BUFFER_BIT);
    // The edges of a shadow look at several texels, and a slanted surface must not throw a shadow on itself there.
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(4, 8);
    Use(SunProgram);
    if (count) glDrawElements(GL_TRIANGLES, count * 6, GL_UNSIGNED_SHORT, nullptr);
    glDisable(GL_POLYGON_OFFSET_FILL);
    glEnable(GL_STENCIL_TEST);
    return true;
}

void SceneLight::Draw(GLuint framebuffer, GLuint depth, GLuint corners, int width, int height)
{
    glActiveTexture(GL_TEXTURE1);
    if (!Prepare(width, height)) return;

    glBindVertexArray(corners);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, depth);
    glActiveTexture(GL_TEXTURE1);

    if (Dark > 0 || Shine > 0) DrawShadows();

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
    Use(Program[Apply]);
    const float rim = RimWidth * height / 192;
    glUniform4f(glGetUniformLocation(Program[Apply], "uRim"), RimWay[0] * rim, RimWay[1] * rim, Bright > 1 ? 0.7f : Bright > 0 ? 0.35f : 0.f, Dark > 0 || Shine > 0 ? 1.f : 0.f);
    glUniform4f(glGetUniformLocation(Program[Apply], "uShine"), View[0], View[1], Shine > 1 ? 0.55f : Shine > 0 ? 0.35f : 0.f, 1.5f / SunSize);
    glUniform1f(glGetUniformLocation(Program[Apply], "uEnd"), FromSun.End);
    if (SunMap)
    {
        glActiveTexture(GL_TEXTURE0 + SunUnit);
        glBindTexture(GL_TEXTURE_2D, SunMap);
        glActiveTexture(GL_TEXTURE1);
    }
    glDrawArrays(GL_TRIANGLES, 0, Corners);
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
    Use(Program[Shade]);
    glUniform4f(glGetUniformLocation(Program[Shade], "uToSun"), FromSun.Sun[0], FromSun.Sun[1], FromSun.Sun[2], Shine > 0 ? 1.f : 0.f);
    glUniform4f(glGetUniformLocation(Program[Shade], "uView"), View[0], View[1], Reach * Height / 192, Dark > 1 ? 0.85f : Dark > 0 ? 0.55f : 0.f);
    glDrawArrays(GL_TRIANGLES, 0, Corners);

    Use(Program[Smooth]);
    for (int axis = 0; axis < 2; axis++)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, Framebuffer[1 - axis]);
        glBindTexture(GL_TEXTURE_2D, Texture[axis]);
        glUniform4i(glGetUniformLocation(Program[Smooth], "uSize"), Width, Height, Step, axis);
        glDrawArrays(GL_TRIANGLES, 0, Corners);
    }
}

}

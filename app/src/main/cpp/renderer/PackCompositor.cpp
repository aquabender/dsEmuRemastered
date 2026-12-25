#include "PackCompositor.h"

#include <algorithm>
#include <cmath>
#include <stddef.h>
#include <string.h>
#include <unordered_map>

#include "GlCompat.h"
#include "OpenGLSupport.h"
#include "Platform.h"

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

const char* const LetterVertexShader = R"(#version 320 es

precision highp float;

in vec2 vPosition;
in vec2 vTexcoord;
in vec4 vCell;
in vec4 vInk;
in vec4 vShadow;

out vec2 fTexcoord;
flat out vec4 fCell;
flat out vec3 fInk;
flat out vec3 fShadow;

void main()
{
    gl_Position = vec4(vPosition, 0.0, 1.0);
    fTexcoord = vTexcoord;
    fCell = vCell;
    fInk = vInk.rgb;
    fShadow = vShadow.rgb;
}
)";

const char* const LetterFragmentShader = R"(#version 320 es

precision highp float;

uniform highp sampler2D Sheet;
uniform float Detail;

in vec2 fTexcoord;
flat in vec4 fCell;
flat in vec3 fInk;
flat in vec3 fShadow;

layout(location = 0) out vec4 oColor;

void main()
{
    // The cell border keeps the next glyph on the sheet out of this one.
    vec2 cover = textureLod(Sheet, clamp(fTexcoord, fCell.xy, fCell.zw), Detail).rg;
    oColor = vec4(fInk * cover.r + fShadow * cover.g, cover.r + cover.g);
}
)";

struct Vertex
{
    float Position[2], Texcoord[2], Cell[4];
    u32 Ink, Shadow;
};
}

PackCompositor* PackCompositor::For(const GLCompositor* owner)
{
    auto pack = TexturePack::Current();
    const auto known = Compositors.find(owner);
    if (!pack)
    {
        if (known != Compositors.end() && known->second->Pack)
        {
            known->second->ClearFonts();
            known->second->Pack = nullptr;
        }
        return nullptr;
    }
    auto& state = known != Compositors.end() ? known->second
        : Compositors.emplace(owner, std::make_unique<PackCompositor>()).first->second;
    return state->Prepare(std::move(pack)) ? state.get() : nullptr;
}

void PackCompositor::Drop(const GLCompositor* owner)
{
    Compositors.erase(owner);
}

PackCompositor::~PackCompositor()
{
    ClearFonts();
    glDeleteProgram(Program);
    glDeleteProgram(LetterProgram);
    glDeleteVertexArrays(1, &VertexArray);
    glDeleteBuffers(1, &VertexBuffer);
}

void PackCompositor::ClearFonts()
{
    if (!Sheets.empty()) glDeleteTextures(GLsizei(Sheets.size()), Sheets.data());
    Sheets.clear();
    Finder = nullptr;
    for (Screen& screen : Screens) screen = Screen();
}

bool PackCompositor::Prepare(std::shared_ptr<TexturePack> pack)
{
    if (State == Untried)
    {
        State = Broken;
        if (OpenGL::CompileVertexFragmentProgram(Program, Gl::Source(VertexShader), Gl::Source(FragmentShader),
                "PackCompositor", {{"vPosition", 0}, {"vTexcoord", 1}}, {{"oColor", 0}})
            && OpenGL::CompileVertexFragmentProgram(LetterProgram, Gl::Source(LetterVertexShader), Gl::Source(LetterFragmentShader),
                "PackLetters", {{"vPosition", 0}, {"vTexcoord", 1}, {"vCell", 2}, {"vInk", 3}, {"vShadow", 4}}, {{"oColor", 0}}))
        {
            State = Ready;
            ScaleLocation = glGetUniformLocation(Program, "u3DScale");
            glUseProgram(Program);
            glUniform1i(glGetUniformLocation(Program, "ScreenTex"), 0);
            glUniform1i(glGetUniformLocation(Program, "_3DTex"), 1);
            DetailLocation = glGetUniformLocation(LetterProgram, "Detail");
            glUseProgram(LetterProgram);
            glUniform1i(glGetUniformLocation(LetterProgram, "Sheet"), 0);

            glGenBuffers(1, &VertexBuffer);
            glBindBuffer(GL_ARRAY_BUFFER, VertexBuffer);
            glGenVertexArrays(1, &VertexArray);
            glBindVertexArray(VertexArray);
            for (GLuint i = 0; i < 5; i++) glEnableVertexAttribArray(i);
            const auto at = [](size_t offset) { return reinterpret_cast<const void*>(offset); };
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), at(offsetof(Vertex, Position)));
            glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), at(offsetof(Vertex, Texcoord)));
            glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), at(offsetof(Vertex, Cell)));
            glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), at(offsetof(Vertex, Ink)));
            glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), at(offsetof(Vertex, Shadow)));
        }
        else Platform::Log(Platform::LogLevel::Error, "Redrawn letters are off because their shaders failed to build\n");
    }
    if (State != Ready) return false;
    if (pack == Pack) return true;

    ClearFonts();
    Pack = std::move(pack);
    if (Pack->GetFonts().empty()) return true;

    Finder = std::make_unique<GlyphFinder>(Pack->GetFonts());
    glActiveTexture(GL_TEXTURE0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    for (const PackFont& font : Pack->GetFonts())
    {
        // Red holds ink coverage and green holds shadow coverage.
        const PackImage& sheet = font.Redrawn;
        std::vector<u8> cover(size_t(sheet.Width) * sheet.Height * 2);
        for (size_t i = 0; i < cover.size() / 2; i++)
        {
            const u8 ink = sheet.Pixels[i * 4], alpha = sheet.Pixels[i * 4 + 3];
            cover[i * 2] = std::min(ink, alpha);
            cover[i * 2 + 1] = alpha - std::min(ink, alpha);
        }

        // Glyph cells only stay apart in mip levels their scale divides into.
        int levels = 1;
        while (!(font.Scale >> (levels - 1) & 1)) levels++;

        GLuint texture;
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexStorage2D(GL_TEXTURE_2D, levels, GL_RG8, sheet.Width, sheet.Height);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, sheet.Width, sheet.Height, GL_RG, GL_UNSIGNED_BYTE, cover.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        Sheets.push_back(texture);
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    return true;
}

void PackCompositor::FindLetters(const u32* screens[2], int scale)
{
    int count = 0;
    // Smooth letters need more pixels than the DS had.
    if (Finder && scale > 1)
    {
        constexpr size_t size = GlyphFinder::Stride * GlyphFinder::Height;
        for (int i = 0; i < 2; i++)
        {
            Screen& screen = Screens[i];
            if (screen.Original.size() != size || memcmp(screen.Original.data(), screens[i], size * sizeof(u32)) != 0)
            {
                screen.Original.assign(screens[i], screens[i] + size);
                screen.Cleaned = screen.Original;
                Finder->Search(screen.Cleaned.data(), screen.Letters);
            }
            screens[i] = screen.Cleaned.data();
            count += int(screen.Letters.size());
        }
    }
    Pack->GlyphsReplaced = count;
}

void PackCompositor::Use(int scale) const
{
    glUseProgram(Program);
    glUniform1ui(ScaleLocation, GLuint(scale));
}

void PackCompositor::DrawLetters(int scale, int left)
{
    if (!Finder || scale <= 1) return;

    // The picture holds both screens with two blank lines between them.
    constexpr int Lower = GlyphFinder::Height + 2, Total = GlyphFinder::Height * 2 + 2;
    const auto& fonts = Pack->GetFonts();

    glViewport(left, 0, GlyphFinder::Width * scale, Total * scale);
    glUseProgram(LetterProgram);
    glBindVertexArray(VertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, VertexBuffer);
    glActiveTexture(GL_TEXTURE0);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glEnable(GL_SCISSOR_TEST);

    std::vector<Vertex> vertices;
    for (int i = 0; i < 2; i++)
    {
        glScissor(left, (i ? Lower : 0) * scale, GlyphFinder::Width * scale, GlyphFinder::Height * scale);
        for (int index = 0; index < int(fonts.size()); index++)
        {
            const PackFont& font = fonts[index];
            const float sheetWidth = float(font.Redrawn.Width), sheetHeight = float(font.Redrawn.Height);
            const float detail = std::max(0.f, std::log2(float(font.Scale) / float(scale)));
            const float inset = std::exp2(detail) / 2;

            vertices.clear();
            for (const auto& letter : Screens[i].Letters)
            {
                if (letter.Font != index) continue;
                const auto& cell = font.Cells[letter.Cell];
                const float left = float(cell.X * font.Scale), top = float(cell.Y * font.Scale);
                const float right = left + float(cell.Width * font.Scale), bottom = top + float(cell.Height * font.Scale);
                const auto corner = [&](int x, int y) {
                    vertices.push_back({
                        {float(letter.X + x * cell.Width) / GlyphFinder::Width * 2 - 1,
                         float(letter.Y + y * cell.Height + (i ? Lower : 0)) / Total * 2 - 1},
                        {(x ? right : left) / sheetWidth, (y ? bottom : top) / sheetHeight},
                        {(left + inset) / sheetWidth, (top + inset) / sheetHeight,
                         (right - inset) / sheetWidth, (bottom - inset) / sheetHeight},
                        letter.Ink, letter.Shadow});
                };
                corner(0, 0), corner(1, 0), corner(0, 1);
                corner(0, 1), corner(1, 0), corner(1, 1);
            }
            if (vertices.empty()) continue;
            glBindTexture(GL_TEXTURE_2D, Sheets[index]);
            glUniform1f(DetailLocation, detail);
            glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(vertices.size() * sizeof(Vertex)), vertices.data(), GL_STREAM_DRAW);
            glDrawArrays(GL_TRIANGLES, 0, GLsizei(vertices.size()));
        }
    }

    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glActiveTexture(GL_TEXTURE1);
}

}

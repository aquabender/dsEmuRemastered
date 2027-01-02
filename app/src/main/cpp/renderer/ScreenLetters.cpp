#include "ScreenLetters.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <stddef.h>
#include <string.h>

#include "GlCompat.h"
#include "OpenGLSupport.h"
#include "Platform.h"
#include "SmoothLetters.h"

namespace Twinleaf
{

using namespace melonDS;

namespace
{
// Never destroyed, so an exiting process makes no OpenGL calls.
auto& States = *new std::unordered_map<const GLCompositor*, std::unique_ptr<ScreenLetters>>;

/// The texture for the letters of the game is this wide and high.
constexpr int SheetSide = 2048;
/// How long a frame may take to draw letters it has not seen before. The others wait for the next one.
constexpr int DrawMicroseconds = 3000;

const char* const VertexShader = R"(#version 320 es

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

const char* const FragmentShader = R"(#version 320 es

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

ScreenLetters* ScreenLetters::For(const GLCompositor* owner)
{
    auto pack = TexturePack::Current();
    if (pack && pack->GetFonts().empty()) pack = nullptr;
    auto game = SmoothLetters::Current();
    const auto known = States.find(owner);
    if (!pack && !game)
    {
        if (known != States.end()) known->second->Clear();
        return nullptr;
    }
    auto& state = known != States.end() ? known->second : States.emplace(owner, std::make_unique<ScreenLetters>()).first->second;
    return state->Prepare(std::move(pack), std::move(game)) ? state.get() : nullptr;
}

void ScreenLetters::Drop(const GLCompositor* owner)
{
    States.erase(owner);
}

ScreenLetters::~ScreenLetters()
{
    Clear();
    glDeleteProgram(Program);
    glDeleteVertexArrays(1, &VertexArray);
    glDeleteBuffers(1, &VertexBuffer);
}

void ScreenLetters::Clear()
{
    if (!Finder && !NextFinder.valid()) return;
    for (const Sheet& sheet : Sheets) glDeleteTextures(1, &sheet.Texture);
    Sheets.clear();
    EmptyShelves();
    NextFinder = {};
    Finder = nullptr;
    Pack = nullptr;
    Game = nullptr;
    for (Screen& screen : Screens) screen = Screen();
    SmoothLetters::Drawn = 0;
}

bool ScreenLetters::Build()
{
    if (!OpenGL::CompileVertexFragmentProgram(Program, Gl::Source(VertexShader), Gl::Source(FragmentShader),
            "ScreenLetters", {{"vPosition", 0}, {"vTexcoord", 1}, {"vCell", 2}, {"vInk", 3}, {"vShadow", 4}}, {{"oColor", 0}}))
    {
        Platform::Log(Platform::LogLevel::Error, "Redrawn letters are off because their shaders failed to build\n");
        return false;
    }
    DetailLocation = glGetUniformLocation(Program, "Detail");
    glUseProgram(Program);
    glUniform1i(glGetUniformLocation(Program, "Sheet"), 0);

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
    return true;
}

bool ScreenLetters::Prepare(std::shared_ptr<TexturePack> pack, std::shared_ptr<GameLetters> game)
{
    if (State == Untried) State = Build() ? Ready : Broken;
    if (State != Ready)
    {
        SmoothLetters::Unfinished = false;
        return false;
    }
    if (pack == Pack && game == Game)
    {
        if (NextFinder.valid() && NextFinder.wait_for(std::chrono::seconds(0)) == std::future_status::ready) Finder = NextFinder.get();
        return Finder != nullptr;
    }

    Clear();
    Pack = std::move(pack);
    Game = std::move(game);
    std::vector<LetterFont> fonts;
    if (Pack)
        for (const PackFont& font : Pack->GetFonts())
        {
            fonts.push_back(LetterFont::From(font));
            AddPackSheet(font);
        }
    if (Game)
    {
        for (LetterFont font : Game->GetFonts())
        {
            // The pack comes first.
            font.Rank = 1;
            fonts.push_back(std::move(font));
        }
        Sheet sheet = {0, SheetSide, SheetSide, 1};
        glActiveTexture(GL_TEXTURE0);
        glGenTextures(1, &sheet.Texture);
        glBindTexture(GL_TEXTURE_2D, sheet.Texture);
        glTexStorage2D(GL_TEXTURE_2D, 1, GL_RG8, SheetSide, SheetSide);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        Sheets.push_back(sheet);
    }
    NextFinder = std::async(std::launch::async, [fonts = std::move(fonts)] { return std::make_unique<GlyphFinder>(fonts); });
    SmoothLetters::Unfinished = Game != nullptr;
    return false;
}

void ScreenLetters::AddPackSheet(const PackFont& font)
{
    // Red holds ink coverage and green holds shadow coverage.
    const PackImage& image = font.Redrawn;
    std::vector<u8> cover(size_t(image.Width) * image.Height * 2);
    for (size_t i = 0; i < cover.size() / 2; i++)
    {
        const u8 ink = image.Pixels[i * 4], alpha = image.Pixels[i * 4 + 3];
        cover[i * 2] = std::min(ink, alpha);
        cover[i * 2 + 1] = alpha - std::min(ink, alpha);
    }

    // Glyph cells only stay apart in mip levels their scale divides into.
    int levels = 1;
    while (!(font.Scale >> (levels - 1) & 1)) levels++;

    Sheet sheet = {0, image.Width, image.Height, font.Scale};
    glActiveTexture(GL_TEXTURE0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glGenTextures(1, &sheet.Texture);
    glBindTexture(GL_TEXTURE_2D, sheet.Texture);
    glTexStorage2D(GL_TEXTURE_2D, levels, GL_RG8, image.Width, image.Height);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, image.Width, image.Height, GL_RG, GL_UNSIGNED_BYTE, cover.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    Sheets.push_back(sheet);
}

void ScreenLetters::EmptyShelves()
{
    Places.clear();
    ShelfX = ShelfY = ShelfHeight = 0;
    Full = false;
}

const ScreenLetters::Place* ScreenLetters::FindPlace(const GlyphFinder::Letter& letter)
{
    const int font = letter.Font - (int(Sheets.size()) - 1);
    const u32 key = u32(font) << 24 | u32(letter.Cell);
    if (const auto known = Places.find(key); known != Places.end()) return &known->second;
    if (Full || MicrosecondsLeft <= 0) return nullptr;

    const auto start = std::chrono::steady_clock::now();
    const auto& cell = Game->GetFonts()[font].Cells[letter.Cell];
    const int width = (cell.Width + LetterPen::Margin * 2) * DrawnScale, height = (cell.Height + LetterPen::Margin * 2) * DrawnScale;
    if (ShelfX + width > SheetSide)
    {
        ShelfY += ShelfHeight;
        ShelfX = ShelfHeight = 0;
    }
    if (ShelfY + height > SheetSide)
    {
        Full = true;
        return nullptr;
    }
    const std::vector<u8> picture = Game->Draw(font, letter.Cell, DrawnScale, DrawnLook);
    if (picture.empty()) return nullptr;
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, Sheets.back().Texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, ShelfX, ShelfY, width, height, GL_RG, GL_UNSIGNED_BYTE, picture.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    const Place place = {ShelfX, ShelfY};
    ShelfX += width;
    ShelfHeight = std::max(ShelfHeight, height);
    MicrosecondsLeft -= int(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count());
    return &Places.emplace(key, place).first->second;
}

void ScreenLetters::Find(const u32* screens[2], int scale)
{
    // Smooth letters need more pixels than the DS had.
    if (scale <= 1)
    {
        for (Screen& screen : Screens) screen = Screen();
        if (Pack) Pack->GlyphsReplaced = 0;
        SmoothLetters::Drawn = 0;
        SmoothLetters::Unfinished = false;
        return;
    }
    const size_t packSheets = Sheets.size() - (Game ? 1 : 0);
    LetterLook look = SmoothLetters::Look;
    // The player can choose the look of the game at any time. The next frame knows it.
    if (look == LetterLook::None) look = DrawnLook;
    if (DrawnScale != scale || DrawnLook != look)
    {
        DrawnScale = scale;
        DrawnLook = look;
        EmptyShelves();
        for (Screen& screen : Screens) screen.Unfinished = true;
    }
    MicrosecondsLeft = DrawMicroseconds;

    // A full sheet is emptied, unless the letters on the screens would soon fill it again.
    if (Full && Screens[0].Pieces.size() + Screens[1].Pieces.size() < Places.size() / 2)
    {
        EmptyShelves();
        for (Screen& screen : Screens) screen.Unfinished = true;
    }

    constexpr size_t size = GlyphFinder::Stride * GlyphFinder::Height;
    int drawn[2] = {};
    std::vector<GlyphFinder::Letter> letters;
    for (int i = 0; i < 2; i++)
    {
        Screen& screen = Screens[i];
        if (screen.Unfinished || screen.Original.size() != size || memcmp(screen.Original.data(), screens[i], size * sizeof(u32)) != 0)
        {
            screen.Original.assign(screens[i], screens[i] + size);
            screen.Cleaned = screen.Original;
            screen.Pieces.clear();
            screen.Unfinished = false;
            Finder->Search(screen.Original.data(), letters, i);
            for (size_t index = 0; index < letters.size(); index++)
            {
                const auto& letter = letters[index];
                Piece piece;
                piece.Ink = letter.Ink;
                piece.Shadow = letter.Shadow;
                piece.Sheet = std::min(size_t(letter.Font), packSheets);
                if (piece.Sheet < packSheets)
                {
                    const PackFont& font = Pack->GetFonts()[letter.Font];
                    const auto& cell = font.Cells[letter.Cell];
                    piece.X = letter.X, piece.Y = letter.Y;
                    piece.Width = cell.Width, piece.Height = cell.Height;
                    piece.Left = cell.X * font.Scale, piece.Top = cell.Y * font.Scale;
                    piece.Right = piece.Left + cell.Width * font.Scale, piece.Bottom = piece.Top + cell.Height * font.Scale;
                }
                else
                {
                    const Place* place = FindPlace(letter);
                    if (!place)
                    {
                        // It keeps the look of the game for now.
                        screen.Unfinished |= !Full;
                        continue;
                    }
                    const auto& cell = Game->GetFonts()[letter.Font - packSheets].Cells[letter.Cell];
                    piece.X = letter.X - LetterPen::Margin, piece.Y = letter.Y - LetterPen::Margin;
                    piece.Width = cell.Width + LetterPen::Margin * 2, piece.Height = cell.Height + LetterPen::Margin * 2;
                    piece.Left = place->X, piece.Top = place->Y;
                    piece.Right = place->X + piece.Width * scale, piece.Bottom = place->Y + piece.Height * scale;
                }
                screen.Pieces.push_back(piece);
                Finder->Erase(screen.Cleaned.data(), index);
            }
        }
        screens[i] = screen.Cleaned.data();
        for (const Piece& piece : screen.Pieces) drawn[piece.Sheet < packSheets ? 0 : 1]++;
    }
    if (Pack) Pack->GlyphsReplaced = drawn[0];
    SmoothLetters::Drawn = drawn[1];
    SmoothLetters::Unfinished = Screens[0].Unfinished || Screens[1].Unfinished;
}

void ScreenLetters::Draw(int scale, int left)
{
    if (Screens[0].Pieces.empty() && Screens[1].Pieces.empty()) return;

    // The picture holds both screens with two blank lines between them.
    constexpr int Lower = GlyphFinder::Height + 2, Total = GlyphFinder::Height * 2 + 2;

    glViewport(left, 0, GlyphFinder::Width * scale, Total * scale);
    glUseProgram(Program);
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
        for (size_t index = 0; index < Sheets.size(); index++)
        {
            const Sheet& sheet = Sheets[index];
            const float width = float(sheet.Width), height = float(sheet.Height);
            const float detail = std::max(0.f, std::log2(float(sheet.Scale) / float(scale)));
            const float inset = std::exp2(detail) / 2;

            vertices.clear();
            for (const Piece& piece : Screens[i].Pieces)
            {
                if (piece.Sheet != index) continue;
                const auto corner = [&](int x, int y) {
                    vertices.push_back({
                        {float(piece.X + x * piece.Width) / GlyphFinder::Width * 2 - 1,
                         float(piece.Y + y * piece.Height + (i ? Lower : 0)) / Total * 2 - 1},
                        {float(x ? piece.Right : piece.Left) / width, float(y ? piece.Bottom : piece.Top) / height},
                        {(float(piece.Left) + inset) / width, (float(piece.Top) + inset) / height,
                         (float(piece.Right) - inset) / width, (float(piece.Bottom) - inset) / height},
                        piece.Ink, piece.Shadow});
                };
                corner(0, 0), corner(1, 0), corner(0, 1);
                corner(0, 1), corner(1, 0), corner(1, 1);
            }
            if (vertices.empty()) continue;
            glBindTexture(GL_TEXTURE_2D, sheet.Texture);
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

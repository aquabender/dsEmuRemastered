#include "Recorder.h"
#include "OpenGLSupport.h"
#include "GlCompat.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <unistd.h>
namespace Twinleaf::Recorder
{
namespace
{
#define FOLDER "/storage/emulated/0/Android/data/io.github.aquabender.twinleaf.dev/files/"
bool On = false;
int Wanted = 2;
int Film = 0;
FILE* Reel = nullptr;
std::string Text;
s32 Last[3][16];
void add(const char* format, ...)
{
    char line[512]; va_list args; va_start(args, format); Text.append(line, vsnprintf(line, sizeof line, format, args)); va_end(args);
}
void matrices(const s32* projection, const s32* position, const s32* clip)
{
    const s32* now[3] = {projection, position, clip};
    for (int m = 0; m < 3; m++)
    {
        if (!memcmp(Last[m], now[m], sizeof Last[m])) continue;
        memcpy(Last[m], now[m], sizeof Last[m]);
        add("M %d", m); for (int i = 0; i < 16; i++) add(" %d", now[m][i]); add("\n");
    }
}
}
void Polygon(const Vertex* corners, int count, const s32* projection, const s32* position, const s32* clip, const u32* viewport, u32 attr, u32 texture, u32 palette)
{
    if (!On) return;
    matrices(projection, position, clip);
    add("P %x %x %x %u %u %u %u %d", attr, texture, palette, viewport[0], viewport[1], viewport[4], viewport[5], count);
    for (int i = 0; i < count; i++)
        add(" %d %d %d %d %d %d %d %d %d", corners[i].Position[0], corners[i].Position[1], corners[i].Position[2], corners[i].Position[3],
            corners[i].Color[0] >> 12, corners[i].Color[1] >> 12, corners[i].Color[2] >> 12, corners[i].TexCoords[0], corners[i].TexCoords[1]);
    add("\n");
}
void Box(const u32* params, const s32* projection, const s32* position, const s32* clip, const u32* viewport)
{
    if (!On) return;
    matrices(projection, position, clip);
    add("B %x %x %x %u %u %u %u\n", params[0], params[1], params[2], viewport[0], viewport[1], viewport[4], viewport[5]);
}
void Picture(int width, int height)
{
    static int every = 0;
    if (!Film)
    {
        if (++every % 8) return;
        FILE* file = fopen(FOLDER "film.req", "rb");
        if (!file) return;
        if (fscanf(file, "%d", &Film) != 1) Film = 60;
        fclose(file); unlink(FOLDER "film.req");
        Reel = fopen(FOLDER "film.tmp", "wb");
        if (!Reel) { Film = 0; return; }
        const int size[2] = {342, 386};
        fwrite(size, 4, 2, Reel);
    }
    std::string pixels(size_t(width) * height * 4, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    GLint bound; glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &bound);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glBindBuffer(GL_PIXEL_PACK_BUFFER, GLuint(bound));
    static u8 small[342 * 386 * 3];
    const int step = width / 342;
    for (int y = 0, at = 0; y < 386; y++) for (int x = 0; x < 342; x++)
    {
        const char* from = pixels.data() + ((size_t(y) * step + step / 2) * width + x * step + step / 2) * 4;
        for (int c = 0; c < 3; c++) small[at++] = u8(from[c]);
    }
    fwrite(small, 1, sizeof small, Reel);
    if (--Film == 0) { fclose(Reel); Reel = nullptr; rename(FOLDER "film.tmp", FOLDER "film.bin"); }
}
void Lines(const u32* const screens[2], int which, int open, int painted, bool shown)
{
    static FILE* lines = nullptr;
    if (which == 0 && Film > 0 && !lines) lines = fopen(FOLDER "film.2d", "wb");
    if (which == 0 && lines) fwrite(screens[1], 4, 769 * 192, lines);
    if (which == 0 && lines && Film <= 1) { fclose(lines); lines = nullptr; }
    if (!On) return;
    add("S %d open %d painted %d shown %d\n", which, open, painted, shown);
    if (which) return;
    if (FILE* file = fopen(FOLDER "rec.2d", "wb"))
    {
        for (int i = 0; i < 2; i++) fwrite(screens[i], 4, 769 * 192, file);
        fclose(file);
    }
}
void Frame()
{
    static int frames = 0;
    if (On)
    {
        add("F\n");
        if (++frames < Wanted) return; // two frames by default, because a game may draw its LCDs in turn
        On = false;
        if (FILE* file = fopen(FOLDER "rec.tmp", "wb")) { fwrite(Text.data(), 1, Text.size(), file); fclose(file); rename(FOLDER "rec.tmp", FOLDER "rec.txt"); }
        Text.clear();
    }
    else if (FILE* file = fopen(FOLDER "rec.req", "rb")) { if (fscanf(file, "%d", &Wanted) != 1) Wanted = 2; fclose(file); unlink(FOLDER "rec.req"); On = true; frames = 0; Text.clear(); memset(Last, 0x55, sizeof Last); }
}
}

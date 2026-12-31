// Draws coarse DS textures again, larger and without stairs. docs/MILESTONE-7.md says how.
// Nothing here touches OpenGL or the emulator, so tools/textures can test it alone.
#pragma once

#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

#include "TexturePack.h"

namespace Twinleaf
{

enum class TextureStyle : u8 { Original, Smooth, Sharp };

/// One DS texture with its colors.
struct PlainTexture
{
    int Width = 0, Height = 0;
    /// For each axis: 0 clamps, 1 repeats, 2 mirrors.
    u8 Wrap[2] {};
    /// Red, green, blue and alpha, 0 to 248. These are eighths of a DS level, because compressed
    /// textures mix two colors in that ratio.
    std::vector<u8> Texels;
};

/// Reads a texture as the DS shows it. Both registers have the layout of the DS. The memory is the
/// whole texture memory (512 KB) and the whole palette memory (128 KB).
PlainTexture DecodeTexture(u32 textureParam, u32 texturePalette, const u8* texels, const u8* colors);

struct LargeTexture
{
    PackImage Image;
    /// One bit for each axis: it is set to repeat, but the opposite edges do not belong together.
    u8 Apart = 0;
};

/// How many times wider and higher a texture gets. 1 means that it stays as it is.
int Enlargement(int width, int height);

/// Gives up and returns an empty image as soon as stop is set. The scale can be 2 or 4, or 0 for that of Enlargement.
LargeTexture Enlarge(const PlainTexture& texture, TextureStyle style, const std::atomic<bool>& stop, int scale = 0);

/// Enlarges textures beside the emulation, on threads of its own.
class TextureFilter
{
public:
    /// App: the TextureStyle for the game that is running. Counts from the next frame.
    static void Choose(int style);
    static std::atomic<TextureStyle> Chosen;
    /// How many textures the last frame had to show in their original form because they are not ready.
    static std::atomic<int> Missing;

    TextureFilter();
    TextureFilter(const TextureFilter&) = delete;
    TextureFilter& operator=(const TextureFilter&) = delete;
    ~TextureFilter();

    /// The number comes back with the finished texture.
    void Request(int number, PlainTexture&& texture, TextureStyle style);
    std::optional<std::pair<int, LargeTexture>> Take();
    /// Drops everything that was requested so far.
    void Forget();

private:
    struct Job
    {
        int Number;
        TextureStyle Style;
        PlainTexture Texture;
    };

    void Work();

    std::mutex Lock;
    std::condition_variable Wake;
    std::deque<Job> Wanted;
    std::deque<std::pair<int, LargeTexture>> Finished;
    size_t FinishedBytes = 0;
    /// Rises with every Forget, so that a late result is not mistaken for a new one.
    u32 Round = 0;
    bool Closed = false;
    /// Ends the work on a texture that nobody waits for any more.
    std::atomic<bool> Stop = false;
    std::vector<std::thread> Threads;
};

}

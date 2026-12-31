// Remembers the textures that the 3D scene has shown since the game has started, for the Textures tab and as the start
// of an HD pack. The emulation thread adds them, and the app reads them from threads of its own.
// Nothing here touches OpenGL or the emulator, so tools/textures can test it alone.
#pragma once

#include <algorithm>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "TextureFilter.h"
#include "TexturePack.h"

namespace Twinleaf
{

/// How often a place in texture memory got a new picture lately. Where a film runs, that never ends.
class Unrest
{
public:
    void Rise(u32 frame)
    {
        // Half a second without a new picture makes up for one of them.
        Value = std::min(std::max(0.f, Value - float(frame - LastRise) / 30) + 1, 6.f);
        LastRise = frame;
    }

    [[nodiscard]] bool TooMuch() const { return Value >= 3; }

private:
    float Value = 0;
    u32 LastRise = 0;
};

/// What tells a texture from all others.
struct TextureContent
{
    TextureShape Shape;
    /// XXH64 of the colors, or 0 if the texels are colors themselves.
    u64 Colors = 0;

    bool operator==(const TextureContent& other) const { return Shape == other.Shape && Colors == other.Colors; }
};

struct TextureContentHash
{
    size_t operator()(const TextureContent& content) const
    {
        return size_t(content.Shape.Texels ^ (content.Colors * 0x9E3779B97F4A7C15ull) ^ content.Shape.Attributes);
    }
};

class SeenTextures
{
public:
    struct Texture
    {
        TextureContent Content;
        /// How the game repeats it, in bits 16 to 19 like in the register. All ways together, if there are several.
        u32 Wrap = 0;
        /// The texels as they are in memory. Compressed ones have the data of their blocks behind them.
        std::vector<u8> Data;
        /// The entries of the palette that they use, and their colors.
        std::vector<std::pair<u16, u16>> Colors;
    };

    struct List
    {
        /// The first ones are on the screens now, and then come those that were there last.
        std::vector<int> Numbers;
        size_t OnScreen = 0;
        /// No more textures fit in.
        bool Full = false;
    };

    /// A pack can hold as many textures.
    explicit SeenTextures(size_t mostTextures = 16384, size_t mostBytes = 64 * 1024 * 1024)
        : MostTextures(mostTextures), MostBytes(mostBytes) {}

    /// The list of the game that is running.
    static SeenTextures& Current();

    /// App: another game starts. Numbers from before stay without a texture.
    void Clear();

    // Emulation thread.

    /// Rises when another game starts.
    [[nodiscard]] u32 Game() const;
    /// The number of a texture, or -1 if it is not in the list.
    int Find(const TextureContent& content, u32 wrap);
    /// The number of a new texture, or -1 if there is no room for it.
    int Add(Texture&& texture);
    /// Everything that is on the screens now. With 3D on both of them, the DS draws them by turns, so this counts for
    /// two looks.
    void Show(const std::vector<int>& numbers);

    // App threads.

    [[nodiscard]] List Order() const;
    [[nodiscard]] std::optional<Texture> Get(int number) const;

    /// The id that a pack uses for it.
    static std::string Name(const Texture& texture);
    static PlainTexture Decode(const Texture& texture);

private:
    struct Entry
    {
        Texture Content;
        u32 LastShown = 0;
    };

    const size_t MostTextures, MostBytes;
    mutable std::mutex Lock;
    std::vector<Entry> Entries;
    std::unordered_map<TextureContent, int, TextureContentHash> Numbers;
    /// The number of the first entry.
    int First = 0;
    size_t Bytes = 0;
    u32 Looks = 0, Games = 0;
    bool Full = false;
};

}

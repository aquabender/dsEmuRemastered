// One HD pack while a game uses it.
//
// The app fills in the texture names and fonts, then decodes images on request from its own
// threads. The emulation thread looks textures up by content and takes finished images.
// Nothing here touches OpenGL or the file system.
#pragma once

#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "types.h"

namespace Twinleaf
{

using melonDS::u8;
using melonDS::u16;
using melonDS::u32;
using melonDS::u64;

/// What a DS texture looks like before colors are applied.
struct TextureShape
{
    /// Size, format and color 0 rule, in the positions the DS texture register uses.
    u32 Attributes = 0;
    /// XXH64 of the texel bytes. Compressed textures chain their block palette words onto it.
    u64 Texels = 0;

    bool operator==(const TextureShape& other) const
    {
        return Attributes == other.Attributes && Texels == other.Texels;
    }
};

/// Premultiplied RGBA, eight bits each. No pixels means the image could not be decoded.
struct PackImage
{
    int Width = 0, Height = 0;
    std::vector<u8> Pixels;

    [[nodiscard]] bool Valid() const
    {
        return Width > 0 && Height > 0 && Pixels.size() == size_t(Width) * Height * 4;
    }
};

struct PackFont
{
    struct Cell { int X, Y, Width, Height; };

    /// How many pack pixels make one DS pixel.
    int Scale = 1;
    /// The DS glyphs: white ink, black shadow, everything else clear.
    PackImage Source;
    /// The same sheet redrawn. Brightness splits coverage between ink and shadow.
    PackImage Redrawn;
    std::vector<Cell> Cells;
};

class TexturePack
{
public:
    enum class Colors : u8 { None, Any, Exact };

    /// One pack image that fits a shape, and which colors it was drawn for.
    struct Option
    {
        Colors Rule;
        u64 Palette;
        int Image;
    };

    // Setup, before the pack is made current.

    /// The name follows docs/packs/README.md. False if it is malformed or already present.
    bool AddTexture(const std::string& name, bool smooth);
    void AddFont(PackFont&& font) { Fonts.push_back(std::move(font)); }

    // App threads.

    /// Waits for an image the game needs. Returns its index, or -1 once the pack is closed.
    int AwaitRequest();
    void Deliver(int image, PackImage&& pixels);
    void Close();

    // Emulation thread.

    [[nodiscard]] const std::vector<Option>* Find(const TextureShape& shape) const;
    [[nodiscard]] int ImageCount() const { return int(Smooth.size()); }
    [[nodiscard]] bool IsSmooth(int image) const { return Smooth[image]; }
    [[nodiscard]] const std::vector<PackFont>& GetFonts() const { return Fonts; }
    void Request(int image);
    std::optional<std::pair<int, PackImage>> Take();

    /// Shown to the player: DS textures on screen, how many the pack replaced, and redrawn letters.
    std::atomic<int> TexturesSeen = 0, TexturesReplaced = 0, GlyphsReplaced = 0;

    /// The pack the renderer should use, if any.
    static std::shared_ptr<TexturePack> Current();
    static void SetCurrent(std::shared_ptr<TexturePack> pack);

private:
    struct ShapeHash
    {
        size_t operator()(const TextureShape& shape) const
        {
            return size_t(shape.Texels ^ (u64(shape.Attributes) * 0x9E3779B97F4A7C15ull));
        }
    };

    std::unordered_map<TextureShape, std::vector<Option>, ShapeHash> Shapes;
    std::vector<bool> Smooth;
    std::vector<PackFont> Fonts;

    std::mutex Lock;
    std::condition_variable Wake;
    std::deque<int> Wanted;
    std::deque<std::pair<int, PackImage>> Finished;
    size_t FinishedBytes = 0;
    bool Closed = false;
};

/// Splits a name such as f3z-64x64-fcef6b06ba426f84-3fad723e165474db.
bool ParseTextureName(const std::string& name, TextureShape& shape, TexturePack::Colors& rule, u64& palette);

/// The part of the texture register that belongs to the shape. Only textures with 4, 16 and 256 colors have the color 0
/// rule. The DS ignores its bit for others, but a game can still set it.
u32 ShapeAttributes(u32 textureParam);

/// Writes the name of a texture in the same form.
std::string TextureName(const TextureShape& shape, TexturePack::Colors rule, u64 palette);

}

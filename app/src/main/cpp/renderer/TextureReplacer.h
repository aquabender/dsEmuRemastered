// Finds DS textures in video memory by content and binds a better version of them: the image of a
// pack, or else the same picture without its coarse pixels, see TextureFilter.h.
// Lives on the emulation thread, beside one GLRenderer.
#pragma once

#include <array>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "PlatformOGL.h"
#include "SeenTextures.h"
#include "SurfaceBorders.h"
#include "TextureFilter.h"
#include "TexturePack.h"

namespace melonDS { class GPU; struct Polygon; }

namespace Twinleaf
{

class TextureReplacer
{
public:
    /// The texture unit these images use. The core uses 0 and 1.
    static constexpr int Unit = 2;

    /// Set in the first polygon attribute, whose low bits the DS leaves unused.
    static constexpr u32 ReplacedBit = 1;
    static constexpr u32 SmoothAlphaBit = 2;

    TextureReplacer() = default;
    TextureReplacer(const TextureReplacer&) = delete;
    TextureReplacer& operator=(const TextureReplacer&) = delete;
    ~TextureReplacer();

    /// Picks up the current pack and style, video memory changes and finished images. Also tells the list of all
    /// textures what is on the screens. Returns false when nothing can be replaced this frame.
    bool BeginFrame(melonDS::GPU& gpu);

    /// What to bind for a polygon, or 0 to draw the original art. The number is its place in the list of the renderer.
    u32 Resolve(const melonDS::Polygon& polygon, int number);

    /// Which part of its texture a polygon may show. Only after Resolve has seen all of them, and in the same order.
    TextureLimits Limits(int number) { return Borders.Find(number); }

    /// Binds a value from Resolve. Zero leaves the last image bound.
    void Bind(u32 binding);

    void EndFrame();

    /// Adds replacement to the shaders of the core. Empty if one is not the expected one.
    static std::string PatchFragmentShader(const std::string& fragment);
    static std::string PatchVertexShader(const std::string& vertex);

private:
    struct Texels
    {
        u32 Start[2] = {}, Size[2] = {};
        TextureShape Shape;
        const std::vector<TexturePack::Option>* Options = nullptr;
        /// Palette entries the texels can show, in hashing order. Filled in when first needed.
        std::vector<u16> Colors;
        /// The first and the last of them in memory.
        u16 LowestColor = 0, HighestColor = 0;
        bool Fresh = false, ColorsKnown = false;
    };

    struct Image
    {
        enum : u8 { Idle, Waiting, Ready, Failed } State = Idle;
        GLuint Texture = 0;
        u32 LastUsed = 0;
        size_t Bytes = 0;
    };

    struct Lookup
    {
        u32 Epoch = 0;
        u32 LastSeen = 0;
        int Image = -1;
    };

    /// All that makes a difference for the filter.
    struct Content
    {
        u64 Texels = 0, Colors = 0;
        /// The register without the address.
        u32 Attributes = 0;

        bool operator==(const Content& other) const
        {
            return Texels == other.Texels && Colors == other.Colors && Attributes == other.Attributes;
        }
    };

    struct ContentHash
    {
        size_t operator()(const Content& content) const
        {
            return size_t(content.Texels ^ (content.Colors * 0x9E3779B97F4A7C15ull) ^ content.Attributes);
        }
    };

    /// A texture that the filter draws again. Its image comes after those of the pack.
    struct Picture
    {
        u32 LastSeen = 0;
        u32 FramesSeen = 0;
        /// See LargeTexture.
        u8 Apart = 0;
    };

    /// A place in video memory with the texture that is there now.
    struct Place
    {
        u32 Epoch = 0;
        u32 LastChecked = 0;
        int Picture = -1;
        u64 Texels = 0;
        Unrest Changes;
    };

    /// The same for the list of all textures.
    struct Spot
    {
        u32 Epoch = 0;
        u32 LastChecked = 0, LastLook = 0;
        /// -1 if the list does not have the texture.
        int Number = -1;
        /// It could be part of a film, so it has to stay for a moment first.
        bool Waiting = false;
        TextureContent Content;
        Unrest Changes;
    };

    void FollowMemory();
    void Look();
    void Examine(Spot& spot, u32 textureParam, u32 texturePalette);
    void Clear();
    void ClearPictures();
    void ForgetOldPictures();
    void Upload(size_t index, const PackImage& pixels);
    bool MakeRoom(size_t bytes, bool forPack);
    u32 ResolvePack(u32 textureParam, u32 texturePalette, bool& waiting);
    u32 ResolvePicture(const melonDS::Polygon& polygon);
    int FindImage(u32 textureParam, u32 texturePalette);
    void FindPicture(Place& place, u32 textureParam, u32 texturePalette);
    Texels& Load(u32 textureParam);
    void Hash(Texels& texels, u32 textureParam);
    void ListColors(Texels& texels);
    u64 HashColors(const Texels& texels, u32 paletteBase);
    bool Recolored(const Texels& texels, u32 paletteBase, u32 since) const;
    const u8* Bytes(u32 start, u32 size, std::vector<u8>& wrapped) const;
    GLuint Sampler(u32 index, bool smooth);

    std::shared_ptr<TexturePack> Pack;
    TextureStyle Style = TextureStyle::Original;
    /// Exists while a style is chosen.
    std::unique_ptr<TextureFilter> Filter;
    melonDS::GPU* Gpu = nullptr;

    std::unordered_map<u32, Texels> TexelCache;
    std::unordered_map<u64, Lookup> LookupCache;
    /// First those of the pack, then one for each picture.
    std::vector<Image> Images;
    size_t PackImages = 0;
    std::unordered_map<u64, Place> Places;
    std::unordered_map<Content, int, ContentHash> PictureNumbers;
    std::vector<Picture> Pictures;
    std::unordered_map<u64, Spot> Spots;
    /// The banks of video memory with texels and colors, as FollowMemory has seen them.
    std::array<u32, 4> TexelBanks {};
    std::array<u32, 8> ColorBanks {};
    /// Pictures of something like a film, and how many looks have seen them.
    std::unordered_map<TextureContent, int, TextureContentHash> Fleeting;
    std::vector<int> OnScreen;
    /// The game of the spots, see SeenTextures.
    u32 Game = 0;
    /// For every 512 bytes of palette memory, the frame of the last change.
    std::array<u32, 256> ColorsChanged {};
    std::array<GLuint, 32> Samplers {};

    u32 Epoch = 0;
    u32 Frame = 0;
    u32 LastCleanup = 0;
    size_t PackBytes = 0, PictureBytes = 0;
    u32 Bound = 0;
    int Seen = 0, Replaced = 0;
    SurfaceBorders Borders;
    /// Texels that were prepared for the filter in this frame, and pictures that are still missing.
    size_t Decoded = 0;
    int Missing = 0;
};

}

// Finds DS textures in video memory by content and binds the pack's version of them.
// Lives on the emulation thread, beside one GLRenderer.
#pragma once

#include <array>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "PlatformOGL.h"
#include "TexturePack.h"

namespace melonDS { class GPU; }

namespace Twinleaf
{

class TextureReplacer
{
public:
    /// The texture unit pack images use. The core uses 0 and 1.
    static constexpr int Unit = 2;

    /// Set in the first polygon attribute, whose low bits the DS leaves unused.
    static constexpr u32 ReplacedBit = 1;
    static constexpr u32 SmoothAlphaBit = 2;

    TextureReplacer() = default;
    TextureReplacer(const TextureReplacer&) = delete;
    TextureReplacer& operator=(const TextureReplacer&) = delete;
    ~TextureReplacer();

    /// Picks up the current pack, video memory changes and finished images.
    /// Returns false when nothing can be replaced this frame.
    bool BeginFrame(melonDS::GPU& gpu);

    /// What to bind for a polygon, or 0 to draw the original art.
    u32 Resolve(u32 textureParam, u32 texturePalette);

    /// Binds a value from Resolve. Zero leaves the last image bound.
    void Bind(u32 binding);

    void EndFrame();

    /// Adds replacement to a core fragment shader. Empty if the shader is not the expected one.
    static std::string PatchShader(const std::string& fragment);

private:
    struct Texels
    {
        u32 Start[2] = {}, Size[2] = {};
        TextureShape Shape;
        const std::vector<TexturePack::Option>* Options = nullptr;
        /// Palette entries the texels can show, in hashing order. Filled in when first needed.
        std::vector<u16> Colors;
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

    void Clear();
    void Upload(int index, const PackImage& pixels);
    bool MakeRoom(size_t bytes);
    int FindImage(u32 textureParam, u32 texturePalette);
    void Hash(Texels& texels, u32 textureParam);
    void ListColors(Texels& texels);
    u64 HashColors(const Texels& texels, u32 paletteBase);
    const u8* Bytes(u32 start, u32 size, std::vector<u8>& wrapped) const;
    GLuint Sampler(u32 index, bool smooth);

    std::shared_ptr<TexturePack> Pack;
    melonDS::GPU* Gpu = nullptr;

    std::unordered_map<u32, Texels> TexelCache;
    std::unordered_map<u64, Lookup> LookupCache;
    std::vector<Image> Images;
    std::array<GLuint, 32> Samplers {};

    u32 Epoch = 0;
    u32 Frame = 0;
    size_t UsedBytes = 0;
    u32 Bound = 0;
    int Seen = 0, Replaced = 0;
};

}

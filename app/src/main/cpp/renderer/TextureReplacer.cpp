#include "TextureReplacer.h"

#include <algorithm>
#include <string.h>

#include "GPU.h"
#include "GlCompat.h"
#include "Platform.h"
#include "xxhash/xxhash.h"

namespace Twinleaf
{

namespace
{
constexpr u32 TextureMask = sizeof(melonDS::GPU::VRAMFlat_Texture) - 1;
constexpr u32 PaletteMask = sizeof(melonDS::GPU::VRAMFlat_TexPal) - 1;

/// Size, format and the color 0 rule. The rest of the register is address and wrapping.
constexpr u32 ShapeMask = 0x3FF00000;

constexpr size_t UploadBytesPerFrame = 8 * 1024 * 1024;
constexpr size_t MaxTextureBytes = 512 * 1024 * 1024;
constexpr u32 FramesBeforeEviction = 120;

u32 Format(u32 textureParam) { return (textureParam >> 26) & 7; }

bool Touches(const melonDS::NonStupidBitField<(TextureMask + 1) / melonDS::VRAMDirtyGranularity>& dirty,
    u32 start, u32 size)
{
    if (!size) return false;
    const u32 last = (start + size - 1) / melonDS::VRAMDirtyGranularity;
    for (u32 block = start / melonDS::VRAMDirtyGranularity; block <= last; block++)
        if (dirty[block & (TextureMask / melonDS::VRAMDirtyGranularity)]) return true;
    return false;
}

/// 0 clamps, 1 repeats, 2 mirrors. The DS ignores the flip bit unless repeat is set.
u32 WrapMode(u32 textureParam, int axis)
{
    if (!(textureParam >> (16 + axis) & 1)) return 0;
    return (textureParam >> (18 + axis) & 1) ? 2 : 1;
}
}

TextureReplacer::~TextureReplacer()
{
    Clear();
    glDeleteSamplers(GLsizei(Samplers.size()), Samplers.data());
}

void TextureReplacer::Clear()
{
    for (Image& image : Images)
        if (image.Texture) glDeleteTextures(1, &image.Texture);
    Images.clear();
    TexelCache.clear();
    LookupCache.clear();
    UsedBytes = 0;
    Bound = 0;
}

bool TextureReplacer::BeginFrame(melonDS::GPU& gpu)
{
    auto pack = TexturePack::Current();
    if (pack != Pack)
    {
        Clear();
        Pack = std::move(pack);
        if (Pack) Images.resize(Pack->ImageCount());
        // Without a pack nobody reads these trackers, so start again from a full copy.
        gpu.VRAMDirty_Texture.Reset();
        gpu.VRAMDirty_TexPal.Reset();
    }
    if (!Pack || Images.empty()) return false;

    Gpu = &gpu;
    Frame++;
    Seen = Replaced = 0;

    // Games that stream textures leave many stale addresses behind.
    if (TexelCache.size() > 4096 || LookupCache.size() > 16384)
    {
        TexelCache.clear();
        LookupCache.clear();
    }

    auto texels = gpu.VRAMDirty_Texture.DeriveState(gpu.VRAMMap_Texture, gpu);
    auto colors = gpu.VRAMDirty_TexPal.DeriveState(gpu.VRAMMap_TexPal, gpu);
    const bool texelsChanged = gpu.MakeVRAMFlat_TextureCoherent(texels);
    const bool colorsChanged = gpu.MakeVRAMFlat_TexPalCoherent(colors);
    if (texelsChanged)
    {
        for (auto& [address, cached] : TexelCache)
            if (cached.Fresh && (Touches(texels, cached.Start[0], cached.Size[0])
                              || Touches(texels, cached.Start[1], cached.Size[1])))
                cached.Fresh = false;
    }
    if (texelsChanged || colorsChanged) Epoch++;

    for (size_t uploaded = 0; uploaded < UploadBytesPerFrame;)
    {
        const auto done = Pack->Take();
        if (!done) break;
        Upload(done->first, done->second);
        uploaded += done->second.Pixels.size();
    }
    return true;
}

void TextureReplacer::Upload(int index, const PackImage& pixels)
{
    Image& image = Images[index];
    if (!pixels.Valid())
    {
        image.State = Image::Failed;
        return;
    }

    const size_t bytes = pixels.Pixels.size() * 4 / 3;
    if (!MakeRoom(bytes))
    {
        // Everything on screen already fills the budget. This one keeps its original art.
        melonDS::Platform::Log(melonDS::Platform::LogLevel::Warn, "Pack textures use all of their memory budget\n");
        image.State = Image::Failed;
        return;
    }

    int levels = 1;
    while ((std::max(pixels.Width, pixels.Height) >> levels) > 0) levels++;

    glActiveTexture(GL_TEXTURE0 + Unit);
    glGenTextures(1, &image.Texture);
    glBindTexture(GL_TEXTURE_2D, image.Texture);
    glTexStorage2D(GL_TEXTURE_2D, levels, GL_RGBA8, pixels.Width, pixels.Height);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, pixels.Width, pixels.Height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.Pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    Bound = 0;

    image.State = Image::Ready;
    image.LastUsed = Frame;
    image.Bytes = bytes;
    UsedBytes += bytes;
}

bool TextureReplacer::MakeRoom(size_t bytes)
{
    while (UsedBytes + bytes > MaxTextureBytes)
    {
        Image* oldest = nullptr;
        for (Image& image : Images)
            if (image.State == Image::Ready && image.LastUsed + FramesBeforeEviction < Frame
                && (!oldest || image.LastUsed < oldest->LastUsed))
                oldest = &image;
        if (!oldest) return false;
        glDeleteTextures(1, &oldest->Texture);
        UsedBytes -= oldest->Bytes;
        *oldest = Image();
    }
    return true;
}

u32 TextureReplacer::Resolve(u32 textureParam, u32 texturePalette)
{
    if (!Format(textureParam)) return 0;

    Lookup& lookup = LookupCache[u64(texturePalette) << 32 | (textureParam & (ShapeMask | 0xFFFF))];
    const bool first = lookup.LastSeen != Frame;
    lookup.LastSeen = Frame;
    if (first) Seen++;
    if (lookup.Epoch != Epoch)
    {
        lookup.Epoch = Epoch;
        lookup.Image = FindImage(textureParam, texturePalette);
    }
    if (lookup.Image < 0) return 0;

    Image& image = Images[lookup.Image];
    image.LastUsed = Frame;
    if (image.State == Image::Idle)
    {
        image.State = Image::Waiting;
        Pack->Request(lookup.Image);
    }
    if (image.State != Image::Ready) return 0;

    if (first) Replaced++;
    const u32 sampler = WrapMode(textureParam, 0) + 3 * WrapMode(textureParam, 1) + (Pack->IsSmooth(lookup.Image) ? 9 : 0);
    return u32(lookup.Image + 1) | sampler << 24;
}

int TextureReplacer::FindImage(u32 textureParam, u32 texturePalette)
{
    const u32 format = Format(textureParam);
    u32 address = textureParam & (ShapeMask | 0xFFFF);
    // The color 0 rule means nothing to the other formats.
    if (format < 2 || format > 4) address &= ~(1u << 29);

    Texels& texels = TexelCache[address];
    if (!texels.Fresh) Hash(texels, address);
    if (!texels.Options) return -1;

    int fallback = -1;
    bool exact = false;
    for (const auto& option : *texels.Options)
    {
        if (option.Rule == TexturePack::Colors::Exact) exact = true;
        else fallback = option.Image;
    }
    if (!exact) return fallback;

    if (!texels.ColorsKnown) ListColors(texels);
    const u64 colors = HashColors(texels, texturePalette << (format == 2 ? 3 : 4));
    for (const auto& option : *texels.Options)
        if (option.Rule == TexturePack::Colors::Exact && option.Palette == colors) return option.Image;
    return fallback;
}

/// Points into the flat copy of texture memory, or into a buffer if the range wraps around.
const u8* TextureReplacer::Bytes(u32 start, u32 size, std::vector<u8>& wrapped) const
{
    if (start + size <= TextureMask + 1) return &Gpu->VRAMFlat_Texture[start];
    wrapped.resize(size);
    for (u32 i = 0; i < size; i++) wrapped[i] = Gpu->VRAMFlat_Texture[(start + i) & TextureMask];
    return wrapped.data();
}

void TextureReplacer::Hash(Texels& texels, u32 textureParam)
{
    static constexpr u32 BitsPerTexel[8] = {0, 8, 2, 4, 8, 2, 8, 16};
    const u32 format = Format(textureParam);
    const u32 area = 64u << (((textureParam >> 20) & 7) + ((textureParam >> 23) & 7));

    texels.Start[0] = (textureParam & 0xFFFF) << 3;
    texels.Size[0] = area * BitsPerTexel[format] / 8;
    if (format == 5)
    {
        // Compressed textures keep two bytes of palette data per block in another slot.
        texels.Start[1] = 0x20000 + ((texels.Start[0] & 0x1FFFC) >> 1) + (texels.Start[0] >= 0x40000 ? 0x10000 : 0);
        texels.Size[1] = area / 8;
    }

    std::vector<u8> wrapped;
    texels.Shape.Attributes = textureParam & ShapeMask;
    texels.Shape.Texels = XXH64(Bytes(texels.Start[0], texels.Size[0], wrapped), texels.Size[0], 0);
    if (texels.Size[1])
        texels.Shape.Texels = XXH64(Bytes(texels.Start[1], texels.Size[1], wrapped), texels.Size[1], texels.Shape.Texels);

    texels.Options = Pack->Find(texels.Shape);
    texels.Fresh = true;
    texels.ColorsKnown = false;
}

void TextureReplacer::ListColors(Texels& texels)
{
    const u32 format = Format(texels.Shape.Attributes);
    std::vector<u8> wrapped;
    texels.Colors.clear();
    texels.ColorsKnown = true;

    if (format == 5)
    {
        // Each block names its own palette offset and one of four color modes.
        static constexpr u8 Entries[4] = {3, 2, 4, 2};
        const u8* blocks = Bytes(texels.Start[1], texels.Size[1], wrapped);
        for (u32 i = 0; i < texels.Size[1]; i += 2)
        {
            const u32 info = blocks[i] | blocks[i + 1] << 8;
            for (u32 entry = 0; entry < Entries[info >> 14]; entry++)
                texels.Colors.push_back(u16(((info & 0x3FFF) << 1) + entry));
        }
        return;
    }

    bool used[256] = {};
    const u8* data = Bytes(texels.Start[0], texels.Size[0], wrapped);
    for (u32 i = 0; i < texels.Size[0]; i++)
    {
        const u8 value = data[i];
        switch (format)
        {
        case 1: if (value >> 5) used[value & 31] = true; break;
        case 2: for (int shift = 0; shift < 8; shift += 2) used[(value >> shift) & 3] = true; break;
        case 3: used[value & 15] = used[value >> 4] = true; break;
        case 4: used[value] = true; break;
        case 6: if (value >> 3) used[value & 7] = true; break;
        }
    }
    if (texels.Shape.Attributes & (1u << 29)) used[0] = false;
    for (u32 entry = 0; entry < 256; entry++)
        if (used[entry]) texels.Colors.push_back(u16(entry));
}

u64 TextureReplacer::HashColors(const Texels& texels, u32 paletteBase)
{
    static thread_local std::vector<u16> colors;
    colors.clear();
    for (const u16 entry : texels.Colors)
    {
        u16 color;
        memcpy(&color, &Gpu->VRAMFlat_TexPal[(paletteBase + entry * 2) & PaletteMask], sizeof(color));
        colors.push_back(color & 0x7FFF);
    }
    return XXH64(colors.data(), colors.size() * sizeof(u16), 0);
}

GLuint TextureReplacer::Sampler(u32 index, bool smooth)
{
    GLuint& sampler = Samplers[index];
    if (sampler) return sampler;

    static constexpr GLint Wraps[3] = {GL_CLAMP_TO_EDGE, GL_REPEAT, GL_MIRRORED_REPEAT};
    glGenSamplers(1, &sampler);
    glSamplerParameteri(sampler, GL_TEXTURE_WRAP_S, Wraps[index % 9 % 3]);
    glSamplerParameteri(sampler, GL_TEXTURE_WRAP_T, Wraps[index % 9 / 3]);
    glSamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glSamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
    // Floors seen at a shallow angle would blur without this.
    if (smooth && Gl::MaxAnisotropy() > 1)
        glSamplerParameterf(sampler, GL_TEXTURE_MAX_ANISOTROPY_EXT, std::min(8.f, Gl::MaxAnisotropy()));
    return sampler;
}

void TextureReplacer::Bind(u32 binding)
{
    if (!binding || binding == Bound) return;
    Bound = binding;
    const u32 sampler = binding >> 24;
    glActiveTexture(GL_TEXTURE0 + Unit);
    glBindTexture(GL_TEXTURE_2D, Images[(binding & 0xFFFFFF) - 1].Texture);
    glBindSampler(Unit, Sampler(sampler, sampler >= 9));
}

void TextureReplacer::EndFrame()
{
    Pack->TexturesSeen = Seen;
    Pack->TexturesReplaced = Replaced;
    Bound = 0;
    glBindSampler(Unit, 0);
    // The core leaves unit 1 active here.
    glActiveTexture(GL_TEXTURE1);
}

std::string TextureReplacer::PatchShader(const std::string& fragment)
{
    static const std::pair<const char*, const char*> Edits[] = {
        {"vec4 FinalColor()", R"(uniform mediump sampler2D PackTex;

vec2 PackSize()
{
    return vec2(8 << ((fPolygonAttr.z >> 4) & 0x7), 8 << ((fPolygonAttr.z >> 7) & 0x7));
}

// Pack images store premultiplied color, so filtering never pulls in hidden texels.
vec4 PackColor(vec4 image, bool softEdges)
{
    if (image.a < (softEdges ? 0.25/31.0 : 0.5)) return vec4(0.0);
    return vec4(image.rgb / image.a, softEdges ? image.a : 1.0);
}

vec4 FinalColor())"},
        // Sampled here because mipmaps need the same path through the shader in all pixels.
        {"vec4 vcol = fColor;", R"(vec4 vcol = fColor;
    vec4 packTexel = texture(PackTex, fTexcoord / PackSize());)"},
        // Decals mix by alpha themselves, so they never need a hard edge.
        {"vec4 tcol = TextureLookup_Nearest(fTexcoord);", R"(vec4 tcol = (fPolygonAttr.x & 1) != 0
            ? PackColor(packTexel, ((fPolygonAttr.x & 2) != 0) || ((blendmode & 1) != 0))
            : TextureLookup_Nearest(fTexcoord);)"},
    };

    std::string result = fragment;
    for (const auto& [from, to] : Edits)
    {
        const size_t at = result.find(from);
        if (at == std::string::npos || result.find(from, at + 1) != std::string::npos) return "";
        result.replace(at, strlen(from), to);
    }
    return result;
}

}

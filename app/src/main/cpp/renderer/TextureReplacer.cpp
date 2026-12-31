#include "TextureReplacer.h"

#include <algorithm>
#include <string.h>

#include "GPU.h"
#include "GlCompat.h"
#include "Platform.h"
// Every texture that a game loads goes through this, so it gets the options of this file.
#define XXH_INLINE_ALL
#include "xxhash/xxhash.h"

namespace Twinleaf
{

namespace
{
constexpr u32 TextureMask = sizeof(melonDS::GPU::VRAMFlat_Texture) - 1;
constexpr u32 PaletteMask = sizeof(melonDS::GPU::VRAMFlat_TexPal) - 1;

/// Size, format and the color 0 rule. The rest of the register is address and wrapping.
constexpr u32 ShapeMask = 0x3FF00000;

constexpr size_t PackBytesPerFrame = 8 * 1024 * 1024;
constexpr size_t MaxPackBytes = 512 * 1024 * 1024;
constexpr u32 FramesBeforeEviction = 120;

// The filter can make its pictures again at any time, so they get less.
constexpr size_t PictureBytesPerFrame = 4 * 1024 * 1024;
constexpr size_t MaxPictureBytes = 256 * 1024 * 1024;
constexpr size_t DecodedTexelsPerFrame = 256 * 1024;
constexpr size_t MaxPictures = 4096;
constexpr u32 FramesBeforeForgetting = 600;

// Where a film or something similar runs, only a picture that comes back or stays for so many frames is worth
// the work.
constexpr u32 FramesToTrust = 8;

// The list of all textures takes a look at every third frame. That is odd because many games with 3D on both screens
// draw them by turns.
constexpr u32 FramesPerLook = 3, LooksToTrust = 3;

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

/// Whether a game draws a picture flat and in its own size, such as the numbers of a score. One pixel of
/// it is one pixel of the DS then, and it is meant to look like the 2D layers.
bool IsFlat(const melonDS::Polygon& polygon)
{
    const melonDS::s32 w = polygon.Vertices[0]->Position[3];
    // Without perspective W is the same everywhere, and a round number. With it, W is the distance.
    if (w <= 0 || (w & (w - 1))) return false;
    bool upright = true, turned = true;
    for (u32 i = 0; i < polygon.NumVertices; i++)
    {
        const melonDS::Vertex& one = *polygon.Vertices[i];
        const melonDS::Vertex& other = *polygon.Vertices[i + 1 < polygon.NumVertices ? i + 1 : 0];
        if (one.Position[3] != w) return false;
        // Texture coordinates have sixteenths. Positions are rounded to whole pixels.
        const int x = abs(one.FinalPosition[0] - other.FinalPosition[0]) * 16, y = abs(one.FinalPosition[1] - other.FinalPosition[1]) * 16;
        const int s = abs(one.TexCoords[0] - other.TexCoords[0]), t = abs(one.TexCoords[1] - other.TexCoords[1]);
        upright = upright && abs(x - s) <= 16 && abs(y - t) <= 16;
        turned = turned && abs(x - t) <= 16 && abs(y - s) <= 16;
    }
    return upright || turned;
}

/// Whether a polygon shows a texture only once along an axis.
bool ShowsOnce(const melonDS::Polygon& polygon, int axis, int size)
{
    for (u32 i = 0; i < polygon.NumVertices; i++)
        if (const int at = polygon.Vertices[i]->TexCoords[axis]; at < 0 || at > size * 16) return false;
    return true;
}
}

TextureReplacer::~TextureReplacer()
{
    Clear();
    glDeleteSamplers(GLsizei(Samplers.size()), Samplers.data());
}

void TextureReplacer::Clear()
{
    ClearPictures();
    for (Image& image : Images)
        if (image.Texture) glDeleteTextures(1, &image.Texture);
    Images.clear();
    PackImages = 0;
    PackBytes = 0;
    TexelCache.clear();
    LookupCache.clear();
    Bound = 0;
}

void TextureReplacer::ClearPictures()
{
    if (Filter) Filter->Forget();
    for (size_t i = PackImages; i < Images.size(); i++)
        if (Images[i].Texture) glDeleteTextures(1, &Images[i].Texture);
    Images.resize(PackImages);
    PictureBytes = 0;
    Pictures.clear();
    PictureNumbers.clear();
    Places.clear();
    Bound = 0;
}

/// A long game shows more pictures than anybody will see again.
void TextureReplacer::ForgetOldPictures()
{
    LastCleanup = Frame;
    // The numbers change, so what is being worked on has to be asked for again.
    Filter->Forget();
    std::vector<int> moved(Pictures.size(), -1);
    int kept = 0;
    for (size_t i = 0; i < Pictures.size(); i++)
    {
        Image image = Images[PackImages + i];
        if (Pictures[i].LastSeen + FramesBeforeForgetting < Frame)
        {
            if (image.Texture) glDeleteTextures(1, &image.Texture);
            PictureBytes -= image.Bytes;
            continue;
        }
        if (image.State == Image::Waiting) image.State = Image::Idle;
        moved[i] = kept;
        Images[PackImages + kept] = image;
        Pictures[kept++] = Pictures[i];
    }
    Images.resize(PackImages + kept);
    Pictures.resize(kept);
    for (auto entry = PictureNumbers.begin(); entry != PictureNumbers.end();)
    {
        entry->second = moved[entry->second];
        entry = entry->second < 0 ? PictureNumbers.erase(entry) : std::next(entry);
    }
    Places.clear();
    Bound = 0;
}

bool TextureReplacer::BeginFrame(melonDS::GPU& gpu)
{
    if (Gpu != &gpu)
    {
        // Nobody knows who read these trackers before, so start from a full copy.
        Gpu = &gpu;
        gpu.VRAMDirty_Texture.Reset();
        gpu.VRAMDirty_TexPal.Reset();
    }
    auto pack = TexturePack::Current();
    if (pack != Pack)
    {
        Clear();
        Pack = std::move(pack);
        if (Pack) PackImages = Pack->ImageCount();
        Images.resize(PackImages);
    }
    if (const TextureStyle style = TextureFilter::Chosen; style != Style)
    {
        ClearPictures();
        Style = style;
        if (Style == TextureStyle::Original) Filter.reset();
        else if (!Filter) Filter = std::make_unique<TextureFilter>();
    }

    Frame++;
    const bool replaces = PackImages || Filter, looks = Frame % FramesPerLook == 0;
    // Changes add up until somebody reads them, as long as every bank of video memory stays in its place.
    if (replaces || looks || memcmp(TexelBanks.data(), gpu.VRAMMap_Texture, sizeof(TexelBanks))
        || memcmp(ColorBanks.data(), gpu.VRAMMap_TexPal, sizeof(ColorBanks)))
        FollowMemory();
    if (looks) Look();
    if (!replaces) return false;

    Seen = Replaced = 0;
    Borders.Clear();
    Decoded = 0;
    Missing = 0;

    if (Pictures.size() > MaxPictures && Frame - LastCleanup > FramesBeforeForgetting) ForgetOldPictures();

    for (size_t uploaded = 0; PackImages && uploaded < PackBytesPerFrame;)
    {
        const auto done = Pack->Take();
        if (!done) break;
        Upload(done->first, done->second);
        uploaded += done->second.Pixels.size();
    }
    for (size_t uploaded = 0; Filter && uploaded < PictureBytesPerFrame;)
    {
        const auto done = Filter->Take();
        if (!done) break;
        Pictures[done->first].Apart = done->second.Apart;
        Upload(PackImages + done->first, done->second.Image);
        uploaded += done->second.Image.Pixels.size();
    }
    return true;
}

/// Keeps the flat copy of texture and palette memory up to date, and what is known about it.
void TextureReplacer::FollowMemory()
{
    // Games that stream textures leave many stale addresses behind.
    if (TexelCache.size() > 4096 || LookupCache.size() > 16384 || Places.size() > 16384 || Spots.size() > 16384)
    {
        TexelCache.clear();
        LookupCache.clear();
        Places.clear();
        Spots.clear();
    }

    auto texels = Gpu->VRAMDirty_Texture.DeriveState(Gpu->VRAMMap_Texture, *Gpu);
    auto colors = Gpu->VRAMDirty_TexPal.DeriveState(Gpu->VRAMMap_TexPal, *Gpu);
    const bool texelsChanged = Gpu->MakeVRAMFlat_TextureCoherent(texels);
    const bool colorsChanged = Gpu->MakeVRAMFlat_TexPalCoherent(colors);
    if (texelsChanged)
    {
        for (auto& [address, cached] : TexelCache)
            if (cached.Fresh && (Touches(texels, cached.Start[0], cached.Size[0])
                              || Touches(texels, cached.Start[1], cached.Size[1])))
                cached.Fresh = false;
    }
    if (colorsChanged)
    {
        for (u32 block = 0; block < ColorsChanged.size(); block++)
            if (colors[block]) ColorsChanged[block] = Frame;
    }
    if (texelsChanged || colorsChanged) Epoch++;

    static_assert(sizeof(TexelBanks) == sizeof(Gpu->VRAMMap_Texture) && sizeof(ColorBanks) == sizeof(Gpu->VRAMMap_TexPal));
    memcpy(TexelBanks.data(), Gpu->VRAMMap_Texture, sizeof(TexelBanks));
    memcpy(ColorBanks.data(), Gpu->VRAMMap_TexPal, sizeof(ColorBanks));
}

/// Tells the list of all textures which ones the scene uses now.
void TextureReplacer::Look()
{
    SeenTextures& list = SeenTextures::Current();
    if (const u32 game = list.Game(); game != Game)
    {
        Spots.clear();
        Fleeting.clear();
        Game = game;
    }

    OnScreen.clear();
    u64 last = 0;
    const auto& scene = Gpu->GPU3D;
    for (u32 i = 0; (scene.RenderDispCnt & 1) && i < scene.RenderNumPolygons; i++)
    {
        const melonDS::Polygon& polygon = *scene.RenderPolygonRAM[i];
        if (polygon.Degenerate || !Format(polygon.TexParam)) continue;
        // The upper two bits only say how the game moves the texture. Most polygons use the one of their neighbor.
        const u32 textureParam = polygon.TexParam & 0x3FFFFFFF;
        const u64 key = u64(polygon.TexPalette) << 32 | textureParam;
        if (key == last) continue;
        last = key;

        Spot& spot = Spots[key];
        if (spot.LastLook == Frame) continue;
        spot.LastLook = Frame;
        if (spot.Epoch != Epoch || spot.Waiting) Examine(spot, textureParam, polygon.TexPalette);
        spot.Epoch = Epoch;
        if (spot.Number >= 0) OnScreen.push_back(spot.Number);
    }
    list.Show(OnScreen);
}

/// Finds the texture of a spot in the list, or adds it.
void TextureReplacer::Examine(Spot& spot, u32 textureParam, u32 texturePalette)
{
    const u32 format = Format(textureParam), paletteBase = texturePalette << (format == 2 ? 3 : 4);
    Texels& texels = Load(textureParam);
    if (!texels.ColorsKnown) ListColors(texels);
    const bool same = spot.Content.Shape == texels.Shape && !Recolored(texels, paletteBase, spot.LastChecked);
    spot.LastChecked = Frame;
    if (same && !spot.Waiting) return;

    const TextureContent content {texels.Shape, format == 7 ? 0 : HashColors(texels, paletteBase)};
    const bool changed = !(content == spot.Content);
    spot.Content = content;
    SeenTextures& list = SeenTextures::Current();
    spot.Number = list.Find(content, textureParam & 0xF0000);
    spot.Waiting = false;
    if (spot.Number >= 0) return;

    if (changed) spot.Changes.Rise(Frame);
    if (spot.Changes.TooMuch())
    {
        if (Fleeting.size() > 4096) Fleeting.clear();
        spot.Waiting = ++Fleeting[content] < LooksToTrust;
        if (spot.Waiting) return;
    }

    SeenTextures::Texture texture;
    texture.Content = content;
    texture.Wrap = textureParam & 0xF0000;
    std::vector<u8> wrapped;
    for (int part = 0; part < 2; part++)
    {
        if (!texels.Size[part]) continue;
        const u8* data = Bytes(texels.Start[part], texels.Size[part], wrapped);
        texture.Data.insert(texture.Data.end(), data, data + texels.Size[part]);
    }
    for (const u16 entry : texels.Colors)
    {
        u16 color;
        memcpy(&color, &Gpu->VRAMFlat_TexPal[(paletteBase + entry * 2) & PaletteMask], sizeof(color));
        texture.Colors.emplace_back(entry, color & 0x7FFF);
    }
    // Nobody can see a texture without colors, or one whose texels all have a cleared top bit.
    bool visible = !texture.Colors.empty();
    for (size_t i = 1; format == 7 && i < texture.Data.size() && !visible; i += 2) visible = texture.Data[i] >> 7;
    if (visible) spot.Number = list.Add(std::move(texture));
}

void TextureReplacer::Upload(size_t index, const PackImage& pixels)
{
    Image& image = Images[index];
    if (!pixels.Valid())
    {
        image.State = Image::Failed;
        return;
    }

    const size_t bytes = pixels.Pixels.size() * 4 / 3;
    if (!MakeRoom(bytes, index < PackImages))
    {
        // Everything on screen already fills the budget. This one keeps its original art.
        melonDS::Platform::Log(melonDS::Platform::LogLevel::Warn, "Textures use all of their memory budget\n");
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
    (index < PackImages ? PackBytes : PictureBytes) += bytes;
}

bool TextureReplacer::MakeRoom(size_t bytes, bool forPack)
{
    size_t& used = forPack ? PackBytes : PictureBytes;
    const auto begin = forPack ? Images.begin() : Images.begin() + PackImages;
    const auto end = forPack ? Images.begin() + PackImages : Images.end();
    while (used + bytes > (forPack ? MaxPackBytes : MaxPictureBytes))
    {
        Image* oldest = nullptr;
        for (auto image = begin; image != end; ++image)
            if (image->State == Image::Ready && image->LastUsed + FramesBeforeEviction < Frame
                && (!oldest || image->LastUsed < oldest->LastUsed))
                oldest = &*image;
        if (!oldest) return false;
        glDeleteTextures(1, &oldest->Texture);
        used -= oldest->Bytes;
        *oldest = Image();
    }
    return true;
}

u32 TextureReplacer::Resolve(const melonDS::Polygon& polygon, int number)
{
    if (!Format(polygon.TexParam)) return 0;

    // While a pack image is on its way, the original stays. So there is only one change to see.
    bool waiting = false;
    if (const u32 image = PackImages ? ResolvePack(polygon.TexParam, polygon.TexPalette, waiting) : 0) return image;
    if (waiting || !Filter) return 0;
    const u32 picture = ResolvePicture(polygon);
    if (picture) Borders.Add(number, polygon);
    return picture;
}

u32 TextureReplacer::ResolvePack(u32 textureParam, u32 texturePalette, bool& waiting)
{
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
    waiting = image.State == Image::Waiting;
    if (image.State != Image::Ready) return 0;

    if (first) Replaced++;
    const u32 sampler = WrapMode(textureParam, 0) + 3 * WrapMode(textureParam, 1) + (Pack->IsSmooth(lookup.Image) ? 9 : 0);
    return u32(lookup.Image + 1) | sampler << 24;
}

u32 TextureReplacer::ResolvePicture(const melonDS::Polygon& polygon)
{
    // The upper two bits only say how the game moves the texture.
    const u32 textureParam = polygon.TexParam & 0x3FFFFFFF, texturePalette = polygon.TexPalette;
    const int width = 8 << ((textureParam >> 20) & 7), height = 8 << ((textureParam >> 23) & 7);
    if (Enlargement(width, height) < 2 || IsFlat(polygon)) return 0;

    Place& place = Places[u64(texturePalette) << 32 | textureParam];
    if (place.Epoch != Epoch || place.Picture < 0)
    {
        place.Epoch = Epoch;
        FindPicture(place, textureParam, texturePalette);
    }

    Picture& picture = Pictures[place.Picture];
    Image& image = Images[PackImages + place.Picture];
    const bool first = picture.LastSeen != Frame;
    picture.LastSeen = image.LastUsed = Frame;
    if (first) picture.FramesSeen++;
    if (image.State == Image::Idle && Decoded < DecodedTexelsPerFrame
        && (!place.Changes.TooMuch() || picture.FramesSeen >= FramesToTrust))
    {
        image.State = Image::Waiting;
        Decoded += size_t(width) * height;
        Filter->Request(place.Picture, DecodeTexture(textureParam, texturePalette, Gpu->VRAMFlat_Texture, Gpu->VRAMFlat_TexPal), Style);
    }
    if (image.State != Image::Ready)
    {
        if (first && image.State != Image::Failed) Missing++;
        return 0;
    }

    const auto wrap = [&](int axis) {
        const bool once = picture.Apart >> axis & 1 && ShowsOnce(polygon, axis, axis ? height : width);
        return once ? 0 : WrapMode(textureParam, axis);
    };
    return u32(PackImages + place.Picture + 1) | (wrap(0) + 3 * wrap(1) + 9) << 24;
}

/// Looks up which picture is at a place now, as far as something there has changed.
void TextureReplacer::FindPicture(Place& place, u32 textureParam, u32 texturePalette)
{
    const u32 format = Format(textureParam), paletteBase = texturePalette << (format == 2 ? 3 : 4);
    Texels& texels = Load(textureParam);
    const bool known = place.Picture >= 0 && place.Texels == texels.Shape.Texels;
    if (!texels.ColorsKnown) ListColors(texels);
    if (known && !Recolored(texels, paletteBase, place.LastChecked))
    {
        place.LastChecked = Frame;
        return;
    }

    const Content content {texels.Shape.Texels, HashColors(texels, paletteBase), textureParam & 0x3FFF0000};
    const auto [found, isNew] = PictureNumbers.try_emplace(content, int(Pictures.size()));
    if (isNew)
    {
        Pictures.emplace_back();
        Images.emplace_back();
    }
    if (place.Picture >= 0 && place.Picture != found->second && Images[PackImages + found->second].State == Image::Idle)
        place.Changes.Rise(Frame);
    place.Picture = found->second;
    place.Texels = texels.Shape.Texels;
    place.LastChecked = Frame;
}

int TextureReplacer::FindImage(u32 textureParam, u32 texturePalette)
{
    const u32 format = Format(textureParam);
    Texels& texels = Load(textureParam);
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

/// The texels at an address, up to date.
TextureReplacer::Texels& TextureReplacer::Load(u32 textureParam)
{
    const u32 format = Format(textureParam);
    u32 address = textureParam & (ShapeMask | 0xFFFF);
    // The color 0 rule means nothing to the other formats.
    if (format < 2 || format > 4) address &= ~(1u << 29);

    Texels& texels = TexelCache[address];
    if (!texels.Fresh) Hash(texels, address);
    return texels;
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
    texels.Shape.Attributes = ShapeAttributes(textureParam);
    texels.Shape.Texels = XXH64(Bytes(texels.Start[0], texels.Size[0], wrapped), texels.Size[0], 0);
    if (texels.Size[1])
        texels.Shape.Texels = XXH64(Bytes(texels.Start[1], texels.Size[1], wrapped), texels.Size[1], texels.Shape.Texels);

    texels.Options = Pack ? Pack->Find(texels.Shape) : nullptr;
    texels.Fresh = true;
    texels.ColorsKnown = false;
}

void TextureReplacer::ListColors(Texels& texels)
{
    const u32 format = Format(texels.Shape.Attributes);
    std::vector<u8> wrapped;
    texels.Colors.clear();
    texels.ColorsKnown = true;
    texels.LowestColor = texels.HighestColor = 0;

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
        const auto [lowest, highest] = std::minmax_element(texels.Colors.begin(), texels.Colors.end());
        texels.LowestColor = *lowest;
        texels.HighestColor = *highest;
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
    if (texels.Colors.empty()) return;
    texels.LowestColor = texels.Colors.front();
    texels.HighestColor = texels.Colors.back();
}

/// Whether the game has written to the colors of a texture after a frame.
bool TextureReplacer::Recolored(const Texels& texels, u32 paletteBase, u32 since) const
{
    if (texels.Colors.empty()) return false;
    const u32 last = (paletteBase + texels.HighestColor * 2) / melonDS::VRAMDirtyGranularity;
    for (u32 block = (paletteBase + texels.LowestColor * 2) / melonDS::VRAMDirtyGranularity; block <= last; block++)
        if (ColorsChanged[block % ColorsChanged.size()] > since) return true;
    return false;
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
    if (Pack)
    {
        Pack->TexturesSeen = Seen;
        Pack->TexturesReplaced = Replaced;
    }
    if (Filter) TextureFilter::Missing = Missing;
    Bound = 0;
    glBindSampler(Unit, 0);
    // The core leaves unit 1 active here.
    glActiveTexture(GL_TEXTURE1);
}

namespace
{
std::string Patch(const std::string& shader, std::initializer_list<std::pair<const char*, const char*>> edits)
{
    std::string result = shader;
    for (const auto& [from, to] : edits)
    {
        const size_t at = result.find(from);
        if (at == std::string::npos || result.find(from, at + 1) != std::string::npos) return "";
        result.replace(at, strlen(from), to);
    }
    return result;
}
}

std::string TextureReplacer::PatchVertexShader(const std::string& vertex)
{
    return Patch(vertex, {
        {"flat out ivec3 fPolygonAttr;", R"(flat out ivec3 fPolygonAttr;

in ivec4 vLimits;
flat out vec4 fLimits;)"},
        {"fTexcoord = vec2(vTexcoord) / 16.0;", R"(fTexcoord = vec2(vTexcoord) / 16.0;
    fLimits = vec4(vLimits) / 16.0;)"},
    });
}

std::string TextureReplacer::PatchFragmentShader(const std::string& fragment)
{
    return Patch(fragment, {
        {"vec4 FinalColor()", R"(uniform mediump sampler2D PackTex;
flat in vec4 fLimits;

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

// The last texel of a picture also gets colors of the one next to it. Near an end, this takes the mix of the texels of
// the surface itself that comes closest.
vec4 OwnColor(vec4 image)
{
    vec2 place = clamp(fTexcoord, fLimits.xy, fLimits.zw);
    vec2 inside = min(place - fLimits.xy, fLimits.zw - place);
    float share = 1.5 - min(inside.x, inside.y);
    if (share <= 0.0) return image;

    vec2 corner = floor(place - 0.5);
    vec2 right = place - 0.5 - corner;
    vec4 texels[4];
    vec4 own = vec4(0.0);
    for (int i = 0; i < 4; i++)
    {
        vec2 next = vec2(i & 1, i >> 1);
        vec4 texel = TextureLookup_Nearest(clamp(corner + next, floor(fLimits.xy), floor(fLimits.zw)));
        texels[i] = vec4(texel.rgb * texel.a, texel.a);
        vec2 part = mix(1.0 - right, right, next);
        own += texels[i] * part.x * part.y;
    }
    for (int step = 0; step < 2; step++)
    {
        vec4 way = vec4(0.0);
        float gain = 0.0;
        for (int i = 0; i < 4; i++)
        {
            vec4 other = texels[i] - own;
            float along = dot(image - own, other);
            float size = dot(other, other);
            if (along <= 0.0 || along * along <= gain * size) continue;
            gain = along * along / size;
            way = other * min(along / size, 1.0);
        }
        own += way;
    }
    return mix(image, own, min(share, 1.0));
}

vec4 FinalColor())"},
        // Sampled here because mipmaps need the same path through the shader in all pixels.
        {"vec4 vcol = fColor;", R"(vec4 vcol = fColor;
    vec4 packTexel = texture(PackTex, clamp(fTexcoord, fLimits.xy, fLimits.zw) / PackSize());)"},
        // Decals mix by alpha themselves, so they never need a hard edge.
        {"vec4 tcol = TextureLookup_Nearest(fTexcoord);", R"(vec4 tcol = (fPolygonAttr.x & 1) != 0
            ? PackColor(OwnColor(packTexel), ((fPolygonAttr.x & 2) != 0) || ((blendmode & 1) != 0))
            : TextureLookup_Nearest(fTexcoord);)"},
    });
}

}

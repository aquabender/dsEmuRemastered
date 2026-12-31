#include "TexturePack.h"

#include <stdio.h>
#include <string.h>

namespace Twinleaf
{

namespace
{
std::mutex CurrentLock;
std::shared_ptr<TexturePack> CurrentPack;

// Decoded images wait here until the renderer uploads them. This caps their memory.
constexpr size_t MaxFinishedBytes = 64 * 1024 * 1024;

bool ParseHash(const char* text, u64& value)
{
    value = 0;
    for (int i = 0; i < 16; i++)
    {
        const char c = text[i];
        int digit;
        if (c >= '0' && c <= '9') digit = c - '0';
        else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10;
        else return false;
        value = (value << 4) | u64(digit);
    }
    return true;
}

/// Reads a DS texture side, 8 to 1024 in powers of two, and stores its size code.
const char* ParseSide(const char* text, u32& code)
{
    for (code = 0; code < 8; code++)
    {
        char side[8];
        const int length = snprintf(side, sizeof(side), "%u", 8u << code);
        if (!strncmp(text, side, length) && (text[length] < '0' || text[length] > '9'))
            return text + length;
    }
    return nullptr;
}
}

bool ParseTextureName(const std::string& name, TextureShape& shape, TexturePack::Colors& rule, u64& palette)
{
    const char* text = name.c_str();
    if (*text++ != 'f' || *text < '1' || *text > '7') return false;
    const u32 format = u32(*text++ - '0');

    u32 clear = 0;
    if (*text == 'z')
    {
        if (format < 2 || format > 4) return false;
        clear = 1;
        text++;
    }

    u32 width, height;
    if (*text++ != '-' || !(text = ParseSide(text, width))) return false;
    if (*text++ != 'x' || !(text = ParseSide(text, height))) return false;
    if (*text++ != '-' || strlen(text) < 17 || !ParseHash(text, shape.Texels)) return false;
    text += 16;
    shape.Attributes = width << 20 | height << 23 | format << 26 | clear << 29;

    palette = 0;
    if (*text++ != '-') return false;
    if (!strcmp(text, "none")) rule = TexturePack::Colors::None;
    else if (!strcmp(text, "any")) rule = TexturePack::Colors::Any;
    else if (strlen(text) == 16 && ParseHash(text, palette)) rule = TexturePack::Colors::Exact;
    else return false;

    // Only direct color textures have no palette.
    return (format == 7) == (rule == TexturePack::Colors::None);
}

u32 ShapeAttributes(u32 textureParam)
{
    const u32 format = textureParam >> 26 & 7;
    return textureParam & (format >= 2 && format <= 4 ? 0x3FF00000 : 0x1FF00000);
}

std::string TextureName(const TextureShape& shape, TexturePack::Colors rule, u64 palette)
{
    char name[80];
    int length = snprintf(name, sizeof(name), "f%u%s-%ux%u-%016llx-", (shape.Attributes >> 26) & 7,
        (shape.Attributes & (1u << 29)) ? "z" : "", 8u << ((shape.Attributes >> 20) & 7),
        8u << ((shape.Attributes >> 23) & 7), (unsigned long long) shape.Texels);
    if (rule == TexturePack::Colors::Exact)
        snprintf(name + length, sizeof(name) - length, "%016llx", (unsigned long long) palette);
    else
        snprintf(name + length, sizeof(name) - length, rule == TexturePack::Colors::Any ? "any" : "none");
    return name;
}

bool TexturePack::AddTexture(const std::string& name, bool smooth)
{
    TextureShape shape;
    Option option;
    if (!ParseTextureName(name, shape, option.Rule, option.Palette)) return false;

    auto& options = Shapes[shape];
    for (const Option& other : options)
        if (other.Rule == option.Rule && other.Palette == option.Palette) return false;

    option.Image = int(Smooth.size());
    options.push_back(option);
    Smooth.push_back(smooth);
    return true;
}

const std::vector<TexturePack::Option>* TexturePack::Find(const TextureShape& shape) const
{
    const auto found = Shapes.find(shape);
    return found == Shapes.end() ? nullptr : &found->second;
}

int TexturePack::AwaitRequest()
{
    std::unique_lock guard(Lock);
    Wake.wait(guard, [this] { return Closed || (!Wanted.empty() && FinishedBytes < MaxFinishedBytes); });
    if (Closed) return -1;
    const int image = Wanted.front();
    Wanted.pop_front();
    return image;
}

void TexturePack::Deliver(int image, PackImage&& pixels)
{
    std::lock_guard guard(Lock);
    if (Closed || image < 0 || image >= ImageCount()) return;
    FinishedBytes += pixels.Pixels.size();
    Finished.emplace_back(image, std::move(pixels));
}

void TexturePack::Close()
{
    {
        std::lock_guard guard(Lock);
        Closed = true;
        Wanted.clear();
        Finished.clear();
        FinishedBytes = 0;
    }
    Wake.notify_all();
}

void TexturePack::Request(int image)
{
    {
        std::lock_guard guard(Lock);
        Wanted.push_back(image);
    }
    Wake.notify_one();
}

std::optional<std::pair<int, PackImage>> TexturePack::Take()
{
    std::optional<std::pair<int, PackImage>> result;
    {
        std::lock_guard guard(Lock);
        if (Finished.empty()) return result;
        result = std::move(Finished.front());
        Finished.pop_front();
        FinishedBytes -= result->second.Pixels.size();
    }
    // A loader may have stopped at the memory cap.
    Wake.notify_all();
    return result;
}

std::shared_ptr<TexturePack> TexturePack::Current()
{
    std::lock_guard guard(CurrentLock);
    return CurrentPack;
}

void TexturePack::SetCurrent(std::shared_ptr<TexturePack> pack)
{
    std::lock_guard guard(CurrentLock);
    CurrentPack = std::move(pack);
}

}

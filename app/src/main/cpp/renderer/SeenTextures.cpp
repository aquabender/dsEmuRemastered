#include "SeenTextures.h"

#include <string.h>

namespace Twinleaf
{

SeenTextures& SeenTextures::Current()
{
    static SeenTextures list;
    return list;
}

void SeenTextures::Clear()
{
    std::lock_guard<std::mutex> lock(Lock);
    First += int(Entries.size());
    Entries.clear();
    Entries.shrink_to_fit();
    Numbers.clear();
    Bytes = 0;
    Full = false;
    Games++;
}

u32 SeenTextures::Game() const
{
    std::lock_guard<std::mutex> lock(Lock);
    return Games;
}

int SeenTextures::Find(const TextureContent& content, u32 wrap)
{
    std::lock_guard<std::mutex> lock(Lock);
    const auto found = Numbers.find(content);
    if (found == Numbers.end()) return -1;
    Entries[found->second - First].Content.Wrap |= wrap;
    return found->second;
}

int SeenTextures::Add(Texture&& texture)
{
    std::lock_guard<std::mutex> lock(Lock);
    const size_t bytes = texture.Data.size() + texture.Colors.size() * sizeof(texture.Colors[0]);
    if (Entries.size() >= MostTextures || Bytes + bytes > MostBytes)
    {
        Full = true;
        return -1;
    }
    const auto [place, isNew] = Numbers.try_emplace(texture.Content, First + int(Entries.size()));
    if (!isNew) return place->second;
    Entries.push_back({std::move(texture), 0});
    Bytes += bytes;
    return place->second;
}

void SeenTextures::Show(const std::vector<int>& numbers)
{
    std::lock_guard<std::mutex> lock(Lock);
    Looks++;
    for (const int number : numbers)
        if (number >= First && size_t(number - First) < Entries.size()) Entries[number - First].LastShown = Looks;
}

SeenTextures::List SeenTextures::Order() const
{
    List list;
    std::vector<u32> shown;
    int first;
    {
        std::lock_guard<std::mutex> lock(Lock);
        first = First;
        list.Full = Full;
        for (const Entry& entry : Entries)
        {
            // Those of both looks are there at the same time.
            shown.push_back(entry.LastShown && entry.LastShown + 1 >= Looks ? ~0u : entry.LastShown);
            list.OnScreen += shown.back() == ~0u;
        }
    }
    list.Numbers.resize(shown.size());
    for (size_t i = 0; i < shown.size(); i++) list.Numbers[i] = first + int(i);
    std::stable_sort(list.Numbers.begin(), list.Numbers.end(), [&](int a, int b) { return shown[a - first] > shown[b - first]; });
    return list;
}

std::optional<SeenTextures::Texture> SeenTextures::Get(int number) const
{
    std::lock_guard<std::mutex> lock(Lock);
    if (number < First || size_t(number - First) >= Entries.size()) return std::nullopt;
    return Entries[number - First].Content;
}

std::string SeenTextures::Name(const Texture& texture)
{
    const TextureContent& content = texture.Content;
    const bool direct = (content.Shape.Attributes >> 26 & 7) == 7;
    return TextureName(content.Shape, direct ? TexturePack::Colors::None : TexturePack::Colors::Exact, content.Colors);
}

/// Puts the texture where a DS could have it: the texels at the start of the first slot, the data of compressed blocks
/// at the start of the second one, and the colors at the start of the palettes.
PlainTexture SeenTextures::Decode(const Texture& texture)
{
    constexpr size_t Blocks = 0x20000;
    std::vector<u8> texels(0x80000), colors(0x20000);
    const u32 attributes = texture.Content.Shape.Attributes;
    size_t size = texture.Data.size();
    if ((attributes >> 26 & 7) == 5)
    {
        const size_t blocks = size / 3;
        size -= blocks;
        memcpy(&texels[Blocks], texture.Data.data() + size, blocks);
    }
    memcpy(texels.data(), texture.Data.data(), std::min(size, texels.size()));
    for (const auto& [entry, color] : texture.Colors) memcpy(&colors[entry * sizeof(color)], &color, sizeof(color));
    return DecodeTexture(attributes | texture.Wrap, 0, texels.data(), colors.data());
}

}

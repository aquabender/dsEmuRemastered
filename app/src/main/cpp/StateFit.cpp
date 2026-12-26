#include "StateFit.h"

#include <cstring>
#include <optional>

namespace Twinleaf::StateFit
{
namespace
{
// A state starts with "MELN", its version and its length. Then come its sections. Each has a name, its
// length, which includes these 16 bytes, and 8 unused bytes.
constexpr size_t HeaderSize = 16;

struct Part
{
    const uint8_t* data = nullptr;
    size_t length = 0;

    uint32_t Number(size_t at) const
    {
        uint32_t value;
        memcpy(&value, data + at, sizeof(value));
        return value;
    }

    bool operator==(const Part& other) const
    {
        return length == other.length && (length == 0 || memcmp(data, other.data, length) == 0);
    }
};

struct Contents
{
    Part version;
    Part console;
    // Its kind and its checksum
    Part cart;
    Part gbaCart;
    Part save;
    Part gbaSave;
};

/// A cartridge writes the length of its save memory and then the memory. Homemade games have none.
bool ReadSave(Part section, size_t start, Part& save)
{
    if (section.length < start + 4) return true;
    const uint32_t length = section.Number(start);
    if (length > section.length - start - 4) return false;
    save = {section.data + start + 4, length};
    return true;
}

/// Nothing if the file is not a complete state. After a power cut a file can have the right size and
/// no content, and the core would then search it forever.
std::optional<Contents> Read(const uint8_t* state, size_t length)
{
    const Part whole{state, length};
    if (length < HeaderSize || memcmp(state, "MELN", 4) != 0 || whole.Number(8) != length) return std::nullopt;

    Contents contents;
    contents.version = {state, 8};
    for (size_t at = HeaderSize; at < length;)
    {
        if (length - at < HeaderSize) return std::nullopt;
        const size_t size = whole.Number(at + 4);
        if (size < HeaderSize || size > length - at) return std::nullopt;

        const auto is = [&](const char* name) { return memcmp(state + at, name, 4) == 0; };
        const Part section{state + at + HeaderSize, size - HeaderSize};
        if (is("NDSG") && section.length >= 4)
            contents.console = {section.data, 4};
        else if (is("NDSC") && section.length >= 8)
            contents.cart = {section.data + section.length - 8, 8};
        else if (is("NDCS") && !ReadSave(section, 12, contents.save))
            return std::nullopt;
        else if (is("GBAC") && section.length >= 8)
            contents.gbaCart = {section.data, 8};
        // Only games (0x1..) have a save there, and not a rumble or memory pak.
        else if (is("GBCS") && contents.gbaCart.length > 0 && contents.gbaCart.Number(0) >> 8 == 1
                && !ReadSave(section, 6, contents.gbaSave))
            return std::nullopt;
        at += size;
    }
    if (contents.console.length == 0 || contents.cart.length == 0 || contents.gbaCart.length == 0) return std::nullopt;
    return contents;
}
}

Result Compare(const uint8_t* state, size_t length, const uint8_t* game, size_t gameLength)
{
    const auto then = Read(state, length);
    const auto now = Read(game, gameLength);
    if (!then || !now) return None;
    // The DSi (1) also changes its internal storage, which a state does not hold.
    if (now->console.Number(0) & 1) return None;
    if (!(then->version == now->version && then->console == now->console && then->cart == now->cart
            && then->gbaCart == now->gbaCart)) return None;
    return then->save == now->save && then->gbaSave == now->gbaSave ? SameSave : OtherSave;
}
}

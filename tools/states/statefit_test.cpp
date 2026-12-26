// Checks StateFit with states that it builds itself. See test_states.py.
#include "StateFit.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <vector>

#include <sys/mman.h>

using namespace Twinleaf::StateFit;
using Bytes = std::vector<uint8_t>;

namespace
{
int Passed = 0, Failed = 0;

void Check(const char* name, bool good)
{
    (good ? Passed : Failed)++;
    if (!good) printf("FAILED %s\n", name);
}

void Add(Bytes& bytes, uint32_t value, int size = 4)
{
    for (int i = 0; i < size; i++) bytes.push_back(value >> (8 * i));
}

/// What a state holds about its game, in the order and with the sizes that the core writes.
struct Game
{
    uint16_t major = 13, minor = 0;
    uint32_t console = 0;
    uint32_t type = 0x101, checksum = 0x12345678;
    Bytes save = Bytes(8192, 0xFF);
    uint32_t gbaType = 0, gbaChecksum = 0;
    Bytes gbaSave;
    uint32_t frame = 1;

    Bytes State() const
    {
        Bytes state{'M', 'E', 'L', 'N'};
        Add(state, major, 2);
        Add(state, minor, 2);
        Add(state, 0);
        Add(state, 0);

        const auto section = [&](const char* name, const std::function<void(Bytes&)>& fill) {
            Bytes content;
            fill(content);
            state.insert(state.end(), name, name + 4);
            Add(state, content.size() + 16);
            Add(state, 0);
            Add(state, 0);
            state.insert(state.end(), content.begin(), content.end());
        };
        section("RCHV", [&](Bytes& to) { Add(to, 0); });
        section("NDSG", [&](Bytes& to) { Add(to, console); to.resize(4096, uint8_t(frame)); });
        section("NDSC", [&](Bytes& to) { to.resize(300, uint8_t(frame)); Add(to, type); Add(to, checksum); });
        section("NDCS", [&](Bytes& to) {
            for (int i = 0; i < 3; i++) Add(to, frame);
            if (type >> 8 != 1) return;
            Add(to, save.size());
            to.insert(to.end(), save.begin(), save.end());
            for (int i = 0; i < 6; i++) to.push_back(uint8_t(frame));
        });
        if (console & 1) return Finish(state);
        section("GBAC", [&](Bytes& to) { Add(to, gbaType); Add(to, gbaChecksum); });
        if (gbaType != 0) section("GBCS", [&](Bytes& to) {
            // A memory pak has other content there, which must not be taken for the length of a save.
            for (int i = 0; i < 6; i++) to.push_back(0xEE);
            if (gbaType >> 8 != 1) return to.resize(64, 0xEE);
            Add(to, gbaSave.size());
            to.insert(to.end(), gbaSave.begin(), gbaSave.end());
        });
        section("GPUG", [&](Bytes& to) { to.resize(2048, uint8_t(frame)); });
        return Finish(state);
    }

    static Bytes Finish(Bytes state)
    {
        const uint32_t length = state.size();
        memcpy(&state[8], &length, 4);
        return state;
    }
};

/// The state ends where a forbidden page starts, so that reading one byte too many ends the test.
Result Fit(const Bytes& state, const Bytes& game)
{
    static constexpr size_t Page = 16384, Pages = 4;
    static uint8_t* const memory = [] {
        void* all = mmap(nullptr, (Pages + 1) * Page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        mprotect(static_cast<uint8_t*>(all) + Pages * Page, Page, PROT_NONE);
        return static_cast<uint8_t*>(all);
    }();
    if (state.size() > Pages * Page) abort();
    uint8_t* const start = memory + Pages * Page - state.size();
    if (!state.empty()) memcpy(start, state.data(), state.size());
    return Compare(start, state.size(), game.data(), game.size());
}

Result Fit(const Game& left, const Game& now) { return Fit(left.State(), now.State()); }

/// Where the 16 bytes before the content of a section start.
size_t Find(const Bytes& state, const char* name)
{
    for (size_t at = 16; at < state.size();)
    {
        uint32_t size;
        memcpy(&size, &state[at + 4], 4);
        if (memcmp(&state[at], name, 4) == 0) return at;
        at += size;
    }
    return 0;
}

void SameGame()
{
    Game now, left;
    left.frame = 99;
    Check("another moment of the same game", Fit(left, now) == SameSave);
    left.save[4000] = 7;
    Check("one other byte in the save memory", Fit(left, now) == OtherSave);
    left = now;
    left.save.resize(512, 0xFF);
    Check("a save memory of another size", Fit(left, now) == OtherSave);
    now.type = left.type = 0x201;
    Check("a homemade game has no save memory", Fit(left, now) == SameSave);
    for (uint32_t type : {0x102, 0x103, 0x104})
    {
        now = {};
        now.type = type;
        left = now;
        Check("every kind of cartridge", Fit(left, now) == SameSave);
        left.save.back() = 0;
        Check("every kind of cartridge, other save", Fit(left, now) == OtherSave);
    }
}

void OtherGame()
{
    const Game now;
    Game left = now;
    left.checksum++;
    Check("another game", Fit(left, now) == None);
    left = now;
    left.type = 0x201;
    Check("another kind of cartridge", Fit(left, now) == None);
    left = now;
    left.major = 12;
    Check("an older format", Fit(left, now) == None);
    left = now;
    left.minor = 1;
    Check("a newer format", Fit(left, now) == None);
    left = now;
    left.console = 1;
    Check("a state of a DSi", Fit(left, now) == None);
    Check("a game on a DSi", Fit(left, left) == None && Fit(now, left) == None);
    // A DSi has no GBA slot. It is refused for its internal storage, not only because that slot is missing.
    Bytes state = now.State();
    state[Find(state, "NDSG") + 16] = 1;
    Check("a DSi with a GBA slot", Fit(state, state) == None);
}

void GbaSlot()
{
    Game now;
    now.gbaType = 0x101;
    now.gbaChecksum = 5;
    now.gbaSave = Bytes(1024, 3);
    Game left = now;
    Check("the same GBA game", Fit(left, now) == SameSave);
    left.gbaSave[10] = 4;
    Check("another GBA save", Fit(left, now) == OtherSave);
    left = now;
    left.gbaChecksum = 6;
    Check("another GBA game", Fit(left, now) == None);
    left = now;
    left.gbaType = 0;
    Check("an empty GBA slot", Fit(left, now) == None && Fit(now, left) == None);
    for (uint32_t type : {0x201, 0x202})
    {
        now = {};
        now.gbaType = type;
        Check("a memory or rumble pak", Fit(now, now) == SameSave);
    }
}

void Damaged()
{
    const Bytes now = Game().State();
    Check("a whole file", Fit(now, now) == SameSave);
    int accepted = 0;
    for (size_t length = 0; length < now.size(); length += length < 600 ? 1 : 97)
        accepted += Fit(Bytes(now.begin(), now.begin() + length), now) != None;
    Check("a cut file", accepted == 0);
    Check("a file cut between two sections", Fit(Bytes(now.begin(), now.begin() + Find(now, "GPUG")), now) == None);

    Bytes state = now;
    std::fill(state.begin() + 16, state.end(), 0);
    Check("the right size and no content", Fit(state, now) == None);
    for (const char* name : {"RCHV", "NDSG", "NDSC", "NDCS", "GBAC", "GPUG"})
        for (uint32_t size : {0u, 1u, 15u, 17u, 0x7FFFFFFFu, 0xFFFFFFF0u, 0xFFFFFFFFu})
        {
            state = now;
            memcpy(&state[Find(state, name) + 4], &size, 4);
            Check("a wrong length of a section", Fit(state, now) == None);
        }
    // Shorter than the file, but longer than what is left of it
    for (const char* name : {"NDSG", "NDSC", "NDCS", "GBAC", "GPUG"})
        for (uint32_t more : {1, 8})
        {
            state = now;
            const size_t at = Find(state, name);
            const uint32_t size = state.size() - at + more;
            memcpy(&state[at + 4], &size, 4);
            Check("a section that is longer than the rest", Fit(state, now) == None);
        }
    for (const char* name : {"NDSG", "NDSC", "GBAC"})
    {
        state = now;
        state[Find(state, name)] = 'X';
        Check("a section that is missing", Fit(state, now) == None);
    }
    for (uint32_t size : {8193u + 6, 0x7FFFFFFFu, 0xFFFFFFFFu})
    {
        state = now;
        memcpy(&state[Find(state, "NDCS") + 16 + 12], &size, 4);
        Check("a save memory that does not fit into its section", Fit(state, now) == None);
    }

    // Whatever is in the file, reading it must neither hang nor leave it.
    uint32_t random = 1;
    for (int run = 0; run < 20000; run++)
    {
        state = now;
        for (int i = 0; i < 4; i++)
        {
            random = random * 1664525 + 1013904223;
            // Mostly in the headers, where it hurts.
            const size_t at = i % 2 == 0 ? random % 420 : random % state.size();
            state[at] = random >> 24;
        }
        Fit(state, now);
    }
    Check("20000 files with random damage", true);
}
}

int main()
{
    SameGame();
    OtherGame();
    GbaSlot();
    Damaged();
    printf("%d of %d checks passed\n", Passed, Passed + Failed);
    return Failed > 0;
}

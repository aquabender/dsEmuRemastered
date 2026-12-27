// Checks the widescreen patch and the shape measurement without a game or OpenGL. Run it with test_widescreen.py.
#include <cmath>
#include <map>
#include <stdio.h>

#include "Widescreen.h"

using namespace Twinleaf;

namespace
{
constexpr float Tall = 1.2f, Full = 4.f / 3; // 16:10 and 16:9
int failures = 0, checks = 0;

#define CHECK(condition) \
    do { checks++; if (!(condition)) { failures++; printf("FAILED line %d: %s\n", __LINE__, #condition); } } while (0)

struct Memory
{
    mutable std::map<uint32_t, uint16_t> Cells;
    mutable int Writes = 0;
    uint16_t Read(uint32_t address) const { return Cells[address]; }
    void Write(uint32_t address, uint16_t value) const { Cells[address] = value; Writes++; }
};

void patches()
{
    const WidePatch patch({{{0x02000010, 0x1555, 0x199A}}, {{0x02000020, 0x1555, 0x199A}, {0x02000022, 0, 1}}});
    Memory memory{{{0x02000010, 0x1555}, {0x02000020, 0x1555}, {0x02000022, 0}, {0x02000030, 0x1555}}};
    const auto original = memory.Cells;

    CHECK(patch.Apply(memory));
    CHECK(memory.Cells[0x02000010] == 0x199A && memory.Cells[0x02000020] == 0x199A && memory.Cells[0x02000022] == 1);
    CHECK(memory.Cells[0x02000030] == 0x1555);
    CHECK(memory.Writes == 3);
    CHECK(patch.Apply(memory) && memory.Writes == 3); // nothing left to write

    // The game loads part of its data again.
    memory.Cells[0x02000022] = 0;
    CHECK(patch.Apply(memory) && memory.Writes == 4 && memory.Cells[0x02000022] == 1);
    patch.Restore(memory);
    CHECK(memory.Cells == original);

    // One unknown number keeps its whole group untouched, but not the others.
    memory.Cells[0x02000022] = 7;
    memory.Writes = 0;
    CHECK(patch.Apply(memory) && memory.Writes == 1 && memory.Cells[0x02000020] == 0x1555);
    memory.Cells[0x02000010] = 0x2666;
    memory.Writes = 0;
    CHECK(!patch.Apply(memory) && memory.Writes == 0);
    patch.Restore(memory);
    CHECK(memory.Writes == 0);
    CHECK(!WidePatch().Apply(memory));
    CHECK(WidePatch().Empty() && !patch.Empty());
}

/// Wide 3D moves the limits inside of instructions. The rest of an instruction only has to be the right one.
void limits()
{
    const WidePatch patch({{{0x02000010, 0x0A01, 0x0EBF}, {0x02000012, 0xE3A0, 0xE3A0}}});
    Memory memory{{{0x02000010, 0x0A01}, {0x02000012, 0xE3A0}}};
    CHECK(patch.Apply(memory) && memory.Writes == 1 && memory.Cells[0x02000010] == 0x0EBF);
    CHECK(patch.Apply(memory) && memory.Writes == 1);
    patch.Restore(memory);
    CHECK(memory.Writes == 2 && memory.Cells[0x02000010] == 0x0A01);

    // Another part of the game is loaded there.
    memory.Cells[0x02000012] = 0xE1A0;
    memory.Writes = 0;
    CHECK(!patch.Apply(memory));
    patch.Restore(memory);
    CHECK(memory.Writes == 0 && memory.Cells[0x02000010] == 0x0A01);
}

struct Camera
{
    int32_t Matrix[16] = {};

    /// The usual projection for a 45 degree view, turned sideways by an angle like some games do.
    static Camera Perspective(float ratio, float angle = 0)
    {
        const float y = 1 / std::tan(.3927f), x = y / ratio, c = std::cos(angle), s = std::sin(angle);
        Camera camera;
        const float m[16] = {x * c, 0, s, s, 0, y, 0, 0, x * s, 0, -c, -c, .3f * x, -2 * y, 5, 5};
        for (int i = 0; i < 16; i++) camera.Matrix[i] = int32_t(std::lround(m[i] * 4096));
        return camera;
    }

    static Camera Flat(float width, float height)
    {
        Camera camera;
        camera.Matrix[0] = int32_t(2 / width * 4096 * 64);
        camera.Matrix[5] = int32_t(-2 / height * 4096 * 64);
        camera.Matrix[10] = camera.Matrix[15] = 4096;
        return camera;
    }
};

void draw(ViewShape& view, const Camera& camera, int polygons, uint32_t width = 256, uint32_t height = 192)
{
    for (int i = 0; i < polygons; i++) view.Polygon(camera.Matrix, width, height);
}

/// The shape a single camera ends up with.
float shape(float wanted, const Camera& camera, uint32_t width = 256, uint32_t height = 192)
{
    ViewShape view;
    view.Want(wanted);
    draw(view, camera, 10, width, height);
    view.Picture(true, true);
    return view.Picture(true, true);
}

void shapes()
{
    constexpr float classic = 4.f / 3;
    CHECK(shape(Tall, Camera::Perspective(classic)) == 1);
    CHECK(shape(Full, Camera::Perspective(classic)) == 1);
    CHECK(shape(Tall, Camera::Perspective(classic * 1.2f)) == Tall);
    CHECK(shape(Full, Camera::Perspective(classic * classic)) == Full);
    // The exact numbers that games use for 4:3 vary a little.
    for (const int ratio : {0x1547, 0x1548, 0x1555, 0x155C})
    {
        CHECK(shape(Tall, Camera::Perspective(ratio / 4096.f)) == 1);
        CHECK(shape(Tall, Camera::Perspective(ratio * 1.2f / 4096)) == Tall);
        CHECK(shape(Full, Camera::Perspective(ratio * classic / 4096)) == Full);
    }
    // Some games multiply the camera into the projection.
    for (float angle = -3; angle < 3; angle += .25f)
    {
        CHECK(shape(Tall, Camera::Perspective(classic, angle)) == 1);
        CHECK(shape(Tall, Camera::Perspective(classic * 1.2f, angle)) == Tall);
        CHECK(shape(Full, Camera::Perspective(classic * classic, angle)) == Full);
    }
    // A film scene with black bars, and two players side by side.
    CHECK(shape(Tall, Camera::Perspective(2.4f), 256, 107) == 1);
    CHECK(shape(Tall, Camera::Perspective(2.4f * 1.2f), 256, 107) == Tall);
    CHECK(shape(Full, Camera::Perspective(2.f / 3), 128, 192) == 1);
    CHECK(shape(Full, Camera::Perspective(2.f / 3 * classic), 128, 192) == Full);
    // A flat world can be wide too. An empty matrix or viewport says nothing.
    CHECK(shape(Tall, Camera::Flat(256 * 1.2f, 192)) == Tall);
    CHECK(shape(Tall, Camera()) == 1);
    CHECK(shape(Tall, Camera::Perspective(classic * 1.2f), 0, 192) == 1);
}

void pictures()
{
    const Camera classic = Camera::Perspective(4.f / 3), wide = Camera::Perspective(1.6f), flat = Camera::Flat(256, 192);
    ViewShape view;
    view.Want(Tall);

    // Polygons become visible one picture after they were drawn.
    draw(view, wide, 300);
    CHECK(view.Picture(true, true) == 1);
    CHECK(view.Picture(true, false) == Tall);
    // A game at 30 pictures per second shows the same one twice.
    draw(view, classic, 300);
    CHECK(view.Picture(true, true) == Tall);
    CHECK(view.Picture(true, false) == 1);

    // Flat text on top and a small extra camera do not outvote the world.
    draw(view, wide, 300);
    draw(view, flat, 900);
    draw(view, classic, 40);
    view.Picture(true, true);
    CHECK(view.Picture(true, false) == Tall);

    // 3D on both LCDs alternates between them and must not flicker.
    for (int i = 0; i < 20; i++) CHECK(view.Picture(i % 2 == 0, false) == Tall);
    // A flat menu falls back to 4:3 after a moment, and the world comes back at once.
    CHECK(view.Picture(false, false) == Tall && view.Picture(false, false) == Tall);
    CHECK(view.Picture(false, false) == 1 && view.Picture(false, false) == 1);
    CHECK(view.Picture(true, false) == Tall);
    // A menu that is drawn flat with the 3D hardware counts as a menu.
    draw(view, flat, 50);
    view.Picture(true, true);
    for (int i = 0; i < 3; i++) CHECK(view.Picture(true, false) == Tall);
    CHECK(view.Picture(true, false) == 1);

    // Changing the wanted shape also judges the matrix that is already loaded.
    view.Want(Full);
    draw(view, wide, 1);
    view.Picture(true, true);
    CHECK(view.Picture(true, false) == Full);
}
}

int main()
{
    patches();
    limits();
    shapes();
    pictures();
    printf("%d of %d checks passed\n", checks - failures, checks);
    return failures != 0;
}

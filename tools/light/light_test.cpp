// Checks how the app turns the depth of a frame into distance, and where it puts the sun, with frames that a game could
// send. See test_light.py.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <random>
#include <vector>

#include "GPU3D.h"
#include "SunView.h"
#include "ViewDepth.h"

using namespace melonDS;
using Twinleaf::SunView;
using Twinleaf::ViewDepth;

namespace
{
int passed = 0, failed = 0;

#define CHECK(what) check(what, #what, __LINE__)
void check(bool good, const char* what, int line)
{
    if (good) passed++;
    else
    {
        failed++;
        printf("FAILED line %d: %s\n", line, what);
    }
}

/// How a game looks at its world. It only sees what lies between the two planes.
struct Lens { float Near, Far, View; };

struct Frame
{
    struct Place { float X, Y, Distance; };
    struct Part { Polygon Shape {}; Vertex Corners[10] {}; };

    bool WBuffer = false;
    std::vector<std::unique_ptr<Part>> Parts;
    std::vector<const Polygon*> List;

    Polygon& add(const Lens& lens, const std::vector<Place>& places)
    {
        auto& part = *Parts.emplace_back(std::make_unique<Part>());
        for (size_t i = 0; i < places.size(); i++)
        {
            const Place& at = places[i];
            const float scale = 1 / std::tan(lens.View / 2), z = ((lens.Far + lens.Near) * at.Distance - 2 * lens.Far * lens.Near) / (lens.Far - lens.Near);
            corner(part, i, s32(std::lround(at.X * scale * .75f * 4096)), s32(std::lround(at.Y * scale * 4096)), s32(std::lround(z * 4096)), s32(std::lround(at.Distance * 4096)));
        }
        return finish(part, places.size());
    }

    /// Without perspective, in pixels.
    Polygon& flat(int x, int y, int width, int height, int z = -4000, int w = 4096)
    {
        auto& part = *Parts.emplace_back(std::make_unique<Part>());
        const int corners[4][2] = {{x, y}, {x + width, y}, {x + width, y + height}, {x, y + height}};
        for (int i = 0; i < 4; i++) corner(part, i, (corners[i][0] - 128) * w / 128, (96 - corners[i][1]) * w / 96, z, w);
        return finish(part, 4);
    }

    std::optional<ViewDepth> find() { return ViewDepth::Find(List.data(), int(List.size())); }

private:
    /// As the core does it.
    void corner(Part& part, size_t i, s32 x, s32 y, s32 z, s32 w)
    {
        Vertex& vertex = part.Corners[i];
        vertex.Position[0] = x, vertex.Position[1] = y, vertex.Position[2] = z, vertex.Position[3] = w;
        if (w > 0)
        {
            vertex.FinalPosition[0] = s32((s64(x) + w) * 128 / w);
            vertex.FinalPosition[1] = s32((s64(-y) + w) * 96 / w);
            vertex.HiresPosition[0] = s32((s64(x) + w) * 2048 / w);
            vertex.HiresPosition[1] = s32((s64(-y) + w) * 1536 / w);
        }
        part.Shape.Vertices[i] = &vertex;
        const s64 depth = WBuffer ? w : w ? (s64(z) * 0x4000 / w + 0x3FFF) * 0x200 : 0x7FFE00;
        part.Shape.FinalZ[i] = s32(std::clamp<s64>(depth, 0, 0xFFFFFF));
    }

    Polygon& finish(Part& part, size_t corners)
    {
        part.Shape.NumVertices = u32(corners);
        part.Shape.WBuffer = WBuffer;
        List.push_back(&part.Shape);
        return part.Shape;
    }
};

/// The largest error of the distance at all corners of the first surfaces.
float error(const Frame& frame, const ViewDepth& depth, size_t surfaces)
{
    float worst = 0;
    for (size_t i = 0; i < surfaces; i++)
        for (u32 k = 0; k < frame.List[i]->NumVertices; k++)
        {
            const float real = frame.List[i]->Vertices[k]->Position[3] / 4096.f;
            worst = std::max(worst, std::abs(depth.Distance(frame.List[i]->FinalZ[k] / 16777216.f) / real - 1));
        }
    return worst;
}

/// A floor, two walls and a box, seen from above.
size_t room(Frame& frame, const Lens& lens, float size)
{
    const float s = size;
    frame.add(lens, {{-4 * s, -s, 3 * s}, {4 * s, -s, 3 * s}, {4 * s, 2 * s, 12 * s}, {-4 * s, 2 * s, 12 * s}});
    frame.add(lens, {{-4 * s, -s, 3 * s}, {-4 * s, 2 * s, 12 * s}, {-4 * s, 5 * s, 11 * s}, {-4 * s, 2 * s, 2 * s}});
    frame.add(lens, {{4 * s, -s, 3 * s}, {4 * s, 2 * s, 12 * s}, {4 * s, 5 * s, 11 * s}});
    frame.add(lens, {{-s, 0, 5 * s}, {s, 0, 5 * s}, {s, s, 4.7f * s}, {-s, s, 4.7f * s}});
    return frame.List.size();
}

/// A floor of several pieces, one behind the other.
size_t ground(Frame& frame, const Lens& lens, int pieces)
{
    for (int i = 0; i < pieces; i++)
    {
        const float front = 3 + 20.f * i / pieces, back = 3 + 20.f * (i + 1) / pieces;
        frame.add(lens, {{-1, -1, front}, {1, -1, front}, {1, -1, back}, {-1, -1, back}});
    }
    return frame.List.size();
}

/// A player who looks down at a world with x to the right, y up and z ahead.
struct Camera
{
    float Down, Height;
    Frame::Place operator()(float x, float y, float z) const
    {
        const float s = std::sin(Down), c = std::cos(Down), up = y - Height;
        return {x, up * c + z * s, z * c - up * s};
    }
};

float dot(const float (&a)[3], float x, float y, float z) { return a[0] * x + a[1] * y + a[2] * z; }

/// A place in front of the player as the sun sees it.
std::vector<float> seen(const SunView& view, const Frame::Place& at)
{
    std::vector<float> result;
    for (const auto& line : view.Lines) result.push_back(line[0] * at.X - line[1] * at.Y + line[2] * at.Distance + line[3]);
    return result;
}

void sun()
{
    const Lens lens {.5f, 100, .7f};
    const float half = std::tan(lens.View / 2);
    const float exact[2] = {half / .75f, half};
    // The angle between the sun and the way up is always the same.
    const float high = 1 / std::sqrt(1 + .8f * .8f + .45f * .45f);
    for (const float down : {.3f, .6f, .9f, 1.2f})
    {
        const Camera camera {down, 6};
        const float z = 6 / std::tan(down);
        Frame frame;
        const auto quad = [&](std::array<float, 3> a, std::array<float, 3> b, std::array<float, 3> c, std::array<float, 3> d) {
            frame.add(lens, {camera(a[0], a[1], a[2]), camera(b[0], b[1], b[2]), camera(c[0], c[1], c[2]), camera(d[0], d[1], d[2])});
        };
        for (int i = -2; i < 2; i++) quad({i * 1.f, 0, z - 2}, {i + 1.f, 0, z - 2}, {i + 1.f, 0, z + 2}, {i * 1.f, 0, z + 2});
        // A house with a large front and a roof on both sides.
        quad({-1, 0, z}, {1, 0, z}, {1, 1.5f, z}, {-1, 1.5f, z});
        quad({-1, 1.5f, z}, {0, 2, z}, {0, 2, z + 2}, {-1, 1.5f, z + 2});
        quad({1, 1.5f, z}, {0, 2, z}, {0, 2, z + 2}, {1, 1.5f, z + 2});
        SunView view;
        CHECK(view.Find(frame.List.data(), int(frame.List.size()), 256, 192, exact));
        const float s = std::sin(down), c = std::cos(down);
        CHECK(std::abs(dot(view.Sun, 0, -c, -s) - high) < .01f);
        CHECK(view.Sun[0] < -.4f && std::abs(dot(view.Sun, view.Sun[0], view.Sun[1], view.Sun[2]) - 1) < .001f);
        bool inside = true;
        for (const Polygon* shape : frame.List)
            for (u32 k = 0; k < shape->NumVertices; k++)
            {
                const auto at = std::find_if(frame.Parts.begin(), frame.Parts.end(), [&](const auto& part) { return &part->Shape == shape; });
                const Vertex& corner = (*at)->Corners[k];
                const float away = corner.Position[3] / 4096.f;
                for (const float value : seen(view, {(corner.HiresPosition[0] / 2048.f - 1) * exact[0] * away, (1 - corner.HiresPosition[1] / 1536.f) * exact[1] * away, away}))
                    inside = inside && std::abs(value) <= 1;
            }
        CHECK(inside);
        // The shadow of a post falls to the right on the ground: one place after the other on the way of the light.
        const float back = .45f, right = .8f;
        const auto top = seen(view, camera(.5f, 1, z - 1)), shadow = seen(view, camera(.5f + right, 0, z - 1 + back)), foot = seen(view, camera(.5f, 0, z - 1));
        CHECK(std::abs(top[0] - shadow[0]) < .01f && std::abs(top[1] - shadow[1]) < .01f && shadow[2] > top[2] + .05f);
        CHECK(std::abs(foot[0] - shadow[0]) + std::abs(foot[1] - shadow[1]) > .05f);

        // With a lens that is not the one of the game, the ground looks tilted. The sun is tilted with it.
        const float wrong[2] = {exact[0] * 2, exact[1] * 2};
        SunView other;
        CHECK(other.Find(frame.List.data(), int(frame.List.size()), 256, 192, wrong) && other.Sun[0] < -.3f);
        CHECK(std::abs(dot(other.Sun, 0, -c / 2, -s) / std::sqrt(c * c / 4 + s * s) - high) < .01f);
    }
    {
        // Two slopes beside each other. The camera moves, and now the other one is larger.
        const Camera camera {.8f, 6};
        const auto slopes = [&](Frame& frame, float width) {
            frame.add(lens, {camera(-width, 0, 5), camera(0, 0, 5), camera(0, 0, 8), camera(-width, 0, 8)});
            frame.add(lens, {camera(0, 0, 5), camera(1, .8f, 5), camera(1, .8f, 8), camera(0, 0, 8)});
        };
        Frame wide, narrow;
        slopes(wide, 2);
        slopes(narrow, 1.f);
        SunView view, fresh;
        CHECK(view.Find(wide.List.data(), 2, 256, 192, exact));
        const float before[3] = {view.Sun[0], view.Sun[1], view.Sun[2]};
        CHECK(view.Find(narrow.List.data(), 2, 256, 192, exact) && dot(before, view.Sun[0], view.Sun[1], view.Sun[2]) > .999f);
        CHECK(fresh.Find(narrow.List.data(), 2, 256, 192, exact) && dot(before, fresh.Sun[0], fresh.Sun[1], fresh.Sun[2]) < .95f);
        view.Forget();
        CHECK(view.Find(narrow.List.data(), 2, 256, 192, exact) && view.Sun[0] == fresh.Sun[0]);
        // The flat ground is gone.
        CHECK(view.Find(wide.List.data(), 1, 256, 192, exact) && dot(before, view.Sun[0], view.Sun[1], view.Sun[2]) > .999f);
    }
    {
        // Mountains far away do not take the detail from what is close.
        const Camera camera {.5f, 3};
        Frame frame;
        for (int i = 0; i < 6; i++) frame.add(lens, {camera(-2, 0, 4 + i), camera(2, 0, 4 + i), camera(2, 0, 5 + i), camera(-2, 0, 5 + i)});
        SunView near, far;
        CHECK(near.Find(frame.List.data(), int(frame.List.size()), 256, 192, exact));
        frame.add(lens, {camera(-30, 0, 90), camera(30, 0, 90), camera(0, 25, 95)});
        CHECK(far.Find(frame.List.data(), int(frame.List.size()), 256, 192, exact));
        const auto size = [](const SunView& view) { return std::sqrt(view.Lines[0][0] * view.Lines[0][0] + view.Lines[0][1] * view.Lines[0][1] + view.Lines[0][2] * view.Lines[0][2]); };
        CHECK(size(far) < size(near) && size(far) > size(near) / 8);
    }
    {
        // Only a wall, a ceiling, flat numbers or nothing.
        const Camera camera {0, 1};
        Frame frame;
        SunView view;
        CHECK(!view.Find(frame.List.data(), 0, 256, 192, exact));
        frame.add(lens, {camera(-1, 0, 5), camera(1, 0, 5), camera(1, 2, 5), camera(-1, 2, 5)});
        frame.add(lens, {camera(-1, 2, 3), camera(1, 2, 3), camera(1, 2, 5), camera(-1, 2, 5)});
        frame.flat(0, 0, 64, 16);
        CHECK(!view.Find(frame.List.data(), int(frame.List.size()), 256, 192, exact));
        frame.add(lens, {camera(-1, 0, 3), camera(1, 0, 3), camera(1, 0, 5), camera(-1, 0, 5)}).Translucent = true;
        CHECK(!view.Find(frame.List.data(), int(frame.List.size()), 256, 192, exact));
        frame.Parts.back()->Shape.Translucent = false;
        CHECK(view.Find(frame.List.data(), int(frame.List.size()), 256, 192, exact) && std::abs(-view.Sun[1] - high) < .01f);
    }
}
}

int main()
{
    const Lens lenses[] = {{.1f, 100, .8f}, {1, 60, .4f}, {.5f, 500, 1.2f}, {4, 40, .3f}};
    for (const Lens& lens : lenses)
        for (const float size : {lens.Near * .7f, std::min(lens.Near * 2, lens.Far / 14), lens.Far / 13})
        {
            // The DS has 32768 steps for the depth of a corner, and far away one of them is a long way.
            const float rounding = .003f + 12 * size / lens.Near / 16384;
            Frame frame;
            const size_t count = room(frame, lens, size);
            const auto found = frame.find();
            CHECK(found && !found->Straight && error(frame, *found, count) < rounding);

            // The W buffer has the distance itself.
            Frame straight;
            straight.WBuffer = true;
            room(straight, lens, size);
            const auto direct = straight.find();
            CHECK(direct && direct->Straight && error(straight, *direct, count) < .0001f);
        }
    {
        // A score, letters and a border over the scene, and pictures that always face the player.
        Frame frame;
        const size_t count = room(frame, lenses[0], 1);
        for (int i = 0; i < 40; i++) frame.flat(i * 6, 4, 8, 8, -4000 + i);
        frame.flat(0, 0, 256, 192, 4000);
        for (int i = 1; i < 20; i++) frame.add(lenses[0], {{-2, -2, float(i)}, {2, -2, float(i)}, {2, 2, float(i)}, {-2, 2, float(i)}});
        const auto found = frame.find();
        CHECK(found && error(frame, *found, count) < .02f);
    }
    {
        // A sky through another lens. It is larger than every other surface, but not than all of them together.
        const Lens lens {1, 60, .8f}, other {2, 30, .8f};
        Frame frame;
        const size_t count = ground(frame, lens, 24);
        frame.add(other, {{-3, 9, 20.7f}, {3, 9, 20.7f}, {3, 4, 29}, {-3, 4, 29}});
        auto found = frame.find();
        CHECK(found && error(frame, *found, count) < .01f);
        // Both lines cross at its front, so that end alone says nothing.
        CHECK(found && std::abs(found->Distance(frame.List.back()->FinalZ[0] / 16777216.f) / 20.7f - 1) < .02f);
        // Without anything else, the sky is all there is.
        frame.List.erase(frame.List.begin(), frame.List.end() - 1);
        found = frame.find();
        CHECK(found && error(frame, *found, 1) < .01f);
    }
    {
        // A small model of many surfaces through its own lens, drawn before the ground.
        const Lens lens {1, 60, .8f};
        Frame frame, model;
        const size_t count = ground(frame, lens, 4);
        for (int i = 0; i < 60; i++)
            model.add(lenses[3], {{i * .02f, 0, 5 + i * .1f}, {i * .02f + .1f, 0, 5 + i * .1f}, {i * .02f, .1f, 7 + i * .1f}});
        frame.List.insert(frame.List.end(), model.List.begin(), model.List.end());
        std::rotate(frame.List.begin(), frame.List.begin() + count, frame.List.end());
        const auto found = frame.find();
        std::rotate(frame.List.begin(), frame.List.end() - count, frame.List.end());
        CHECK(found && error(frame, *found, count) < .01f);
    }
    {
        // Behind the last plane the depth stays the same while the distance grows.
        const Lens lens {1, 60, .8f};
        Frame frame;
        const size_t count = ground(frame, lens, 6);
        Polygon& far = frame.add(lens, {{-90, -60, 70}, {90, -60, 70}, {90, 60, 200}, {-90, 60, 200}});
        CHECK(far.FinalZ[0] == 0xFFFFFF && far.FinalZ[2] == 0xFFFFFF);
        const auto found = frame.find();
        CHECK(found && error(frame, *found, count) < .01f);
        frame.List.assign(1, &far);
        CHECK(!frame.find());
    }
    {
        // Many small surfaces know the line well although each one alone is rounded.
        std::mt19937 random(7);
        std::uniform_real_distribution<float> place(-3, 3), distance(4, 30), step(.1f, 1);
        Frame frame;
        for (int i = 0; i < 600; i++)
        {
            const float x = place(random), y = place(random), d = distance(random), s = step(random);
            frame.add(lenses[0], {{x, y, d}, {x + s, y, d + s}, {x, y + s, d + s / 2}});
        }
        const auto found = frame.find();
        CHECK(found && error(frame, *found, frame.List.size()) < .008f);
    }
    {
        Frame none;
        CHECK(!none.find());
        none.flat(0, 0, 256, 192);
        none.flat(8, 8, 64, 16, 100);
        none.flat(8, 8, 64, 16, 100, 8192);
        CHECK(!none.find());
        // Something that only faces the player says nothing.
        none.add(lenses[0], {{-2, -2, 7}, {2, -2, 7}, {2, 2, 7}, {-2, 2, 7}});
        CHECK(!none.find());
        // Almost the same.
        none.add(lenses[0], {{-2, -2, 7}, {2, -2, 7}, {2, 2, 7.1f}, {-2, 2, 7.1f}});
        CHECK(!none.find());
        // Neither do see-through surfaces, masks and what the core leaves out.
        room(none, lenses[0], 1);
        for (size_t i = 5; i < none.List.size(); i++)
        {
            Polygon& shape = none.Parts[i]->Shape;
            (i % 3 == 0 ? shape.Translucent : i % 3 == 1 ? shape.IsShadowMask : shape.Degenerate) = true;
        }
        CHECK(!none.find());
        // A corner behind the player.
        Frame behind;
        behind.add(lenses[0], {{-2, -2, 7}, {2, -2, 9}, {2, 2, 7}}).Vertices[0]->Position[3] = 0;
        CHECK(!behind.find());
        room(behind, lenses[0], 1);
        CHECK(behind.find().has_value());
    }
    {
        Frame frame;
        CHECK(ViewDepth::IsFlat(frame.flat(0, 0, 8, 8)));
        CHECK(ViewDepth::IsFlat(frame.flat(0, 0, 8, 8, 0, 8192)));
        CHECK(!ViewDepth::IsFlat(frame.flat(0, 0, 8, 8, 0, 5000)));
        CHECK(!ViewDepth::IsFlat(frame.add(lenses[0], {{0, 0, 1}, {1, 0, 1}, {1, 1, 2}})));
    }
    sun();
    printf("%d of %d checks passed\n", passed, passed + failed);
    return failed > 0;
}

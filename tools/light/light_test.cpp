// Checks how the app turns the depth of a frame into distance, and where it puts the sun, with frames that a game could
// send. See test_light.py.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <random>
#include <vector>

#include "EachLcd.h"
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

/// The sun and what it needs to know about the picture, as the renderer keeps them.
struct Sunny : SunView
{
    Twinleaf::ViewSamples Samples;
};

/// How a game looks at its world. It only sees what lies between the two planes.
struct Lens { float Near, Far, View; };

struct Place { float X, Y, Distance; };
using Matrix = std::array<s32, 16>;

struct Frame
{
    struct Part
    {
        Polygon& Shape;
        Vertex Corners[10] {};
        /// Solid, with only a front side, and without a texture.
        u32 Attributes = 31 << 16 | 1 << 7, Texture = 0, Palette = 0;
    };

    bool WBuffer = false;
    /// The polygons lie one after the other, as in the memory of the DS. Each one knows with which matrix it came.
    std::unique_ptr<Polygon[]> Memory = std::make_unique<Polygon[]>(2048);
    std::vector<Matrix> Sent;
    Matrix Now {};
    std::vector<std::unique_ptr<Part>> Parts;
    std::vector<const Polygon*> List;

    Polygon& add(const Lens& lens, const std::vector<Place>& places)
    {
        auto& part = next();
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
        auto& part = next();
        const int corners[4][2] = {{x, y}, {x + width, y}, {x + width, y + height}, {x, y + height}};
        for (int i = 0; i < 4; i++) corner(part, i, (corners[i][0] - 128) * w / 128, (96 - corners[i][1]) * w / 96, z, w);
        return finish(part, 4);
    }

    std::optional<ViewDepth> find() { return ViewDepth::Find(List.data(), int(List.size())); }

    /// The game sends all of it, and the picture gets a sun.
    bool find(Sunny& view, int width = 256)
    {
        for (size_t i = 0; i < Sent.size(); i++) SunView::OnPolygon(int(i), reinterpret_cast<const s32 (&)[16]>(*Sent[i].data()));
        return view.Find(List.data(), int(List.size()), Memory.get(), view.Samples, width, 192);
    }

    /// The game sends all surfaces, and then this is the frame to draw.
    void send(const u32 (&viewport)[6] = Whole) const
    {
        SunView::Watch(true);
        SunView::OnFrame();
        for (const auto& part : Parts) SunView::OnSurface(part->Corners, int(part->Shape.NumVertices), part->Attributes, part->Texture, part->Palette, viewport);
        SunView::OnFrame();
    }

    static constexpr u32 Whole[6] = {0, 191, 255, 0, 256, 192};

private:
    Part& next()
    {
        Sent.push_back(Now);
        return *Parts.emplace_back(new Part {Memory[Parts.size()]});
    }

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

/// A player who looks down at a world with x to the right, y up and z ahead, and who may turn on the spot.
struct Camera
{
    float Down, Height, Turn = 0;

    /// A direction of the world as the player sees it.
    Place way(float x, float y, float z) const
    {
        const float s = std::sin(Down), c = std::cos(Down);
        const float side = x * std::cos(Turn) - z * std::sin(Turn), ahead = x * std::sin(Turn) + z * std::cos(Turn);
        return {side, y * c + ahead * s, ahead * c - y * s};
    }
    Place operator()(float x, float y, float z) const { return way(x, y - Height, z); }

    /// The matrix of something that has turned around its own axis and is drawn at this size.
    Matrix matrix(const Lens& lens, float turn = 0, float size = 1) const
    {
        const float s = std::sin(turn) * size, c = std::cos(turn) * size, scale = 4096 / std::tan(lens.View / 2);
        const Place axes[3] = {way(c, 0, s), way(0, size, 0), way(-s, 0, c)};
        Matrix result {};
        for (int i = 0; i < 3; i++)
        {
            result[i * 4] = s32(std::lround(axes[i].X * scale * .75f));
            result[i * 4 + 1] = s32(std::lround(axes[i].Y * scale));
            result[i * 4 + 3] = s32(std::lround(axes[i].Distance * 4096));
        }
        return result;
    }
};

float dot(const float (&a)[3], const Place& b) { return a[0] * b.X - a[1] * b.Y + a[2] * b.Distance; }
float dot(const float (&a)[3], const float (&b)[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

/// A place in front of the player as the sun sees it.
std::array<float, 3> seen(const SunView& view, const Place& at)
{
    std::array<float, 3> result {};
    for (int i = 0; i < 3; i++) result[i] = view.Lines[i][0] * at.X - view.Lines[i][1] * at.Y + view.Lines[i][2] * at.Distance + view.Lines[i][3];
    return result;
}

/// The other way around.
Place unseen(const SunView& view, const std::array<float, 3>& at)
{
    float place[3] {};
    for (int i = 0; i < 3; i++)
        for (int k = 0; k < 3; k++) place[k] += (at[i] - view.Lines[i][3]) * view.Lines[i][k] / dot({view.Lines[i][0], view.Lines[i][1], view.Lines[i][2]}, {view.Lines[i][0], view.Lines[i][1], view.Lines[i][2]});
    return {place[0], -place[1], place[2]};
}

const Lens usual {.5f, 100, .7f};
/// The angle between the sun and the way up is always the same.
const float high = 1 / std::sqrt(1 + .8f * .8f + .45f * .45f);

void quad(Frame& frame, const Camera& camera, std::array<float, 3> a, std::array<float, 3> b, std::array<float, 3> c, std::array<float, 3> d)
{
    frame.add(usual, {camera(a[0], a[1], a[2]), camera(b[0], b[1], b[2]), camera(c[0], c[1], c[2]), camera(d[0], d[1], d[2])});
}

/// Ground and a house with a large front and a roof on both sides, in the middle of the picture.
void village(Frame& frame, const Camera& camera, float z)
{
    for (int i = -2; i < 2; i++) quad(frame, camera, {i * 1.f, 0, z - 2}, {i + 1.f, 0, z - 2}, {i + 1.f, 0, z + 2}, {i * 1.f, 0, z + 2});
    quad(frame, camera, {-1, 0, z}, {1, 0, z}, {1, 1.5f, z}, {-1, 1.5f, z});
    quad(frame, camera, {-1, 1.5f, z}, {0, 2, z}, {0, 2, z + 2}, {-1, 1.5f, z + 2});
    quad(frame, camera, {1, 1.5f, z}, {0, 2, z}, {0, 2, z + 2}, {1, 1.5f, z + 2});
}

void sun()
{
    for (const float down : {.3f, .6f, .9f, 1.2f})
    {
        const Camera camera {down, 6};
        const float z = 6 / std::tan(down), half = std::tan(usual.View / 2);
        Frame frame;
        frame.Now = camera.matrix(usual);
        village(frame, camera, z);
        Sunny view;
        CHECK(frame.find(view));
        CHECK(std::abs(view.Lens[1] / half - 1) < .001f && std::abs(view.Lens[0] / half * .75f - 1) < .001f);
        CHECK(std::abs(dot(view.Sun, camera.way(0, 1, 0)) - high) < .002f && std::abs(dot(view.Sun, camera.way(1, 0, 0)) + high * .8f) < .002f);
        CHECK(std::abs(dot(view.Sun, view.Sun) - 1) < .001f);
        bool inside = true;
        for (const auto& part : frame.Parts)
            for (u32 k = 0; k < part->Shape.NumVertices; k++)
            {
                const Vertex& corner = part->Corners[k];
                const float away = corner.Position[3] / 4096.f;
                for (const float value : seen(view, {(corner.HiresPosition[0] / 2048.f - 1) * view.Lens[0] * away, (1 - corner.HiresPosition[1] / 1536.f) * view.Lens[1] * away, away}))
                    inside = inside && std::abs(value) <= 1;
            }
        CHECK(inside);
        // The shadow of a post falls to the right and away on the ground, one place after the other on the way of the light.
        const auto top = seen(view, camera(.5f, 1, z - 1)), shadow = seen(view, camera(.5f + .8f, 0, z - 1 + .45f)), foot = seen(view, camera(.5f, 0, z - 1));
        CHECK(std::abs(top[0] - shadow[0]) < .01f && std::abs(top[1] - shadow[1]) < .01f && shadow[2] > top[2] + .05f);
        CHECK(std::abs(foot[0] - shadow[0]) + std::abs(foot[1] - shadow[1]) > .05f);

        // A wider picture of the same place has the same sun.
        for (const auto& part : frame.Parts)
            for (Vertex& corner : part->Corners) corner.HiresPosition[0] += 43 * 16;
        Sunny wide;
        CHECK(frame.find(wide, 256 + 2 * 43) && std::abs(dot(wide.Sun, view.Sun) - 1) < .0001f);
        CHECK(std::abs(seen(wide, camera(.5f, 1, z - 1))[0] - top[0]) < .01f);
    }
    {
        // A game that does not say how it looks at its world. The ground looks tilted with another lens, and so is the sun.
        const Camera camera {.8f, 6};
        Frame frame;
        village(frame, camera, 6);
        Sunny view;
        CHECK(frame.find(view) && view.Lens[1] == .4f && view.Sun[0] < -.4f);
        CHECK(std::abs(dot(view.Sun, camera.way(0, 1, 0)) - high) < .02f);
    }
    {
        // Two slopes beside each other. The camera moves, and now the other one is larger.
        const Camera camera {.8f, 6};
        const auto slopes = [&](Frame& frame, float width, const Matrix& matrix) {
            frame.Now = matrix;
            quad(frame, camera, {-width, 0, 5}, {0, 0, 5}, {0, 0, 8}, {-width, 0, 8});
            quad(frame, camera, {0, 0, 5}, {1, .8f, 5}, {1, .8f, 8}, {0, 0, 8});
        };
        for (const bool upright : {false, true})
        {
            Frame wide, narrow;
            slopes(wide, 2, upright ? camera.matrix(usual) : Matrix {});
            slopes(narrow, 1, upright ? camera.matrix(usual) : Matrix {});
            Sunny view, fresh;
            CHECK(wide.find(view) && std::abs(dot(view.Sun, camera.way(0, 1, 0)) - high) < .02f);
            CHECK(narrow.find(fresh));
            // Things that stand upright tell slopes from the ground. Without them, the larger one is the ground.
            CHECK(std::abs(dot(fresh.Sun, camera.way(0, 1, 0)) - high) < .002f == upright);
            if (!upright) continue;
            CHECK(narrow.find(view) && dot(fresh.Sun, view.Sun) > .99999f);
        }
    }
    {
        // A cart on a slope says that the slope is the ground, and a house beside it says something else. Whatever was
        // the ground stays it until there is much more of the other one.
        const Camera camera {.8f, 6};
        const auto level = [&](Sunny& view, float even, float slope, float rise = .8f, bool strange = false, float error = .002f) {
            const float turn = strange ? .9f : std::atan(rise), s = std::sin(turn), c = std::cos(turn), scale = 4096 / std::tan(usual.View / 2);
            const Place axes[3] = {camera.way(c, s, 0), camera.way(-s, c, 0), camera.way(0, 0, 1)};
            Matrix cart {};
            for (int i = 0; i < 3; i++)
            {
                cart[i * 4] = s32(std::lround(axes[i].X * scale * .75f));
                cart[i * 4 + 1] = s32(std::lround(axes[i].Y * scale));
                cart[i * 4 + 3] = s32(std::lround(axes[i].Distance * 4096));
            }
            Frame frame;
            frame.Now = strange ? cart : camera.matrix(usual);
            quad(frame, camera, {-even, 0, 5}, {0, 0, 5}, {0, 0, 8}, {-even, 0, 8});
            frame.Now = cart;
            quad(frame, camera, {0, 0, 5}, {slope, rise * slope, 5}, {slope, rise * slope, 8}, {0, 0, 8});
            frame.find(view);
            return std::abs(dot(view.Sun, camera.way(0, 1, 0)) - high) < error;
        };
        Sunny first, second;
        CHECK(level(first, 1.5f, .8f) && level(first, 1, 1) && level(first, .9f, 1));
        CHECK(!level(second, .8f, 1.5f) && !level(second, 1, .8f) && !level(second, 1.3f, .8f) && level(second, 3, .4f));
        // The same if nothing stands upright on either of them.
        Sunny other, fresh;
        CHECK(level(other, 1.5f, .8f, .8f, true) && level(other, 1, 1, .8f, true) && !level(fresh, 1, 1, .8f, true) && !level(other, .5f, 1.5f, .8f, true));
        // The shadows do not jump if the other ground is only a little different. Where nothing stands upright, the slope
        // still pulls a little at the end.
        for (const bool strange : {false, true})
        {
            const float error = strange ? .02f : .002f;
            Sunny slow;
            CHECK(!level(slow, .8f, 1.5f, .45f, strange, error));
            int frames = 1;
            while (frames < 300 && !level(slow, 2, .5f, .45f, strange, error)) frames++;
            CHECK(frames > 10 && frames < 90);
        }
    }
    {
        // Mountains far away do not take the detail from what is close.
        const Camera camera {.5f, 3};
        Frame frame;
        frame.Now = camera.matrix(usual);
        for (int i = 0; i < 6; i++) quad(frame, camera, {-2, 0, 4.f + i}, {2, 0, 4.f + i}, {2, 0, 5.f + i}, {-2, 0, 5.f + i});
        Sunny near, far;
        CHECK(frame.find(near));
        frame.add(usual, {camera(-30, 0, 90), camera(30, 0, 90), camera(0, 25, 95)});
        CHECK(frame.find(far));
        const auto size = [](const SunView& view) { return std::sqrt(dot({view.Lines[0][0], view.Lines[0][1], view.Lines[0][2]}, {view.Lines[0][0], view.Lines[0][1], view.Lines[0][2]})); };
        CHECK(size(far) <= size(near) && size(far) > size(near) / 8 && far.End < 40);
    }
    {
        // Only a wall, a ceiling, flat numbers or nothing.
        const Camera camera {0, 1};
        Frame frame;
        Sunny view;
        CHECK(!frame.find(view));
        frame.Now = camera.matrix(usual);
        quad(frame, camera, {-1, 0, 5}, {1, 0, 5}, {1, 2, 5}, {-1, 2, 5});
        quad(frame, camera, {-1, 2, 3}, {1, 2, 3}, {1, 2, 5}, {-1, 2, 5});
        frame.flat(0, 0, 64, 16);
        CHECK(!frame.find(view));
        quad(frame, camera, {-1, 0, 3}, {1, 0, 3}, {1, 0, 5}, {-1, 0, 5});
        frame.Parts.back()->Shape.Translucent = true;
        CHECK(!frame.find(view));
        frame.Parts.back()->Shape.Translucent = false;
        CHECK(frame.find(view) && std::abs(-view.Sun[1] - high) < .01f);
        // The player looks at the wall only. The sun is still there.
        frame.List.resize(1);
        const float before = view.Sun[0];
        CHECK(frame.find(view) && view.Sun[0] == before);
    }
}

/// What the frame that is drawn throws shadows with, for a player who sees all of its surfaces.
struct Shadows
{
    Sunny View;
    std::vector<SunView::Corner> Corners = std::vector<SunView::Corner>(SunView::MostSurfaces * 4);
    int Count = 0;

    explicit Shadows(Frame& frame)
    {
        CHECK(frame.find(View) && SunView::Knows());
        Count = View.Throw(frame.find().value_or(ViewDepth {}), Corners.data());
    }
    /// Whether one of the surfaces has a corner there.
    bool has(const Place& at) const
    {
        for (int i = 0; i < Count * 4; i++)
        {
            const float (&place)[3] = Corners[i].Place;
            if (std::abs(place[0] - at.X) + std::abs(place[1] + at.Y) + std::abs(place[2] - at.Distance) < .02f) return true;
        }
        return false;
    }
};

/// Whether the front of a surface shows to someone who sees these places. This is how the core decides it.
bool front(const std::array<float, 3> (&at)[3])
{
    double from[3], to[3], normal[3], result = 0;
    for (int i = 0; i < 3; i++) from[i] = at[0][i] - at[1][i], to[i] = at[2][i] - at[1][i];
    for (int i = 0; i < 3; i++) normal[i] = from[(i + 1) % 3] * to[(i + 2) % 3] - from[(i + 2) % 3] * to[(i + 1) % 3];
    for (int i = 0; i < 3; i++) result += normal[i] * at[1][i];
    return result < 0;
}

void casters()
{
    const Camera camera {.7f, 6};
    const float z = 6 / std::tan(.7f);
    const auto floor = [&](Frame& frame) {
        frame.Now = camera.matrix(usual);
        // Seen from above, its corners go around counterclockwise. So this is its front.
        for (int i = -2; i < 2; i++) quad(frame, camera, {i * 1.f, 0, z - 2}, {i + 1.f, 0, z - 2}, {i + 1.f, 0, z + 2}, {i * 1.f, 0, z + 2});
    };
    /// One more surface that the player does not see, at three places of the world.
    const auto beside = [&](Frame& frame, std::array<float, 3> a, std::array<float, 3> b, std::array<float, 3> c, const Lens& lens = usual) -> Frame::Part& {
        frame.add(lens, {camera(a[0], a[1], a[2]), camera(c[0], c[1], c[2]), camera(b[0], b[1], b[2])});
        frame.List.pop_back();
        return *frame.Parts.back();
    };
    {
        // Every corner arrives where it is, with everything that the shaders need.
        Frame frame;
        floor(frame);
        auto& part = beside(frame, {0, 1, z}, {1, 1, z}, {0, 1, z - 1});
        part.Attributes |= 0x3F << 24 | 1 << 15 | 3 << 6;
        part.Texture = 5 << 26 | 0x1234, part.Palette = 0x155;
        for (int i = 0; i < 3; i++) part.Corners[i].TexCoords[0] = s16(100 * i - 150), part.Corners[i].TexCoords[1] = s16(7 + i);
        frame.send();
        const Shadows shadows(frame);
        CHECK(shadows.Count == 5);
        for (int i = -2; i <= 2; i++) CHECK(shadows.has(camera(i, 0, z + 2)) && shadows.has(camera(i, 0, z - 2)));
        const auto* last = &shadows.Corners[16];
        CHECK(shadows.has(camera(0, 1, z)) && shadows.has(camera(1, 1, z)) && shadows.has(camera(0, 1, z - 1)));
        CHECK(!std::memcmp(&last[2], &last[3], sizeof *last) && std::memcmp(&last[1], &last[2], sizeof *last));
        for (int i = 0; i < 3; i++)
            CHECK(last[i].Texture[0] == 100 * i - 150 && last[i].Texture[1] == 7 + i && last[i].Attributes[0] == part.Attributes
                && last[i].Attributes[1] == 0x1234 && last[i].Attributes[2] == (5 << 10 | 0x155 << 16));
    }
    {
        // A surface with one side throws a shadow only if the sun sees that side. Someone who stands in the sun looks at
        // it as the core does.
        std::mt19937 random(11);
        std::uniform_real_distribution<float> place(-.6f, .6f);
        int thrown = 0;
        bool good = true;
        for (int i = 0; i < 400; i++)
        {
            Frame frame;
            floor(frame);
            // Where its shadow falls into the picture.
            const float x = place(random) - 1, y = place(random) + 1.2f;
            const auto near = [&](float from) { return from + place(random); };
            auto& part = beside(frame, {near(x), near(y), near(z)}, {near(x), near(y), near(z)}, {near(x), near(y), near(z)});
            if (i & 1) part.Attributes ^= 3 << 6;
            frame.send();
            const Shadows shadows(frame);
            std::array<float, 3> at[3];
            for (int k = 0; k < 3; k++)
            {
                const Vertex& corner = part.Corners[k];
                const float away = corner.Position[3] / 4096.f, half = std::tan(usual.View / 2);
                const auto from = seen(shadows.View, {corner.Position[0] / 4096.f * half / .75f, corner.Position[1] / 4096.f * half, away});
                // The picture of the sun is a mirror picture, which nobody ever sees.
                at[k] = {-from[0], -from[1], 1};
            }
            good = good && shadows.Count == 4 + (front(at) == !(i & 1));
            thrown += shadows.Count - 4;
        }
        CHECK(good && thrown > 120 && thrown < 280);
    }
    {
        // The same surface from both sides, and what decides about it.
        const auto count = [&](u32 attributes, u32 texture, bool turned) {
            Frame frame;
            floor(frame);
            auto& part = turned ? beside(frame, {0, 1, z}, {0, 1, z - 1}, {1, 1, z}) : beside(frame, {0, 1, z}, {1, 1, z}, {0, 1, z - 1});
            part.Attributes = attributes;
            part.Texture = texture;
            frame.send();
            return Shadows(frame).Count - 4;
        };
        const u32 solid = 31 << 16, face = 1 << 7, back = 1 << 6;
        CHECK(count(solid | face, 0, false) == 1 && count(solid | face, 0, true) == 0);
        CHECK(count(solid | back, 0, false) == 0 && count(solid | back, 0, true) == 1);
        CHECK(count(solid | face | back, 0, false) == 1 && count(solid | face | back, 0, true) == 1);
        CHECK(count(solid, 0, false) == 0 && count(solid, 0, true) == 0);
        // Leaves and fences have holes, so the sun sees them from behind as well.
        for (u32 format = 0; format < 8; format++)
            for (const bool hole : {false, true})
                CHECK(count(solid | face, format << 26 | hole << 29, true) == (format == 1 || format == 6 || (hole && format >= 2 && format <= 4)));
        // See-through surfaces and the shadows of the game throw none. Alpha 0 only draws lines.
        CHECK(count(30 << 16 | face, 0, false) == 0 && count(face, 0, false) == 0 && count(solid | face | 3 << 4, 0, false) == 0);
        CHECK(count(solid | face | 1 << 4, 0, false) == 1 && count(solid | face | 2 << 4, 0, false) == 1);
    }
    {
        // Something beside the picture, on the side of the sun, throws its shadow into it. On the other side it does not.
        Frame frame;
        floor(frame);
        beside(frame, {-3.4f, 2.6f, z}, {-2.9f, 2.6f, z}, {-3.4f, 2.6f, z - .5f});
        beside(frame, {9, 2.6f, z}, {9.5f, 2.6f, z}, {9, 2.6f, z - .5f});
        frame.send();
        const Shadows shadows(frame);
        CHECK(shadows.Count == 5 && shadows.has(camera(-3.4f, 2.6f, z)));
        // The same for all sides of what the sun looks at, and for what lies behind it.
        frame.send();
        const Sunny view = Shadows(frame).View;
        const std::array<float, 3> places[] = {{0, 0, -.5f}, {0, 0, -9}, {-1.3f, 0, 0}, {1.3f, 0, 0}, {0, -1.3f, 0}, {0, 1.3f, 0}, {0, 0, 1.3f}};
        for (const auto& at : places)
        {
            Frame other;
            floor(other);
            const auto near = [&](float x, float y) { return unseen(view, {at[0] + x, at[1] + y, at[2]}); };
            other.add(usual, {near(-.1f, -.1f), near(.1f, -.1f), near(0, .1f)});
            other.List.pop_back();
            other.Parts.back()->Attributes |= 3 << 6;
            other.send();
            CHECK(Shadows(other).Count == 4 + (&at < places + 2));
        }
    }
    {
        // High above everything, behind the player. There is room for it, and nothing else moves sideways.
        Frame frame;
        floor(frame);
        frame.send();
        const Shadows before(frame);
        const float up = 20;
        beside(frame, {-.8f * up, up, z - .45f * up}, {1 - .8f * up, up, z - .45f * up}, {-.8f * up, up, z - 1 - .45f * up});
        frame.send();
        const Shadows after(frame);
        CHECK(after.Count == 5);
        const auto old = seen(before.View, camera(1, 0, z)), now = seen(after.View, camera(1, 0, z)), top = seen(after.View, camera(-.8f * up, up, z - .45f * up)), below = seen(after.View, camera(0, 0, z));
        CHECK(old[0] == now[0] && old[1] == now[1] && now[2] <= 1 && now[2] > top[2] + .5f);
        CHECK(top[2] >= -1 && top[2] < -.9f && std::abs(top[0] - below[0]) < .01f && std::abs(top[1] - below[1]) < .01f);
        // The lines still fit to each other.
        float length[2] {};
        for (int i = 0; i < 3; i++) length[0] += before.View.Lines[2][i] * before.View.Sun[i], length[1] += after.View.Lines[2][i] * after.View.Sun[i];
        CHECK(length[0] < 0 && length[1] < 0 && length[1] > length[0]);
        // Something endlessly far away does not take the room of everything else.
        beside(frame, {-.8f * 9, 9, z - .45f * 9}, {1 - .8f * 9, 9, z - .45f * 9}, {-.8f * 4000, 4000, z - .45f * 4000}).Attributes |= 3 << 6;
        frame.send();
        const Shadows far(frame);
        const auto one = seen(far.View, camera(0, 0, z)), other = seen(far.View, camera(0, 1, z));
        CHECK(one[2] - other[2] > .002f);
    }
    {
        // A sky around the player, from both sides.
        Frame frame;
        floor(frame);
        frame.send();
        const float far = Shadows(frame).View.End * 1.2f;
        for (const float x : {-1.f, 1.f})
            for (const float ahead : {-1.f, 1.f}) beside(frame, {x * far, 0, 0}, {0, 0, ahead * far}, {0, 6 + far, 0}).Attributes |= 3 << 6;
        frame.send();
        CHECK(Shadows(frame).Count == 4);
        // A figure in front of everything, through a lens of its own. The W buffer does not know that.
        const Lens other {.05f, 3, .7f};
        beside(frame, {0, 1, z}, {1, 1, z}, {0, 1, z - 1}, other);
        frame.send();
        CHECK(Shadows(frame).Count == 4);
        beside(frame, {0, 1, z}, {1, 1, z}, {0, 1, z - 1});
        frame.send();
        CHECK(Shadows(frame).Count == 5);
        Frame straight;
        straight.WBuffer = true;
        floor(straight);
        beside(straight, {0, 1, z}, {1, 1, z}, {0, 1, z - 1}, other);
        straight.send();
        CHECK(Shadows(straight).Count == 5);
    }
    {
        // Behind the player, where the numbers for the picture turn around.
        Frame frame;
        floor(frame);
        const float up = 9;
        beside(frame, {-.8f * up, up, z - .45f * up - 6}, {2 - .8f * up, up, z - .45f * up - 6}, {-.8f * up, up, z - .45f * up - 9}).Attributes |= 3 << 6;
        beside(frame, {-.8f * up - 1, up, z - .45f * up + 1}, {1 - .8f * up, up, z - .45f * up + 1}, {-.8f * up, up, -9}).Attributes |= 3 << 6;
        CHECK(frame.Parts.back()->Corners[1].Position[3] < 0);
        frame.send();
        CHECK(Shadows(frame).has(camera(-.8f * up, up, -9)));
        // Right beside the player.
        for (const float ahead : {-.1f, 0.f})
        {
            frame.add(usual, {{-6, 3, ahead}, {-5, 3, 8}, {-6, 4, 8}});
            frame.List.pop_back();
            frame.Parts.back()->Attributes |= 3 << 6;
            CHECK(frame.Parts.back()->Corners[0].Position[3] <= 0);
            frame.send();
            CHECK(Shadows(frame).has({-6, 3, ahead}));
        }
    }
    {
        // Letters and pictures without perspective throw no shadow.
        for (const bool straight : {false, true})
        {
            Frame frame;
            frame.WBuffer = straight;
            floor(frame);
            frame.flat(0, 0, 256, 192, 0, 16384);
            frame.flat(0, 0, 256, 192, 0, 8192);
            frame.List.resize(4);
            for (const auto& part : frame.Parts) part->Attributes |= 3 << 6;
            frame.send();
            CHECK(Shadows(frame).Count == 4);
        }
    }
    {
        // A picture that a game draws into a part of the screen.
        Frame frame;
        floor(frame);
        const u32 half[6] = {64, 143, 191, 48, 128, 96};
        frame.send(half);
        Shadows shadows(frame);
        const Place corner = camera(-2, 0, z - 2);
        CHECK(shadows.has({corner.X / 2, corner.Y / 2, corner.Distance}) && !shadows.has({corner.X, corner.Y / 2, corner.Distance}));
        const u32 right[6] = {128, 191, 255, 0, 128, 192};
        frame.send(right);
        const Shadows moved(frame);
        // The middle of the right half is a quarter of the picture to the right.
        CHECK(moved.has({corner.X / 2 + corner.Distance * moved.View.Lens[0] / 2, corner.Y, corner.Distance}));
        const u32 low[6] = {0, 191, 255, 96, 256, 96};
        frame.send(low);
        const Shadows below(frame);
        CHECK(below.has({corner.X, corner.Y / 2 - corner.Distance * below.View.Lens[1] / 2, corner.Distance}));
    }
    {
        // Only frames that were watched from their first surface count.
        Frame frame;
        floor(frame);
        const auto send = [&] {
            for (const auto& part : frame.Parts) SunView::OnSurface(part->Corners, 4, part->Attributes, 0, 0, Frame::Whole);
        };
        Sunny view;
        std::vector<SunView::Corner> corners(SunView::MostSurfaces * 4);
        const auto count = [&] { return view.Throw(*frame.find(), corners.data()); };
        CHECK(frame.find(view));
        SunView::Watch(false);
        SunView::OnFrame();
        send();
        SunView::OnFrame();
        CHECK(!SunView::Knows() && count() == 0);
        send();
        SunView::Watch(true);
        send();
        SunView::OnFrame();
        CHECK(!SunView::Knows() && count() == 0);
        send();
        CHECK(!SunView::Knows());
        SunView::OnFrame();
        CHECK(SunView::Knows() && count() == 4);
        // The game already sends the next frame, and this one is still drawn.
        send();
        send();
        CHECK(count() == 4);
        SunView::OnFrame();
        CHECK(count() == 8);
        SunView::Watch(false);
        CHECK(SunView::Knows() && count() == 8);
        SunView::OnFrame();
        CHECK(SunView::Knows() && count() == 0);
        SunView::OnFrame();
        CHECK(!SunView::Knows());
        // More than there is room for.
        SunView::Watch(true);
        SunView::OnFrame();
        for (int i = 0; i < SunView::MostSurfaces / 4 + 10; i++) send();
        SunView::OnFrame();
        CHECK(count() == SunView::MostSurfaces);
    }
}

/// A flat piece with up to ten corners in front of the player: right, down and away.
struct Piece
{
    float Corners[10][3], Faces[3];
    int Count;

    /// How far away it is on a straight way, and how far that place is from its edge. The latter is negative outside.
    std::array<float, 2> meets(const float (&from)[3], const float (&way)[3]) const
    {
        const float start[3] = {Corners[0][0] - from[0], Corners[0][1] - from[1], Corners[0][2] - from[2]};
        const float away = dot(Faces, start) / dot(Faces, way);
        float least = 1e9f;
        for (int k = 0; k < Count; k++)
        {
            const float (&a)[3] = Corners[k], (&b)[3] = Corners[(k + 1) % Count];
            const float u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, v[3] = {from[0] + way[0] * away - a[0], from[1] + way[1] * away - a[1], from[2] + way[2] * away - a[2]};
            const float in[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
            least = std::min(least, dot(in, Faces) / std::sqrt(dot(u, u)));
        }
        return {away, least};
    }
};

float any(std::mt19937& random, float from, float to) { return std::uniform_real_distribution<float>(from, to)(random); }

/// Adds a piece of any kind to a frame, but not one that is nearly invisible along the given way. The picture can be
/// wider than the one of the DS by some pixels on both sides.
Piece toss(Frame& frame, std::mt19937& random, const float (&middle)[3], const float (&way)[3], float size, int side, int most)
{
    while (true)
    {
        Piece piece;
        const float turn = any(random, 0, 6.283f), tilt = std::acos(any(random, -1, 1)), roll = any(random, 0, 6.283f);
        const float x[3] = {std::cos(turn), std::sin(turn), 0}, y[3] = {-std::sin(turn) * std::cos(tilt), std::cos(turn) * std::cos(tilt), std::sin(tilt)};
        const float faces[3] = {x[1] * y[2] - x[2] * y[1], x[2] * y[0] - x[0] * y[2], x[0] * y[1] - x[1] * y[0]};
        std::copy_n(faces, 3, piece.Faces);
        if (std::abs(dot(piece.Faces, way)) < .3f * std::sqrt(dot(way, way))) continue;
        piece.Count = 3 + int(random() % (most - 2));
        const int round = piece.Count > 3 && random() % 2 ? piece.Count - 1 : piece.Count;
        std::vector<Place> places;
        for (int k = 0; k < piece.Count; k++)
        {
            const float angle = roll + 6.283f * k / round, a = std::cos(angle) * size, b = std::sin(angle) * size;
            // The last corner can lie on the edge between its neighbors, like where the DS cuts something off.
            for (int i = 0; i < 3; i++) piece.Corners[k][i] = k < round ? middle[i] + x[i] * a + y[i] * b : (piece.Corners[k - 1][i] + piece.Corners[0][i]) / 2;
            places.push_back({piece.Corners[k][0], -piece.Corners[k][1], piece.Corners[k][2]});
        }
        if (random() % 2)
        {
            std::reverse(places.begin(), places.end());
            std::reverse(piece.Corners, piece.Corners + piece.Count);
            for (float& value : piece.Faces) value = -value;
        }
        frame.add(usual, places);
        for (auto& corner : frame.Parts.back()->Corners) corner.HiresPosition[0] += side * 16;
        return piece;
    }
}

/// The same somewhere in the picture.
Piece toss(Frame& frame, std::mt19937& random, const float (&lens)[2], int side, int most)
{
    const float away = any(random, 2, 30), middle[3] = {any(random, -lens[0], lens[0]) * away, any(random, -lens[1], lens[1]) * away, away};
    return toss(frame, random, middle, middle, any(random, .1f, .4f) * away, side, most);
}

/// The places of the picture that the samples look at.
void samples()
{
    const float half = std::tan(usual.View / 2);
    std::mt19937 random(5);
    int clear = 0, empty = 0, upper = 0;
    for (int scene = 0; scene < 40; scene++)
    {
        // Pieces of all kinds, and what a ray of sight meets.
        const int side = scene % 2 * 43, width = 256 + 2 * side;
        const float lens[2] = {half * width / 192, half};
        Frame frame;
        std::vector<Piece> pieces;
        while (pieces.size() < 14) pieces.push_back(toss(frame, random, lens, side, 10));
        Polygon broken {};
        frame.List.push_back(&broken);
        Twinleaf::ViewSamples found;
        found.Find(frame.List.data(), int(frame.List.size()), lens, width, 192);
        float all = 0, nearer = 0, further = 0;
        for (int i = 0; i < found.Count; i++)
        {
            const auto& sample = found.All[i];
            const float way[3] = {((i % 16 + .5f) / 8 - 1) * lens[0], ((i / 16 + .5f) / 6 - 1) * lens[1], 1};
            const Piece* first = nullptr;
            float away = 1e9f, unclear = 1e9f;
            for (const Piece& piece : pieces)
            {
                const auto [at, edge] = piece.meets({0, 0, 0}, way);
                const float wide = at * .01f / std::abs(dot(piece.Faces, way));
                if (at < 0 || edge < -wide) continue;
                // Two pieces can go through each other.
                if (edge < wide || std::abs(at / away - 1) < .02f) unclear = std::min(unclear, at * .98f);
                else if (at < away) away = at, first = &piece;
            }
            if (sample.Place[2] > 0)
            {
                // What faces up counts, everything else hardly.
                const float weight = .03f + std::clamp(-sample.Faces[1] * 3 - .3f, 0.f, 1.f);
                all += weight;
                if (sample.Place[2] < found.End / 4 * .9999f) nearer += weight;
                if (sample.Place[2] > found.End / 4 * 1.0001f) further += weight;
                upper += weight > .5f;
            }
            if (unclear < away) continue;
            clear++;
            if (!first)
            {
                empty++;
                CHECK(sample.Place[2] == 0);
                continue;
            }
            CHECK(std::abs(sample.Place[2] / away - 1) < .02f);
            CHECK(std::abs(sample.Place[0] - way[0] * sample.Place[2]) + std::abs(sample.Place[1] - way[1] * sample.Place[2]) < .0001f * away);
            CHECK(dot(sample.Faces, first->Faces) * (dot(first->Faces, way) > 0 ? -1 : 1) > .995f);
        }
        CHECK(all > 0 && nearer < all * .501f && further < all * .501f);
    }
    CHECK(clear > 6000 && empty > 500 && upper > 500);

    for (const float down : {.15f, .45f, .9f, 1.5f})
        for (const int side : {0, 43})
        {
            // Ground up to a sky. The view may also be wider than the one of the DS.
            const Camera camera {down, 2};
            const int width = 256 + 2 * side;
            const float lens[2] = {half * width / 192, half}, start = down < .5f ? 1 : -1;
            const auto build = [&](Frame& frame, float height, bool figure = false) {
                const Camera from {down, height};
                quad(frame, from, {-200, 0, start}, {200, 0, start}, {200, 0, 90}, {-200, 0, 90});
                quad(frame, from, {-200, -5, 95}, {200, -5, 95}, {200, 90, 95}, {-200, 90, 95});
                const float z = std::min(5.f, 2 / std::tan(down));
                if (figure) quad(frame, from, {-1, 0, z}, {1, 0, z}, {1, 1, z}, {-1, 1, z});
                for (auto& part : frame.Parts)
                    for (auto& corner : part->Corners) corner.HiresPosition[0] += side * 16;
            };
            Frame frame, other;
            build(frame, 2);
            Twinleaf::ViewSamples found;
            found.Find(frame.List.data(), int(frame.List.size()), lens, width, 192);
            const Place up = camera.way(0, 1, 0), ahead = camera.way(0, 0, 1);
            std::vector<float> ground;
            for (int i = 0; i < found.Count; i++)
            {
                const auto& sample = found.All[i];
                const float way[3] = {((i % 16 + .5f) / 8 - 1) * lens[0], ((i / 16 + .5f) / 6 - 1) * lens[1], 1};
                float away = -2 / dot(way, up);
                const bool sky = away <= 0 || dot(way, ahead) * away > 90;
                if (sky) away = 95 / dot(way, ahead);
                CHECK(std::abs(sample.Place[2] / away - 1) < .01f);
                CHECK(std::abs(sample.Place[0] / sample.Place[2] - way[0]) + std::abs(sample.Place[1] / sample.Place[2] - way[1]) < .0001f);
                CHECK(sky ? dot(sample.Faces, ahead) < -.999f : dot(sample.Faces, up) > .999f);
                if (!sky) ground.push_back(away);
            }
            // The sky does not count, however much of the picture it fills.
            std::sort(ground.begin(), ground.end());
            CHECK(found.End / 4 > ground[ground.size() * 2 / 5] * .99f && found.End / 4 < ground[ground.size() * 3 / 5] * 1.01f);

            // The nearest surface wins, wherever it is in the list.
            const auto same = [&] {
                bool result = true;
                Twinleaf::ViewSamples now;
                now.Find(other.List.data(), int(other.List.size()), lens, width, 192);
                for (int i = 0; i < found.Count; i++) result = result && std::abs(now.All[i].Place[2] / found.All[i].Place[2] - 1) < .0001f;
                return result;
            };
            build(other, 2, true);
            CHECK(down > 1 || !same());
            std::swap(other.List[0], other.List[2]);
            CHECK(down > 1 || !same());
            // What lets light through, a shadow, and what is flat do not hide anything.
            const_cast<Polygon*>(other.List[0])->Translucent = true;
            CHECK(same());
            const_cast<Polygon*>(other.List[0])->Translucent = false;
            const_cast<Polygon*>(other.List[0])->IsShadowMask = true;
            CHECK(same());
            const_cast<Polygon*>(other.List[0])->IsShadowMask = false;
            const_cast<Polygon*>(other.List[0])->Degenerate = true;
            CHECK(same());
            other.List.erase(other.List.begin());
            other.flat(0, 0, 256, 192);
            CHECK(same());

            // The end moves slowly, but not into another scene. Without anything in the picture it stays.
            const float before = found.End;
            Frame higher, high, none;
            build(higher, 2.4f);
            found.Find(higher.List.data(), 2, lens, width, 192);
            CHECK(std::abs(found.End / before - 1.02f) < .002f || down > 1);
            build(high, 6);
            found.Find(high.List.data(), 2, lens, width, 192);
            CHECK(found.End > before * 2.2f || down < .3f);
            found.Find(frame.List.data(), 2, lens, width, 192);
            CHECK(std::abs(found.End / before - 1) < .0001f || down < .3f);
            const float after = found.End;
            found.Find(none.List.data(), 0, lens, width, 192);
            CHECK(found.End == after && found.All[100].Place[2] == 0);
        }
}

/// Rooms, skies and everything else that can take the sun away from the whole picture.
void rooms()
{
    const Camera camera {.5f, 2.2f};
    enum { Ground = 1, Walls = 2, Roof = 4, Crate = 8, Half = 16 };
    /// The front side of a surface looks to the given place of the world.
    const auto side = [&](Frame& frame, bool shown, bool both, std::array<float, 3> to, std::array<float, 3> a, std::array<float, 3> b, std::array<float, 3> c, std::array<float, 3> d) {
        const float u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, v[3] = {d[0] - a[0], d[1] - a[1], d[2] - a[2]};
        const float normal[3] = {u[2] * v[1] - u[1] * v[2], u[0] * v[2] - u[2] * v[0], u[1] * v[0] - u[0] * v[1]};
        const float look = normal[0] * (to[0] - a[0]) + normal[1] * (to[1] - a[1]) + normal[2] * (to[2] - a[2]);
        if (look < 0) std::swap(b, d);
        quad(frame, camera, a, b, c, d);
        if (both) frame.Parts.back()->Attributes |= 3 << 6;
        if (!shown) frame.List.pop_back();
    };
    const auto build = [&](Frame& frame, int parts, bool both, std::array<float, 3> to, float turn = 0) {
        frame.Now = camera.matrix(usual, turn);
        if (parts & Ground)
        {
            side(frame, true, both, {0, 9, 4}, {-3, 0, 1.2f}, {3, 0, 1.2f}, {3, 0, 8}, {-3, 0, 8});
            side(frame, true, both, {0, 1, 4}, {-3, 0, 8}, {3, 0, 8}, {3, 3, 8}, {-3, 3, 8});
            side(frame, true, both, {0, 1, 4}, {3, 0, 1.2f}, {3, 0, 8}, {3, 3, 8}, {3, 3, 1.2f});
        }
        if (parts & Walls)
        {
            side(frame, true, both, to, {-3, 0, 1.2f}, {-3, 0, 8}, {-3, 3, 8}, {-3, 3, 1.2f});
            side(frame, false, both, to, {-3, 0, -2}, {-3, 0, 1.2f}, {-3, 3, 1.2f}, {-3, 3, -2});
            side(frame, false, both, to, {-3, 0, -2}, {3, 0, -2}, {3, 3, -2}, {-3, 3, -2});
        }
        // The ceiling has several pieces.
        if (parts & Roof)
            for (int i = 0; i < 5; i++) side(frame, false, both, to, {-3, 3, i * 2.f - 2}, {3, 3, i * 2.f - 2}, {3, 3, i * 2.f}, {-3, 3, i * 2.f});
        if (parts & Half) side(frame, false, both, to, {-3, 3, -2}, {-1, 3, -2}, {-1, 3, 8}, {-3, 3, 8});
        // It stands in the room and is one of the things that throw a shadow there.
        if (parts & Crate) side(frame, true, false, {-9, .5f, 4}, {0, 0, 4}, {0, 0, 5}, {0, 1, 5}, {0, 1, 4});
        frame.send();
    };
    const std::array<float, 3> in = {0, 1.5f, 4}, out = {-20, 30, -20};
    std::vector<SunView::Corner> corners(SunView::MostSurfaces * 4);
    const auto draw = [&](Sunny& view, Frame& frame, int width = 256) {
        CHECK(frame.find(view, width) && SunView::Knows());
        const SunView before = view;
        const int count = view.Throw(*frame.find(), corners.data());
        // The picture from the sun has room for everything in it, and not for more than that.
        float nearest = 1;
        for (int i = 0; i < count * 4; i++) nearest = std::min(nearest, seen(view, {corners[i].Place[0], -corners[i].Place[1], corners[i].Place[2]})[2]);
        CHECK(nearest > -1.0001f && (nearest < -.97f || !std::memcmp(before.Lines, view.Lines, sizeof view.Lines)));
        return count;
    };
    {
        // Pieces of all kinds, and more and more of them between the picture and the sun. Here, the way from each sample
        // to the sun says what is dark.
        std::mt19937 random(11);
        const float half = std::tan(usual.View / 2);
        int halfway = 0, rooms = 0, never = 0;
        for (int scene = 0; scene < 120; scene++)
        {
            const int side = scene % 2 * 43, width = 256 + 2 * side;
            const float lens[2] = {half * width / 192, half};
            Frame frame;
            frame.Now = camera.matrix(usual);
            std::vector<Piece> pieces;
            while (pieces.size() < 14) pieces.push_back(toss(frame, random, lens, side, 4));
            Sunny sun;
            CHECK(frame.find(sun, width));
            while (int(pieces.size()) < 14 + scene / 3)
            {
                const auto& sample = sun.Samples.All[random() % sun.Samples.Count];
                const float size = any(random, .2f, .8f) * sample.Place[2], away = size + any(random, .3f, 1) * sample.Place[2];
                const float middle[3] = {sample.Place[0] + sun.Sun[0] * away, sample.Place[1] + sun.Sun[1] * away, sample.Place[2] + sun.Sun[2] * away};
                if (size <= 0) continue;
                pieces.push_back(toss(frame, random, middle, sun.Sun, size, side, 4));
                frame.List.pop_back();
                if (int(random() % 2) < scene % 3) frame.Parts.back()->Attributes |= 3 << 6;
            }
            frame.send();
            Sunny view;
            CHECK(frame.find(view, width));
            const float deep = std::sqrt(dot({view.Lines[2][0], view.Lines[2][1], view.Lines[2][2]}, {view.Lines[2][0], view.Lines[2][1], view.Lines[2][2]}));
            draw(view, frame, width);
            for (int i = 0; i < 2; i++) CHECK(std::abs(view.Lens[i] / lens[i] - 1) < .001f);
            for (int i = 0; i < 192; i += 191)
                CHECK(std::abs(view.Samples.All[i].Place[0] - (i ? lens[0] : -lens[0]) * 15 / 16 * view.Samples.All[i].Place[2]) <= .001f * view.Samples.All[i].Place[2]);

            // The first is without the walls that the sun only sees from the outside.
            int spots = 0, dark[2] {}, unclear[2] {};
            for (const auto& sample : view.Samples.All)
            {
                if (sample.Place[2] >= view.End || dot(sample.Faces, view.Sun) <= .1f) continue;
                spots++;
                bool shadow[2] {}, perhaps[2] {};
                for (size_t i = 0; i < pieces.size(); i++)
                {
                    const Piece& piece = pieces[i];
                    const bool both = (frame.Parts[i]->Attributes >> 6 & 3) == 3, facing = dot(piece.Faces, view.Sun) > 0;
                    // What lies behind the end with all of its corners is a sky.
                    if ((!both && !facing) || std::none_of(piece.Corners, piece.Corners + piece.Count, [&](const float (&corner)[3]) { return dot(corner, corner) < view.End * view.End; })) continue;
                    const auto [at, edge] = piece.meets(sample.Place, view.Sun);
                    const float wide = sample.Place[2] * .01f;
                    if (at * deep < .008f || edge < -wide) continue;
                    // The player sees the other side than the sun.
                    const bool wall = both && facing == (dot(piece.Faces, piece.Corners[0]) > 0);
                    (at * deep < .012f || edge < wide ? perhaps : shadow)[wall] = true;
                }
                const bool all = shadow[0] || shadow[1];
                dark[0] += shadow[0], unclear[0] += !shadow[0] && perhaps[0];
                dark[1] += all, unclear[1] += !all && (perhaps[0] || perhaps[1]);
            }
            const float without[2] = {float(dark[0]) / spots, float(dark[0] + unclear[0]) / spots}, with[2] = {float(dark[1]) / spots, float(dark[1] + unclear[1]) / spots};
            const auto strength = [](float part) { return std::clamp((.95f - part) * 5, 0.f, 1.f); };
            const auto between = [&](float most, float least) { return view.Strength < strength(most) + .001f && view.Strength > strength(least) - .001f; };
            if (with[0] > .75f && with[0] > without[1] + .1f) CHECK(between(without[0], without[1])), rooms++;
            else if (with[1] < .75f || with[1] < without[0] + .1f) CHECK(between(with[0], with[1])), never++, halfway += strength(with[1]) < 1;
        }
        CHECK(rooms > 10 && never > 40 && halfway > 10);
    }
    {
        // The sun shines through a wall without an outer side. It also does so if the wall has one, but keeps all sun out.
        for (const bool both : {false, true})
            for (const int parts : {Ground | Crate, Ground | Walls | Roof | Crate})
            {
                Frame frame;
                build(frame, parts, both, in);
                Sunny view;
                CHECK(draw(view, frame) == 4 && view.Strength == 1);
                // What is left are the things in the room, with their own corners.
                bool high = false;
                for (int i = 0; i < 16; i++) high = high || std::abs(dot(corners[i].Place, camera.way(0, 1, 0)) + 2.2f - 1) < .01f;
                CHECK(high);
            }
        // Half a roof is not enough for that.
        Frame frame;
        build(frame, Ground | Half | Crate, true, in);
        Sunny view;
        CHECK(draw(view, frame) == 5 && view.Strength == 1);
        // A roof with an outer side only takes the sun away. Then there are no shadows.
        Frame other;
        build(other, Ground | Roof | Walls | Crate, false, out);
        Sunny dark;
        draw(dark, other);
        CHECK(dark.Strength == 0);
    }
    {
        // The roof comes into a scene that goes on, and leaves it again.
        Frame open, closed;
        build(open, Ground | Crate, true, in);
        Sunny view;
        CHECK(draw(view, open) == 4);
        build(closed, Ground | Walls | Roof | Crate, true, in);
        const auto fade = [&](int parts, bool both, const std::array<float, 3>& to, float end, int most) {
            float last = view.Strength, least = last;
            int frames = 0, count = 0;
            do
            {
                Frame next;
                build(next, parts, both, to);
                const int now = draw(view, next);
                CHECK(std::abs(view.Strength - last) < .1001f);
                // The shadows of the walls only come or go while nobody sees them.
                CHECK(!count || now == count || view.Strength < .1001f || parts == (Ground | Crate));
                last = view.Strength, count = now;
                least = std::min(least, last);
            } while (++frames < most);
            CHECK(view.Strength == end);
            return least;
        };
        CHECK(fade(Ground | Walls | Roof | Crate, true, in, 1, 25) == 0);
        CHECK(draw(view, closed) == 4);
        CHECK(fade(Ground | Crate, true, in, 1, 25) == 1);
        CHECK(fade(Ground | Walls | Roof | Crate, false, out, 0, 12) == 0);
        CHECK(fade(Ground | Crate, true, in, 1, 12) < .2f);
        CHECK(fade(Ground | Half | Crate, true, in, 1, 12) == 1);
        CHECK(draw(view, open) >= 4);

        // From the closed room to half a roof, once slowly and once with a cut. The things of another scene have turned.
        Frame half, room, other;
        build(room, Ground | Walls | Roof | Crate, true, in);
        for (int i = 0; i < 25; i++) draw(view, room);
        CHECK(draw(view, room) == 4 && view.Strength == 1);
        CHECK(fade(Ground | Half | Crate, true, in, 1, 25) == 0);
        build(half, Ground | Half | Crate, true, in);
        CHECK(draw(view, half) == 5);
        build(room, 0, true, in);
        for (int i = 0; i < 25; i++) draw(view, room);
        CHECK(draw(view, room) == 4 && view.Strength == 1);
        build(other, Ground | Half | Crate, true, in, 1.2f);
        CHECK(draw(view, other) == 5 && view.Strength == 1);
    }
    {
        // Something so small that no sample hits it.
        Frame frame;
        frame.Now = camera.matrix(usual);
        quad(frame, camera, {-.1f, 0, 4}, {.1f, 0, 4}, {.1f, 0, 4.1f}, {-.1f, 0, 4.1f});
        frame.send();
        Sunny view;
        draw(view, frame);
        CHECK(view.Strength == 1 && view.Samples.All[100].Place[2] == 0);
    }
}

/// The camera of a game turns, or something in its world does.
void turning()
{
    const auto draw = [](Sunny& view, const Camera& camera, float figure, bool house = true) {
        Frame frame;
        const float z = camera.Height / std::tan(camera.Down);
        frame.Now = camera.matrix(usual);
        // The ground lies around the place that the player looks at.
        const float x = z * std::sin(camera.Turn), ahead = z * std::cos(camera.Turn);
        quad(frame, camera, {x - 2, 0, ahead - 2}, {x + 2, 0, ahead - 2}, {x + 2, 0, ahead + 2}, {x - 2, 0, ahead + 2});
        if (house)
        {
            // It has turned by a quarter and has another size.
            frame.Now = camera.matrix(usual, float(M_PI) / 2, .3f);
            quad(frame, camera, {x + .5f, 1, ahead}, {x + 1, 1, ahead}, {x + 1, 1, ahead + 1}, {x + .5f, 1, ahead + 1});
        }
        frame.Now = camera.matrix(usual, figure, .5f);
        quad(frame, camera, {x - .3f, 0, ahead}, {x + .3f, 0, ahead}, {x + .3f, 1.6f, ahead}, {x - .3f, 1.6f, ahead});
        return frame.find(view);
    };
    const auto world = [](const SunView& view, const Camera& camera) {
        return std::array<float, 3> {dot(view.Sun, camera.way(1, 0, 0)), dot(view.Sun, camera.way(0, 1, 0)), dot(view.Sun, camera.way(0, 0, 1))};
    };
    const auto apart = [](const std::array<float, 3>& a, const std::array<float, 3>& b) { return std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]); };

    // Around once: slowly, as in most games, and in large steps. A figure turns on the spot meanwhile.
    for (const float step : {.0002f, .003f, .03f, .3f})
    {
        Sunny view;
        Camera camera {.6f, 6};
        CHECK(draw(view, camera, 0));
        const auto start = world(view, camera);
        CHECK(apart(start, {-high * .8f, high, -high * .45f}) < .003f);
        float worst = 0;
        const int steps = std::min(int(2 * M_PI / step), 4000);
        for (int i = 1; i <= steps; i++)
        {
            camera.Turn = i * step;
            draw(view, camera, i * .1f);
            worst = std::max(worst, apart(world(view, camera), start));
        }
        CHECK(worst < .002f);
    }
    {
        // It also looks up and down.
        Sunny view;
        Camera camera {.6f, 6};
        draw(view, camera, 0);
        const auto start = world(view, camera);
        float worst = 0;
        for (int i = 1; i <= 200; i++)
        {
            camera.Down = .6f + .3f * std::sin(i * .05f);
            camera.Turn = i * .02f;
            draw(view, camera, 0);
            worst = std::max(worst, apart(world(view, camera), start));
        }
        CHECK(worst < .002f);
    }
    {
        // Another camera: the sun starts over the shoulder again.
        Sunny view;
        Camera camera {.6f, 6, 1};
        draw(view, camera, 0, false);
        camera.Turn = 2.2f;
        draw(view, camera, 0, false);
        CHECK(std::abs(view.Sun[0] + high * .8f) < .003f);
        // And so for another game.
        camera.Turn = 2.3f;
        draw(view, camera, 0, false);
        CHECK(std::abs(view.Sun[0] + high * .8f) > .02f);
        view.Forget();
        draw(view, camera, 0, false);
        CHECK(std::abs(view.Sun[0] + high * .8f) < .003f);
    }
    {
        // Two cameras by turns, one for each LCD. One of them turns, and passes the way that the other one looks.
        Twinleaf::EachLcd<Sunny> views;
        Camera first {.6f, 6}, second {.9f, 4, 1};
        std::array<float, 3> starts[2] {};
        float worst = 0, most = 0, least = 1e9f;
        for (int i = 0; i < 400; i++)
        {
            first.Turn = i * .01f;
            // Now and then a frame comes late, and the LCD keeps its picture for longer.
            for (int again = 0; again < (i % 50 == 7 ? 3 : 1); again++)
            {
                Sunny& view = views.Next(0);
                draw(view, first, i * .1f);
                if (!i) starts[0] = world(view, first);
                worst = std::max(worst, apart(world(view, first), starts[0]));
            }
            Sunny& view = views.Next(1);
            draw(view, second, 0);
            CHECK(&view == &views.Now());
            if (!i) starts[1] = world(view, second);
            worst = std::max(worst, apart(world(view, second), starts[1]));
            most = std::max(most, view.End);
            least = std::min(least, view.End);
        }
        CHECK(worst < .002f);
        CHECK(most == least);
        // Then there is only one picture. If it moves to the other LCD, the sun stays where it is in the world.
        for (int i = 0; i < 40; i++)
        {
            first.Turn += .01f;
            Sunny& view = views.Next(i / 10 % 2);
            draw(view, first, 0);
            if (!i) starts[0] = world(view, first);
            CHECK(apart(world(view, first), starts[0]) < .002f);
        }
        views.Forget();
        CHECK(views.Now().End == 0 && views.Next(1).End == 0 && views.Next(0).End == 0);
    }
    {
        // Nothing moves but the figure, which also reaches the border of what the sun sees.
        Sunny view;
        const Camera camera {.6f, 6};
        draw(view, camera, 0);
        const Sunny first = view;
        bool same = true;
        for (int i = 1; i <= 60; i++)
        {
            draw(view, camera, i * .1f);
            same = same && !std::memcmp(view.Lines, first.Lines, sizeof view.Lines) && !std::memcmp(view.Sun, first.Sun, sizeof view.Sun);
        }
        CHECK(same);
        Frame frame;
        const float z = 6 / std::tan(.6f);
        frame.Now = camera.matrix(usual);
        village(frame, camera, z);
        Sunny still;
        CHECK(frame.find(still));
        float before[4], step = 0;
        std::copy_n(still.Lines[0], 4, before);
        for (int i = 0; i < 40; i++)
        {
            Frame next;
            next.Now = frame.Now;
            village(next, camera, z);
            quad(next, camera, {1.2f + i * .01f, 0, z}, {1.5f + i * .01f, 0, z}, {1.5f + i * .01f, 1, z}, {1.2f + i * .01f, 1, z});
            CHECK(next.find(still));
            // By whole texels, and never larger or smaller.
            const float texels = (still.Lines[0][3] - before[3]) * SunView::Texels / 2;
            step = std::max(step, std::abs(texels - std::round(texels)));
            CHECK(still.Lines[0][0] == before[0]);
        }
        CHECK(step < .01f);
    }
}

/// Worlds where things do not agree about what is up, and ground that is not level.
void strange()
{
    const Camera camera {.7f, 6};
    /// The matrix of something that leans away from the player by this angle, or to the right.
    const auto leaning = [](const Camera& from, float back, float right = 0) {
        const float s = std::sin(back), c = std::cos(back), a = std::sin(right), b = std::cos(right), scale = 4096 / std::tan(usual.View / 2);
        const Place axes[3] = {from.way(b, -a * c, -a * s), from.way(a, b * c, b * s), from.way(0, -s, c)};
        Matrix result {};
        for (int i = 0; i < 3; i++)
        {
            result[i * 4] = s32(std::lround(axes[i].X * scale * .75f));
            result[i * 4 + 1] = s32(std::lround(axes[i].Y * scale));
            result[i * 4 + 3] = s32(std::lround(axes[i].Distance * 4096));
        }
        return result;
    };
    const auto away = [](const float (&a)[3], const float (&b)[3]) { return std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]); };
    {
        // The world is a log that rolls below the player. Every piece of it has a matrix of its own, and so do the
        // trees on it. The camera stays where it is, so the sun does too.
        const auto log = [&](Sunny& view, float roll, float figure = 0, bool alike = false) {
            const auto on = [](float x, float angle, float height) { return std::array<float, 3> {x, (20 + height) * std::cos(angle) - 20, 5 + (20 + height) * std::sin(angle)}; };
            const float piece = .1f;
            Frame frame;
            for (int i = int(std::floor((-.3f - roll) / piece)); i * piece + roll < .9f; i++)
            {
                // The border of the picture cuts them.
                const float place = i * piece + roll, from = alike ? place : std::max(place, -.3f), to = alike ? place + piece : std::min(place + piece, .9f);
                const float side = alike ? 3 : 3 + (i * 7 % 5 + 5) % 5 * .3f;
                if (to - from < .001f) continue;
                frame.Now = leaning(camera, place + piece / 2);
                quad(frame, camera, on(-side, from, 0), on(side, from, 0), on(side, to, 0), on(-side, to, 0));
                if (i % 3 || place < -.3f) continue;
                frame.Now = leaning(camera, place);
                const float x = float((i / 3 % 5 + 5) % 5) - 2;
                quad(frame, camera, on(x, place, 0), on(x + .8f, place, 0), on(x + .8f, place, 1.5f), on(x, place, 1.5f));
            }
            frame.Now = camera.matrix(usual, figure, .3f);
            quad(frame, camera, on(-.2f, .1f, 1), on(.2f, .1f, 1), on(.2f + .1f * std::sin(figure), .13f, 1.1f), on(-.2f, .13f, 1));
            return frame.find(view);
        };
        for (const float step : {.004f, -.008f, .006f})
        {
            // Pieces that all look the same could also turn back whenever one takes the place of another.
            const bool alike = step == .006f;
            Sunny view;
            CHECK(log(view, 0, 0, alike));
            const Sunny first = view;
            float worst = 0, jump = 0;
            for (int i = 1; i <= 400; i++)
            {
                const Sunny last = view;
                CHECK(log(view, i * step, 0, alike));
                worst = std::max(worst, away(view.Sun, first.Sun));
                jump = std::max(jump, away(view.Sun, last.Sun));
            }
            CHECK(worst < (alike ? .1f : .02f) && jump < (alike ? .006f : .001f));
        }
        // Someone who moves on it changes the picture a little. The shadows stand still.
        Sunny view;
        log(view, .02f);
        const Sunny first = view;
        bool same = true;
        for (int i = 1; i <= 60; i++)
        {
            log(view, .02f, i * .1f);
            same = same && !std::memcmp(view.Sun, first.Sun, sizeof view.Sun);
        }
        CHECK(same);
    }
    {
        // Things that all lean another way, and a camera that looks up and down. Now the ground does turn with them.
        const auto draw = [&](Sunny& view, const Camera& from) {
            Frame frame;
            const float z = from.Height / std::tan(from.Down);
            for (int i = 0; i < 6; i++)
            {
                frame.Now = leaning(from, .4f + .25f * i, .3f * i);
                const float x = -3.f + i;
                quad(frame, from, {x, 0, z - 2}, {x + 1, 0, z - 2}, {x + 1, 0, z + 2}, {x, 0, z + 2});
            }
            return frame.find(view);
        };
        Sunny view;
        Camera moving = camera;
        CHECK(draw(view, moving) && std::abs(dot(view.Sun, moving.way(0, 1, 0)) - high) < .003f);
        float worst = 0;
        for (int i = 1; i <= 400; i++)
        {
            moving.Down = .7f + .25f * std::sin(i * .08f);
            draw(view, moving);
            worst = std::max(worst, std::abs(dot(view.Sun, moving.way(0, 1, 0)) - high));
        }
        CHECK(worst < .003f);
    }
    {
        // The banks of a river go far into the distance, and one of them faces to the left and a little up. That is a
        // lot of land, but the player sees it from the side.
        Frame frame;
        const float z = 6 / std::tan(.7f);
        frame.Now = leaning(camera, .3f, .2f);
        quad(frame, camera, {-1, 0, z - 1}, {1, 0, z - 1}, {1, 0, z + 1}, {-1, 0, z + 1});
        frame.Now = leaning(camera, -.3f, .5f);
        quad(frame, camera, {1, 0, z - 2}, {1.6f, 2, z - 2}, {1.6f, 2, z + 60}, {1, 0, z + 60});
        Sunny view;
        CHECK(frame.find(view) && std::abs(dot(view.Sun, camera.way(0, 1, 0)) - high) < .003f);
    }
    {
        // A camera close to the ground, as in a race. The ground is only a thin strip of the picture, and the back of a
        // car fills more of it.
        const Camera low {.12f, 1};
        Frame frame;
        frame.Now = leaning(low, .3f, .2f);
        quad(frame, low, {-6, 0, 12}, {6, 0, 12}, {6, 0, 60}, {-6, 0, 60});
        frame.Now = leaning(low, -.7f, .1f);
        quad(frame, low, {-1, .3f, 5}, {1, .3f, 5}, {1, 1.4f, 5.6f}, {-1, 1.4f, 5.6f});
        Sunny view;
        CHECK(frame.find(view) && std::abs(dot(view.Sun, low.way(0, 1, 0)) - high) < .01f);
    }
    {
        // The player walks up a hill until nothing level is left in the picture. The hill has the matrix of the world.
        const auto hill = [&](Sunny& view, float level) {
            Frame frame;
            const float z = 6 / std::tan(.7f);
            frame.Now = camera.matrix(usual);
            if (level > 0) quad(frame, camera, {-2, 0, z - 2}, {2, 0, z - 2}, {2, 0, z - 2 + level}, {-2, 0, z - 2 + level});
            quad(frame, camera, {-2, 0, z - 2 + level}, {2, 0, z - 2 + level}, {2, 1.6f, z + level}, {-2, 1.6f, z + level});
            frame.find(view);
            return std::abs(dot(view.Sun, camera.way(0, 1, 0)) - high);
        };
        Sunny view;
        CHECK(hill(view, 3) < .002f);
        float worst = 0;
        for (int i = 60; i >= 0; i--) worst = std::max(worst, hill(view, i * .05f));
        for (int i = 0; i < 60; i++) worst = std::max(worst, hill(view, 0));
        CHECK(worst < .002f);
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
    samples();
    sun();
    casters();
    rooms();
    turning();
    strange();
    printf("%d of %d checks passed\n", passed, passed + failed);
    return failed > 0;
}

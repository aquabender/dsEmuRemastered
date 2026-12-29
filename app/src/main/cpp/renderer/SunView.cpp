#include "SunView.h"

#include <cstring>

#include "Space.h"

namespace Twinleaf
{

using melonDS::Polygon;
using melonDS::s16;
using melonDS::s32;
using melonDS::u32;
using melonDS::Vertex;

namespace
{
/// How far the sun stands above the ground, to the left of the player and behind them.
constexpr float High = 1, Left = 0.8f, Behind = 0.45f;

/// The memory of the DS has room for two frames: one is drawn while the game sends the next one.
constexpr int Half = 2048, Most = 512, None = 0xFFFF;
/// How the corners of a thing move to the side, up and away along each of its axes.
struct Matrix { s32 Side[3], Height[3], Away[3]; };
Matrix Sent[2][Most];
int SentCount[2];
melonDS::u16 Owner[2 * Half];

/// Something that can throw a shadow. Its places are across the picture and down, both times the distance, then the
/// depth of the DS times the distance, and the distance itself.
struct Thing
{
    float At[4][4];
    s16 Texture[4][2];
    u32 Attributes[3];
    s16 Corners;
    /// The sun sees both of its sides.
    bool Thin;
};
/// The game sends one list while the other one is drawn.
Thing Things[2][SunView::MostSurfaces];
int ThingCount[2], Sending = 0;
bool Watching = false, Whole[2];

/// A surface that the sun can shine on, and how much of the picture it would fill if the player saw it from the front.
struct Surface { Place Faces; float Area; };

/// A place in front of the player, seen from the sun.
Place turned(const float (&lines)[3][4], const Place& at)
{
    const auto line = [&](int axis) { return dot(at, {lines[axis][0], lines[axis][1], lines[axis][2]}) + lines[axis][3]; };
    return {line(0), line(1), line(2)};
}

/// The direction that most surfaces around the given one have in common, and how large they are together.
float gather(const Surface* surfaces, int count, Place& up)
{
    Place sum {};
    float area = 0;
    for (int i = 0; i < count; i++)
    {
        // Goes to zero at about 25 degrees, so that a slope does not count all at once.
        const float close = dot(surfaces[i].Faces, up) - 0.9f;
        if (close <= 0) continue;
        const float weight = surfaces[i].Area * close * 10;
        sum = sum + surfaces[i].Faces * weight;
        area += weight;
    }
    if (area > 0) up = unit(sum);
    return area;
}

float pixels(const Polygon& polygon)
{
    float area = 0;
    for (u32 k = 0; k < polygon.NumVertices; k++)
    {
        const Vertex& a = *polygon.Vertices[k];
        const Vertex& b = *polygon.Vertices[k + 1 < polygon.NumVertices ? k + 1 : 0];
        area += float(a.FinalPosition[0]) * b.FinalPosition[1] - float(a.FinalPosition[1]) * b.FinalPosition[0];
    }
    return std::abs(area) + 1;
}

float length(const s32 (&a)[3]) { return std::sqrt(float(a[0]) * a[0] + float(a[1]) * a[1] + float(a[2]) * a[2]); }
float slant(const s32 (&a)[3], const s32 (&b)[3]) { return std::abs(float(a[0]) * b[0] + float(a[1]) * b[1] + float(a[2]) * b[2]) / (length(a) * length(b)); }

/// What the matrix of a thing says about the lens. It has to be without a stretch, which looks like another lens.
bool lens(const Matrix& matrix, float (&half)[2])
{
    const float side = length(matrix.Side), height = length(matrix.Height), away = length(matrix.Away);
    if (side < 1 || height < 1 || away < 64) return false;
    if (slant(matrix.Side, matrix.Height) > .02f || slant(matrix.Side, matrix.Away) > .02f || slant(matrix.Height, matrix.Away) > .02f) return false;
    half[0] = away / side;
    half[1] = away / height;
    return true;
}
}

void SunView::OnPolygon(int number, const s32 (&matrix)[16])
{
    const int half = number >= Half;
    int& count = SentCount[half];
    if (number == half * Half) count = 0;
    const Matrix now = {{matrix[0], matrix[4], matrix[8]}, {matrix[1], matrix[5], matrix[9]}, {matrix[3], matrix[7], matrix[11]}};
    // Things come one after the other, so this is nearly always the last one.
    int i = count;
    while (i > std::max(count - 8, 0) && std::memcmp(&Sent[half][i - 1], &now, sizeof now)) i--;
    if (i == std::max(count - 8, 0))
    {
        if (count == Most)
        {
            Owner[number] = None;
            return;
        }
        Sent[half][count] = now;
        i = ++count;
    }
    Owner[number] = melonDS::u16(i - 1);
}

void SunView::OnSurface(const Vertex* corners, int count, u32 attributes, u32 texture, u32 palette, const u32 (&viewport)[6])
{
    int& number = ThingCount[Sending];
    if (!Whole[Sending] || number == MostSurfaces) return;
    // See-through things let the sun pass. Mode 3 is for shadows that a game draws itself.
    const u32 sides = attributes >> 6 & 3;
    if ((attributes >> 16 & 31) != 31 || (attributes >> 4 & 3) == 3 || !sides) return;
    const s32 w = corners[0].Position[3];
    if (w > 0 && !(w & (w - 1)) && std::all_of(corners, corners + count, [&](const Vertex& corner) { return corner.Position[3] == w; })) return;

    Thing& thing = Things[Sending][number++];
    // The color 0 of a texture can be a hole, and two formats have their own alpha. Those are leaves, fences and
    // pictures that always face the player, so the sun may see them from behind.
    const u32 format = texture >> 26 & 7;
    thing.Thin = sides == 3 || format == 1 || format == 6 || (format >= 2 && format <= 4 && (texture & 1 << 29));
    thing.Corners = s16(count);
    thing.Attributes[0] = attributes;
    thing.Attributes[1] = texture & 0xFFFF;
    thing.Attributes[2] = texture >> 16 | palette << 16;
    const float wide = viewport[4] / 256.f, tall = viewport[5] / 192.f;
    const float left = viewport[0] / 128.f + wide - 1, top = viewport[3] / 96.f + tall - 1;
    for (int i = 0; i < count; i++)
    {
        const float away = corners[i].Position[3] / 4096.f;
        thing.At[i][0] = corners[i].Position[0] / 4096.f * wide + away * left;
        thing.At[i][1] = corners[i].Position[1] / -4096.f * tall + away * top;
        thing.At[i][2] = corners[i].Position[2] / 4096.f;
        thing.At[i][3] = away;
        std::copy_n(corners[i].TexCoords, 2, thing.Texture[i]);
    }
}

void SunView::OnFrame()
{
    Sending ^= 1;
    ThingCount[Sending] = 0;
    Whole[Sending] = Watching;
}

void SunView::Watch(bool on) { Watching = on; }

bool SunView::Knows() { return Whole[Sending ^ 1]; }

int SunView::Throw(const ViewDepth& depth, Corner* corners)
{
    // Only the thread that draws comes here.
    static bool outside[MostSurfaces];
    const int shown = Sending ^ 1;
    const Place sun = read(Sun);
    // How near to the sun something is, and which of the places in the picture lie in a shadow. The first is without the
    // walls that the sun only sees from the outside, the second for them alone.
    float nearest[2] = {-1, -1};
    bool dark[2][ViewSamples::Count] {};
    int count = 0;
    for (int i = 0; i < ThingCount[shown]; i++)
    {
        const Thing& thing = Things[shown][i];
        Place at[4], seen[4];
        float low[3] = {1e9f, 1e9f, 1e9f}, high[3] = {-1e9f, -1e9f, -1e9f};
        bool close = false, here = true;
        for (int k = 0; k < thing.Corners; k++)
        {
            const float (&from)[4] = thing.At[k];
            at[k] = {from[0] * Narrow[0], from[1] * Narrow[1], from[3]};
            close = close || dot(at[k], at[k]) < End * End;
            // A sky or a figure in front of everything can have a lens of its own. Then its depth does not fit.
            if (!depth.Straight && depth.Slope != 0 && from[3] > 0)
                here = here && std::abs(from[2] / from[3] / 2 + .5f - (1 / from[3] - depth.Start) / depth.Slope) < .005f + .002f / from[3];
            seen[k] = turned(Lines, at[k]);
            const float place[3] = {seen[k].X, seen[k].Y, seen[k].Z};
            for (int axis = 0; axis < 3; axis++)
            {
                low[axis] = std::min(low[axis], place[axis]);
                high[axis] = std::max(high[axis], place[axis]);
            }
        }
        if (!close || !here || low[0] > 1 || high[0] < -1 || low[1] > 1 || high[1] < -1 || low[2] > 1) continue;
        // Most walls of a room only have an inner side. If the sun does not see that side, it shines through.
        Place front {};
        for (int k = 2; k < thing.Corners; k++) front = front + cross(at[k - 1] - at[0], at[k] - at[0]);
        const bool facing = dot(front, sun) > 0;
        if (!thing.Thin && facing != bool(thing.Attributes[0] & 0x80)) continue;
        // Others have both, and then the player can see the other side than the sun.
        const bool other = (thing.Attributes[0] & 0xC0) == 0xC0 && facing == (dot(front, at[0]) > 0);
        nearest[other] = std::min(nearest[other], low[2]);
        for (int spot = 0; spot < SpotCount; spot++)
        {
            const float (&place)[3] = Spots[spot];
            if (place[0] < low[0] || place[0] > high[0] || place[1] < low[1] || place[1] > high[1] || place[2] < low[2] || dark[other][spot]) continue;
            for (int k = 2; k < thing.Corners; k++)
            {
                const Place second = seen[k - 1] - seen[0], third = seen[k] - seen[0];
                float a, b;
                if (!isInside(place[0] - seen[0].X, place[1] - seen[0].Y, second.X, second.Y, third.X, third.Y, a, b)) continue;
                // A surface does not lie in its own shadow.
                dark[other][spot] = seen[0].Z + second.Z * a + third.Z * b < place[2] - .01f;
                break;
            }
        }
        outside[count] = other;
        for (int k = 0; k < 4; k++)
        {
            const int from = std::min(k, thing.Corners - 1);
            Corner& corner = corners[count * 4 + k];
            write(corner.Place, at[from]);
            std::copy_n(thing.Texture[from], 2, corner.Texture);
            std::copy_n(thing.Attributes, 3, corner.Attributes);
        }
        count++;
    }

    // If those walls take nearly all sun away from the picture, this is a room or a sky, and the sun shines through them.
    // That must not happen at once, so the shadows fade away before and come back after it. If the sun is gone for
    // another reason, there are no shadows either. The picture would only get darker as a whole.
    int open = 0, closed = 0;
    for (int spot = 0; spot < SpotCount; spot++) open += dark[0][spot], closed += dark[0][spot] || dark[1][spot];
    if (SpotCount >= 8)
    {
        const float without = float(open) / SpotCount, with = float(closed) / SpotCount;
        const bool next = Passes && !Fresh ? with > .5f && with > without + .05f : with > .75f && with > without + .1f;
        // Nobody sees it if the walls have no shadow in the picture at the moment.
        if (Fresh || with < without + .02f) Passes = next;
        const float wanted = next == Passes ? std::clamp((.95f - (Passes ? without : with)) * 5, 0.f, 1.f) : 0;
        Strength = Fresh ? wanted : std::clamp(wanted, Strength - .1f, Strength + .1f);
        if (Strength <= 0) Passes = next;
        Fresh = false;
    }
    if (Passes)
    {
        const int sent = count;
        count = 0;
        for (int i = 0; i < sent; i++)
            if (!outside[i]) std::copy_n(corners + i * 4, 4, corners + count++ * 4);
    }

    const float first = Passes ? nearest[0] : std::min(nearest[0], nearest[1]);
    if (first < -1)
    {
        // There is room for things up to 25 times as far away as the picture is deep.
        const float start = std::max(first * 1.01f, -50.f), scale = 2 / (1 - start);
        for (float& value : Lines[2]) value *= scale;
        Lines[2][3] -= 1 + start * scale;
    }
    return count;
}

float SunView::FindTurn(const Turn* turns, int count, float (&turn)[3][3]) const
{
    // The turn that brings one thing of the last frame to where another one is now.
    const auto between = [&](int from, int to, float (&way)[3][3]) {
        const auto& a = Last[from].Axis;
        const auto& b = turns[to].Axis;
        for (int i = 0; i < 3; i++)
            for (int k = 0; k < 3; k++) way[i][k] = a[0][i] * b[0][k] + a[1][i] * b[1][k] + a[2][i] * b[2][k];
    };
    float all = 0, best = 0;
    int from = 0, to = 0;
    for (int i = 0; i < count; i++) all += turns[i].Weight;
    const auto check = [&](const float (&way)[3][3], float penalty) {
        float turned[Kinds][3][3], score = 0, largest = 0;
        int pair[2] {};
        for (int i = 0; i < LastCount; i++)
            for (int k = 0; k < 3; k++)
                for (int j = 0; j < 3; j++)
                    turned[i][k][j] = Last[i].Axis[k][0] * way[0][j] + Last[i].Axis[k][1] * way[1][j] + Last[i].Axis[k][2] * way[2][j];
        for (int n = 0; n < count; n++)
        {
            float most = 0;
            int with = 0;
            for (int i = 0; i < LastCount; i++)
            {
                float error = 0;
                for (int k = 0; k < 9; k++) error = std::max(error, std::abs(turned[i][k / 3][k % 3] - turns[n].Axis[k / 3][k % 3]));
                // The same thing also has about the same size as before.
                const float fits = std::min(Last[i].Weight, turns[n].Weight) * (1 - error / (.003f + 3 * (Last[i].Step + turns[n].Step)));
                if (fits > most) most = fits, with = i;
            }
            score += most;
            if (most > largest) largest = most, pair[0] = with, pair[1] = n;
        }
        score = score / all - penalty;
        if (score > best) best = score, from = pair[0], to = pair[1];
    };
    const float none[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    if (count) check(none, 0);
    // Whatever stands still in the world turns with the camera, and all of it by the same turn.
    for (int i = 0; i < LastCount && best < .9f; i++)
        for (int n = 0; n < count; n++)
        {
            float way[3][3];
            between(i, n, way);
            // The further the camera seems to turn at once, the more things have to agree. The posts of a fence look
            // alike, so a small turn also fits to a larger one the other way. From about 45 degrees on it is another
            // camera.
            const float far = std::max(3 - (way[0][0] + way[1][1] + way[2][2]), 0.f), doubt = .01f + far + .3f * std::sqrt(far);
            if (doubt < 1 - best) check(way, doubt);
        }
    // The largest thing tells how far it was exactly, even if that is less than what counts as standing still.
    if (best <= 0 || !std::memcmp(Last[from].Axis, turns[to].Axis, sizeof none)) std::memcpy(turn, none, sizeof none);
    else between(from, to, turn);
    return best;
}

bool SunView::Find(const Polygon* const* polygons, int count, const Polygon* memory, ViewSamples& samples, int width, int height)
{
    // Only the thread that draws comes here.
    static const Polygon* shown[Half];
    static float areas[Half], weights[Most];
    static Surface surfaces[Half];
    int all = 0, half = 0;
    std::fill_n(weights, Most, 0);
    for (int i = 0; i < count && all < Half; i++)
    {
        if (!isSolid(*polygons[i])) continue;
        shown[all] = polygons[i];
        areas[all] = pixels(*polygons[i]);
        const auto number = polygons[i] - memory;
        if (number >= 0 && number < 2 * Half && Owner[number] != None)
        {
            half = number >= Half;
            weights[Owner[number]] += areas[all];
        }
        all++;
    }

    // The things that fill most of the picture, and the lens that most of them agree about.
    int order[Most], kinds = 0, heavy = 0;
    for (int i = 0; i < SentCount[half]; i++)
        if (weights[i] > 0) order[heavy++] = i;
    const int first = std::min(heavy, 3 * Kinds);
    std::partial_sort(order, order + first, order + heavy, [&](int a, int b) { return weights[a] > weights[b]; });
    Matrix things[Kinds];
    Turn turns[Kinds];
    for (int i = 0; i < first; i++)
    {
        const Matrix& matrix = Sent[half][order[i]];
        int same = 0;
        while (same < kinds && std::memcmp(&things[same], &matrix, sizeof matrix)) same++;
        if (same == Kinds) continue;
        if (same == kinds)
        {
            things[kinds] = matrix;
            turns[kinds++].Weight = 0;
        }
        turns[same].Weight += weights[order[i]];
    }
    float most = 0, found[2] {};
    for (int i = 0; i < kinds; i++)
    {
        float one[2], other[2], weight = 0;
        if (!lens(things[i], one)) continue;
        for (int k = 0; k < kinds; k++)
            if (lens(things[k], other) && std::abs(one[0] / other[0] - 1) < .03f && std::abs(one[1] / other[1] - 1) < .03f) weight += turns[k].Weight;
        if (weight > most) most = weight, found[0] = one[0], found[1] = one[1];
    }
    for (int axis = 0; axis < 2; axis++)
        if (most > 0 && std::abs(found[axis] / Narrow[axis] - 1) > .005f) Narrow[axis] = found[axis];
    Lens[0] = Narrow[0] * width / 256;
    Lens[1] = Narrow[1] * height / 192;
    samples.Find(polygons, count, Lens, width, height);
    End = samples.End;

    int known = 0;
    for (int i = 0; i < kinds; i++)
    {
        Turn turn = turns[i];
        float least = 1e9f;
        for (int k = 0; k < 3; k++)
        {
            const Place axis = {things[i].Side[k] * Narrow[0], -things[i].Height[k] * Narrow[1], float(things[i].Away[k])};
            least = std::min(least, std::sqrt(dot(axis, axis)));
            write(turn.Axis[k], unit(axis));
        }
        const Place x = read(turn.Axis[0]), y = read(turn.Axis[1]), z = read(turn.Axis[2]);
        if (least < 64 || std::abs(dot(x, y)) > .05f || std::abs(dot(x, z)) > .05f || std::abs(dot(y, z)) > .05f) continue;
        turn.Step = 1 / least;
        // The numbers of a game have steps, so the axes are never quite upright on each other. All of these small errors
        // would add up while the camera turns.
        for (int again = 0; again < 3; again++)
        {
            const Place a = read(turn.Axis[0]), b = read(turn.Axis[1]), c = read(turn.Axis[2]);
            write(turn.Axis[0], unit(a - b * (dot(a, b) / 2) - c * (dot(a, c) / 2)));
            write(turn.Axis[1], unit(b - a * (dot(a, b) / 2) - c * (dot(b, c) / 2)));
            write(turn.Axis[2], unit(c - a * (dot(a, c) / 2) - b * (dot(b, c) / 2)));
        }
        turns[known++] = turn;
    }

    // The camera may have turned.
    Place up = read(Up), ahead = read(Ahead);
    float turn[3][3];
    const bool held = Known && FindTurn(turns, known, turn) > .25f;
    // The cosine of a very small turn is 1, but its sine is not 0.
    if (held && (turn[0][1] != 0 || turn[0][2] != 0 || turn[1][2] != 0))
    {
        const auto turned = [&](const Place& a) {
            return unit({a.X * turn[0][0] + a.Y * turn[1][0] + a.Z * turn[2][0], a.X * turn[0][1] + a.Y * turn[1][1] + a.Z * turn[2][1], a.X * turn[0][2] + a.Y * turn[1][2] + a.Z * turn[2][2]});
        };
        up = turned(up);
        ahead = turned(ahead);
    }
    std::copy_n(turns, known, Last);
    LastCount = known;

    const auto place = [&](const Vertex& corner) { return placeOf(corner, Lens, width, height); };
    int facing = 0;
    for (int i = 0; i < all; i++)
    {
        const Polygon& polygon = *shown[i];
        const Place start = place(*polygon.Vertices[0]);
        Place normal {}, last = place(*polygon.Vertices[1]) - start, middle = start * 2 + last;
        for (u32 k = 2; k < polygon.NumVertices; k++)
        {
            const Place next = place(*polygon.Vertices[k]) - start;
            normal = normal + cross(last, next);
            last = next;
            middle = middle + start + next;
        }
        if (dot(normal, normal) <= 0) continue;
        normal = unit(normal);
        float front = -dot(normal, unit(middle));
        if (front < 0) normal = normal * -1, front = -front;
        // Up is where the numbers of the lines get smaller. What faces to the side more than that is a wall.
        if (normal.Y < -0.05f && std::abs(normal.X) < 0.7f) surfaces[facing++] = {normal, areas[i] / std::max(front, 0.2f)};
    }

    if (facing)
    {
        // The largest surfaces are candidates for the ground. The one of the frame before stays it as long as there is
        // still enough of it.
        const int candidates = std::min(facing, 12);
        std::partial_sort(surfaces, surfaces + candidates, surfaces + facing, [](const Surface& a, const Surface& b) { return a.Area > b.Area; });
        Place ground {};
        float largest = 0;
        for (int i = held ? -1 : 0; i < candidates; i++)
        {
            Place middle = i < 0 ? up : surfaces[i].Faces;
            const float area = gather(surfaces, facing, middle) * (i < 0 ? 2 : 1);
            if (area > largest) largest = area, ground = middle;
        }
        for (int i = 0; i < 4; i++) gather(surfaces, facing, ground);

        // Slopes pull this to one side. But most things stand upright, so the axis that they share says exactly what is
        // up. It is also the way that a good part of the ground faces.
        const float all = gather(surfaces, facing, ground);
        float every = 0;
        for (int i = 0; i < known; i++) every += turns[i].Weight;
        Place exact = ground;
        bool shared = false;
        largest = 0;
        for (int i = 0; i < known * 6; i++)
        {
            const Place axis = read(turns[i / 6].Axis[i % 3]) * (i % 6 < 3 ? 1 : -1);
            float level = 0, things = 0;
            for (int k = 0; k < facing; k++) level += surfaces[k].Area * std::max(dot(surfaces[k].Faces, axis) - .99f, 0.f) * 100;
            for (int k = 0; k < known; k++)
                for (int n = 0; n < 3; n++)
                    if (std::abs(dot(read(turns[k].Axis[n]), axis)) > .9998f)
                    {
                        things += turns[k].Weight;
                        break;
                    }
            level /= all;
            things /= every;
            // The largest part of the ground can be a slope. If it is a steep one, nearly everything has to share the
            // axis. The one of the frame before stays it more easily, also where nothing is level.
            const bool same = held && dot(axis, up) > .9998f;
            if (things < (same ? .5f : dot(axis, ground) > .9f ? .6f : .8f)) continue;
            if (level < (same ? .1f : .2f) && !(same && things > .8f)) continue;
            // It is as good as any other that is nearly the same.
            const Place change = axis - up;
            const float score = things * (level + .01f) * (!same ? 1 : dot(change, change) > 0 ? 2 : 2.2f);
            if (score > largest) largest = score, exact = axis, shared = true;
        }
        // In a few games the world rolls below the player like a log. There, everything has an axis of its own, and
        // the ground does not turn with the things on it. It is made of pieces that do, until the next one appears, so
        // only many frames together tell.
        const Place turned = up - read(Up), moved = ground - read(Ground);
        const float whole = dot(turned, turned);
        if (!held) Together = Apart = 0;
        else if (whole > 0)
        {
            Together = Together * .99f + dot(turned, moved);
            Apart = Apart * .99f + whole;
        }
        if (held && !shared && Together < Apart / 2) up = read(Up);
        write(Ground, ground);

        const Place change = exact - up;
        const float far = dot(change, change);
        // A new ground takes over slowly. The shadows would jump otherwise. They also stand still while what fills the
        // picture only changes a little.
        if (!held || far > .25f || (shared && far < 1e-6f)) up = exact, Moves = false;
        else if (shared) up = unit(up + change * .1f), Moves = false;
        else
        {
            Moves = far > (Moves ? 3e-6f : 1e-4f);
            if (Moves) up = unit(up + change * .05f);
        }
    }
    else if (!held)
    {
        Known = false;
        return false;
    }

    // Ahead is where the player looks, along the ground. If they look straight down, it is up in the picture.
    if (!held) ahead = {0, -1, 1};
    if (!held || std::abs(dot(ahead, up)) > 1e-6f) ahead = unit(ahead - up * dot(ahead, up));
    write(Up, up);
    write(Ahead, ahead);
    Known = true;
    const Place sun = unit(up * High - cross(ahead, up) * Left - ahead * Behind);
    write(Sun, sun);
    const Place across = unit(cross(sun, ahead)), along = cross(sun, across);

    float low[3] = {1e9f, 1e9f, 1e9f}, high[3] = {-1e9f, -1e9f, -1e9f};
    for (int i = 0; i < all; i++)
        for (u32 k = 0; k < shown[i]->NumVertices; k++)
        {
            Place at = place(*shown[i]->Vertices[k]);
            if (at.Z > End) at = at * (End / at.Z);
            const float seen[3] = {dot(at, across), dot(at, along), -dot(at, sun)};
            for (int axis = 0; axis < 3; axis++)
            {
                low[axis] = std::min(low[axis], seen[axis]);
                high[axis] = std::max(high[axis], seen[axis]);
            }
        }
    const Place ways[3] = {across, along, sun * -1};
    for (int axis = 0; axis < 3; axis++)
    {
        // The picture keeps its size and moves by whole texels. So the edges of the shadows stand still when only
        // something at the border moves.
        const float size = std::max(high[axis] - low[axis], 1e-6f);
        if (Size[axis] < size * 1.01f || Size[axis] > size * 1.6f) Size[axis] = size * 1.2f;
        const float texel = Size[axis] / Texels, scale = 2 / Size[axis];
        const float start = std::floor((low[axis] - (Size[axis] - size) / 2) / texel) * texel;
        Lines[axis][0] = ways[axis].X * scale;
        Lines[axis][1] = ways[axis].Y * scale;
        Lines[axis][2] = ways[axis].Z * scale;
        Lines[axis][3] = -1 - start * scale;
    }

    SpotCount = 0;
    for (const ViewSamples::Sample& sample : samples.All)
        if (sample.Place[2] < End && dot(read(sample.Faces), sun) > .1f) write(Spots[SpotCount++], turned(Lines, read(sample.Place)));
    Fresh = Fresh || !held;
    return true;
}

}

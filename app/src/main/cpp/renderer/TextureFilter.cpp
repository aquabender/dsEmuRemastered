#include "TextureFilter.h"

#include <algorithm>
#include <math.h>
#include <string.h>
#include <sys/resource.h>
#include <unistd.h>

namespace Twinleaf
{

namespace
{
/// Four numbers that the processor handles at once. Mostly red, green and blue, or only alpha.
typedef float Vec __attribute__((vector_size(16)));

// How far the mean of the colors reaches, in texels. It is longer along a clear border, and longest
// along one that runs straight on.
constexpr float Across = 1.2f, Along = 2.5f, StraightOn = 3.4f;
// Below this a difference is noise and has no direction.
constexpr float Quiet = 2e-4f;
// How much of what is around has the same direction. Letters and small circles are below the first
// number, borders with long stairs are above the second.
constexpr float Winding = .7f, Straight = .86f;
// The mean makes single dots and thin lines paler. These steps bring them back.
constexpr int Corrections = 2;
constexpr float Correction = .8f;

// Stripes, dots and chessboards of single texels repeat after two of them. A direction comes from the
// texels on both sides of a spot, which are always the same there. So these patterns show in how much
// more the color changes from one texel to the next. Other pictures stay below the first number.
constexpr float Repeating = 10, Repeats = 20;
// What repeats like this in both directions is how old art mixes two colors. So it becomes the mixed
// one. Small letters stay below the first number.
constexpr float Mixing = 30, Mixed = 60;

// A border is looked at in steps of this many texels, and so many of them to both sides.
constexpr float Step = .25f;
constexpr int Steps = 11;
// A border ends where the color changes this much slower than in its middle.
constexpr float Flattening = .25f;
// A border can have one texel of its own in the middle, which makes it a little longer than two
// texels. What is longer than the second number is a gradient and stays soft.
constexpr float Border = 2.25f, Gradient = 2.75f;
// Differences below the first number stay soft, those above the second get sharp.
constexpr float Faint = .05f, Clear = .16f;
// How soft a sharp border still is, compared with the smooth one. Hard along the texel grid.
constexpr float Softness = .16f, SoftnessOnGrid = .04f;
// The last mean along a border, in texels.
constexpr float Comb = .35f;

// So many texels around a picture are needed to get its own edges right: 4 for looking along and
// across a border, 3 for the mean and for each correction, and 7 for finding the direction.
constexpr int Rim = 4, Reach = 3, Find = 7;
constexpr int Margin = Rim + Reach + Reach * (Corrections - 1) + Find;

Vec Least(Vec a, Vec b) { return a < b ? a : b; }
Vec Most(Vec a, Vec b) { return a > b ? a : b; }
Vec Size(Vec a) { return a < 0 ? -a : a; }
float Sum(Vec a) { return a[0] + a[1] + a[2] + a[3]; }
bool Same(Vec a, Vec b) { return !memcmp(&a, &b, sizeof(Vec)); }
/// How far a number is on its way from one to another, from 0 to 1.
float Way(float at, float from, float to) { return std::clamp((at - from) / (to - from), 0.f, 1.f); }

/// Which texel stands at a place that may be outside of the picture.
int Inside(int at, int size, int wrap)
{
    if (wrap == 0) return std::clamp(at, 0, size - 1);
    const int period = wrap == 1 ? size : 2 * size;
    at = (at % period + period) % period;
    return at < size ? at : period - 1 - at;
}

/// A grid of values with some room around it.
template<typename T>
struct Grid
{
    Grid(int width, int height, int margin)
        : Stride(width + 2 * margin), Rows(height + 2 * margin), Room(margin), Values(size_t(Stride) * Rows) {}

    T* At(int x, int y) { return &Values[size_t(y + Room) * Stride + x + Room]; }
    const T* At(int x, int y) const { return &Values[size_t(y + Room) * Stride + x + Room]; }

    const int Stride, Rows, Room;
    std::vector<T> Values;
};

using Texels = Grid<Vec>;

/// The distances from a spot to the texels around it, multiplied with each other.
template<int Far>
struct Around
{
    static constexpr int Width = 2 * Far + 1, Count = Width * Width, Fours = (Count + 3) / 4;
    Vec XX[Fours], XY[Fours], YY[Fours];

    Around() = default;
    Around(float x, float y)
    {
        for (int i = 0; i < 4 * Fours; i++)
        {
            // The last three do not exist and are far away.
            const float dx = i < Count ? float(i % Width - Far) - x : 1e6f, dy = i < Count ? float(i / Width - Far) - y : 1e6f;
            XX[i / 4][i % 4] = dx * dx;
            XY[i / 4][i % 4] = i < Count ? dx * dy : 0;
            YY[i / 4][i % 4] = dy * dy;
        }
    }
};

/// Which way a border runs at one spot, and how clearly.
struct Direction
{
    /// The doubled angle. It has no jump where a line points back at itself.
    float Cos, Sin;
    /// Both from 0 to 1.
    float Clearness, Straightness;

    /// From what is right here, and from a wider look around.
    Direction(Vec close, Vec wide)
    {
        const float difference = close[0] - close[2], twice = 2 * close[1], sum = close[0] + close[2];
        const float root = sqrtf(difference * difference + twice * twice);
        Cos = root > 1e-12f ? difference / root : 1;
        Sin = root > 1e-12f ? twice / root : 0;
        const float strongest = (sum + root) / 2, share = root / (sum + Quiet);
        Clearness = share * share * (strongest / (strongest + Quiet));

        const float wideDifference = wide[0] - wide[2], wideTwice = 2 * wide[1];
        const float wideRoot = sqrtf(wideDifference * wideDifference + wideTwice * wideTwice);
        Straightness = Way(wideRoot / (wide[0] + wide[2] + Quiet), Winding, Straight);
        if (Straightness <= 0) return;
        // On a long stair, only the wider look sees more than the step right here.
        Cos += (wideDifference / wideRoot - Cos) * Straightness;
        Sin += (wideTwice / wideRoot - Sin) * Straightness;
        const float length = std::max(sqrtf(Cos * Cos + Sin * Sin), 1e-6f);
        Cos /= length;
        Sin /= length;
        Clearness += (1 - Clearness) * Straightness;
    }

    /// One texel across the border.
    float AcrossX() const { return sqrtf(std::max(0.f, (1 + Cos) / 2)); }
    float AcrossY() const { return copysignf(sqrtf(std::max(0.f, (1 - Cos) / 2)), Sin); }
};

/// The color between four others.
Vec Between(const Vec* at, int stride, float dx, float dy)
{
    const float left = floorf(dx), top = floorf(dy), fx = dx - left, fy = dy - top;
    at += int(top) * stride + int(left);
    return (at[0] * (1 - fx) + at[1] * fx) * (1 - fy) + (at[stride] * (1 - fx) + at[stride + 1] * fx) * fy;
}

/// The mean of the texels around the closest one, long along a border and short across it.
template<int Far>
Vec Mean(const Vec* texel, int stride, const Around<Far>& around, const Direction& direction)
{
    constexpr int Fours = Around<Far>::Fours, Width = Around<Far>::Width;
    const float along = Across + (Along - Across) * direction.Clearness + (StraightOn - Along) * direction.Straightness;
    const float a = 1 / (Across * Across), b = 1 / (along * along);
    const float middle = (a + b) / 2, turn = (a - b) / 2;
    const float xx = middle + turn * direction.Cos, yy = middle - turn * direction.Cos, xy = 2 * turn * direction.Sin;

    Vec weights[Fours], total {};
    for (int i = 0; i < Fours; i++)
    {
        const Vec weight = Most(1 - (around.XX[i] * xx + around.XY[i] * xy + around.YY[i] * yy), Vec {});
        weights[i] = weight * weight;
        total += weights[i];
    }
    float weight[4 * Fours];
    memcpy(weight, weights, sizeof(weight));
    Vec sum {};
    for (int y = 0, i = 0; y < Width; y++)
        for (int x = 0; x < Width; x++, i++)
            sum += texel[(y - Far) * stride + x - Far] * weight[i];
    return sum / Sum(total);
}

/// The texels around one spot. The far ones only count along a border that runs straight on.
struct Neighbors
{
    Around<2> Close;
    Around<Reach> Wide;

    Neighbors() = default;
    Neighbors(float x, float y) : Close(x, y), Wide(x, y) {}

    Vec Mix(const Vec* texel, int stride, const Direction& direction) const
    {
        return direction.Straightness > 0 ? Mean(texel, stride, Wide, direction) : Mean(texel, stride, Close, direction);
    }
};

/// Colors or transparency of a texture, and what the filter finds out about them.
struct Layer
{
    /// Hidden texels have no say in where a border runs.
    Layer(Texels&& texels, int width, int height, const int (&wrap)[2], const std::vector<u8>* visible, bool mix, const std::atomic<bool>& stop)
        : Width(width), Height(height), Plain(std::move(texels)), Boosted(width, height, Margin), Tensor(width, height, Margin), Wide(width, height, Margin)
    {
        Texels steps(width, height, Margin);
        FindChanges(visible, steps);
        if (mix && MixPatterns(steps, wrap)) FindChanges(visible, steps);
        FindDirections(steps);
        Boosted.Values = Plain.Values;
        Correct(stop);
    }

    const int Width, Height;
    /// The colors, the same with more contrast in small things, and the direction of borders close by
    /// and around. The last number of Wide says how little contrast was added, from 0 to 1.
    Texels Plain, Boosted, Tensor, Wide;

private:
    /// How the colors change around each texel. Steps gets the change from one texel to the next.
    void FindChanges(const std::vector<u8>* visible, Texels& steps)
    {
        // From left to right and from top to bottom. The change along a border is zero, so these
        // products tell its direction.
        const int stride = Plain.Stride;
        for (int y = 1 - Margin; y < Height + Margin - 1; y++)
        {
            const Vec* in = Plain.At(0, y);
            Vec *out = Tensor.At(0, y), *step = steps.At(0, y);
            for (int x = 1 - Margin; x < Width + Margin - 1; x++)
            {
                out[x] = step[x] = Vec {};
                if (visible && !(*visible)[in + x - Plain.Values.data()]) continue;
                const Vec upper = in[x + 1 - stride] - in[x - 1 - stride], lower = in[x + 1 + stride] - in[x - 1 + stride];
                const Vec left = in[x - 1 + stride] - in[x - 1 - stride], right = in[x + 1 + stride] - in[x + 1 - stride];
                const Vec gx = (3 * (upper + lower) + 10 * (in[x + 1] - in[x - 1])) / 32;
                const Vec gy = (3 * (left + right) + 10 * (in[x + stride] - in[x - stride])) / 32;
                out[x] = Vec {Sum(gx * gx), Sum(gx * gy), Sum(gy * gy), 0};
                const Vec west = in[x] - in[x - 1], east = in[x + 1] - in[x], north = in[x] - in[x - stride], south = in[x + stride] - in[x];
                step[x] = Vec {Sum(west * west + east * east) / 2, 0, Sum(north * north + south * south) / 2, 0};
            }
        }
        // One texel alone says little, so the ones around it count too.
        Blur(Tensor, Tensor, 1, 1);
        Blur(steps, steps, 1, 1);
    }

    /// See Repeating.
    static float Repetition(Vec tensor, Vec step) { return (step[0] + step[2]) / (tensor[0] + tensor[2] + 1e-6f); }

    /// Makes one color of two that take turns in both directions.
    bool MixPatterns(const Texels& steps, const int (&wrap)[2])
    {
        Grid<float> shares(Width, Height, 1);
        bool found = false;
        for (int y = -1; y <= Height; y++)
            for (int x = -1; x <= Width; x++)
            {
                const Vec step = *steps.At(x, y);
                if (step[0] + step[2] <= Quiet) continue;
                const float evenness = std::min(step[0], step[2]) / std::max(step[0], step[2]);
                const float share = Way(Repetition(*Tensor.At(x, y), step), Mixing, Mixed) * Way(evenness, .3f, .6f);
                *shares.At(x, y) = share;
                found = found || share > 0;
            }
        if (!found) return false;

        const Texels before = Plain;
        for (int y = 0; y < Height; y++)
            for (int x = 0; x < Width; x++)
            {
                // The outermost texels of a pattern have other things beside them, but belong to it.
                float share = 0;
                for (int i = 0; i < 9; i++) share = std::max(share, *shares.At(x + i % 3 - 1, y + i / 3 - 1));
                if (share <= 0) continue;
                const auto row = [&](int at) { return *before.At(x - 1, at) + 2 * *before.At(x, at) + *before.At(x + 1, at); };
                *Plain.At(x, y) += ((row(y - 1) + 2 * row(y) + row(y + 1)) / 16 - *before.At(x, y)) * share;
            }
        for (int y = -Margin; y < Height + Margin; y++)
            for (int x = -Margin; x < Width + Margin; x++)
                *Plain.At(x, y) = *Plain.At(Inside(x, Width, wrap[0]), Inside(y, Height, wrap[1]));
        return true;
    }

    void FindDirections(const Texels& steps)
    {
        for (size_t i = 0; i < steps.Values.size(); i++)
            if (const float share = Way(Repetition(Tensor.Values[i], steps.Values[i]), Repeating, Repeats); share > 0)
                Tensor.Values[i] += steps.Values[i] * share / 4;
        // The same once more, further around.
        Blur(Tensor, Wide, 2, 3);
    }

    /// Takes texels with a distance of step into the mean. So many at the border have no value yet.
    static void Blur(const Texels& from, Texels& to, int step, int border)
    {
        const auto mean = [step](const Vec* at, int next) {
            next *= step;
            return (at[-2 * next] + at[2 * next] + 4 * (at[-next] + at[next]) + 6 * at[0]) / 16;
        };
        const int inner = border + 2 * step;
        Texels rows(from.Stride, from.Rows, 0);
        for (int y = border; y < from.Rows - border; y++)
            for (int x = inner; x < from.Stride - inner; x++) *rows.At(x, y) = mean(&from.Values[size_t(y) * from.Stride + x], 1);
        for (int y = inner; y < from.Rows - inner; y++)
            for (int x = inner; x < from.Stride - inner; x++) to.Values[size_t(y) * from.Stride + x] = mean(rows.At(x, y), from.Stride);
    }

    void Correct(const std::atomic<bool>& stop)
    {
        static const Neighbors middle(0, 0);
        Texels before = Plain;
        for (int step = 0; step < Corrections; step++)
        {
            // Each step needs more texels around than the ones it corrects.
            const int room = Margin - Find - Reach * step;
            for (int y = -room; y < Height + room && !stop; y++)
                for (int x = -room; x < Width + room; x++)
                {
                    const Vec tensor = *Tensor.At(x, y);
                    Vec& wide = *Wide.At(x, y);
                    if (tensor[0] + tensor[2] <= 0 && wide[0] + wide[2] <= 0) continue;
                    // A long border needs no help, it would only get its stairs back. A thin line does.
                    const Direction direction(tensor, wide);
                    if (!step && direction.Straightness > 0) wide[3] = direction.Straightness * (1 - Thinness(x, y, direction));
                    if (wide[3] < 1)
                        *Boosted.At(x, y) += Correction * (1 - wide[3])
                            * (*Plain.At(x, y) - middle.Mix(before.At(x, y), before.Stride, direction));
                }
            if (step + 1 < Corrections) before.Values = Boosted.Values;
        }
    }

    /// 1 if a texel stands out from both sides, 0 if it belongs to one of them.
    float Thinness(int x, int y, const Direction& direction) const
    {
        const float dx = direction.AcrossX(), dy = direction.AcrossY();
        const Vec here = *Plain.At(x, y), one = Between(Plain.At(x, y), Plain.Stride, dx, dy), other = Between(Plain.At(x, y), Plain.Stride, -dx, -dy);
        const float both = Sum(Size(one + other - 2 * here)), sides = Sum(Size(one - other));
        return std::max(0.f, (both - sides) / (both + sides + 1e-6f));
    }
};

/// Some rows of the large picture, with the room around them that the last steps look at.
class Band
{
public:
    Band(int width, int scale)
        : Width(width), Scale(scale), Room(scale * Rim - scale / 2), Across(width * scale + 2 * Room)
    {
        for (int y = 0; y < Scale; y++)
            for (int x = 0; x < Scale; x++)
            {
                Spot& spot = Spots[y * Scale + x];
                const float fx = (x + .5f) / Scale, fy = (y + .5f) / Scale;
                spot.Right = fx > .5f;
                spot.Low = fy > .5f;
                spot.Close = Neighbors(spot.Right ? fx - 1 : fx, spot.Low ? fy - 1 : fy);
                spot.Shares[0] = (1 - fx) * (1 - fy);
                spot.Shares[1] = fx * (1 - fy);
                spot.Shares[2] = (1 - fx) * fy;
                spot.Shares[3] = fx * fy;
            }
    }

    /// Texel rows from first to last - 1. The result has one row after the other, without any room.
    const std::vector<Vec>& Draw(const Layer& layer, const Grid<u8>* needed, int first, int last, TextureStyle style)
    {
        First = first;
        Rows = (last - first) * Scale + 2 * Room;
        Soft.assign(size_t(Across) * Rows, Vec {});
        Normals.assign(size_t(Across) * Rows, Normal {});
        DrawSoft(layer, needed, last);

        const int height = (last - first) * Scale, width = Width * Scale;
        Result.resize(size_t(width) * height);
        if (style == TextureStyle::Sharp)
        {
            // The last mean looks a little further.
            const int more = int(ceilf(Comb * Scale));
            Crisp = Soft;
            for (int y = Room - more; y < Rows - Room + more; y++)
                for (int x = Room - more; x < Across - Room + more; x++)
                    if (const Normal& normal = Normals[size_t(y) * Across + x]; normal.Border)
                        Crisp[size_t(y) * Across + x] = Sharpen(&Soft[size_t(y) * Across + x], normal);
        }
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++)
            {
                const size_t at = size_t(y + Room) * Across + x + Room;
                Vec color = Soft[at];
                if (style == TextureStyle::Sharp && Normals[at].Border)
                {
                    const Normal& normal = Normals[at];
                    const float reach = Comb * Scale * normal.Clearness;
                    const float dx = -normal.Y * reach, dy = normal.X * reach;
                    color = (Between(&Crisp[at], Across, dx, dy) + 2 * Crisp[at] + Between(&Crisp[at], Across, -dx, -dy)) / 4;
                }
                Result[size_t(y) * width + x] = color;
            }
        return Result;
    }

private:
    /// One of the pixels between four texels.
    struct Spot
    {
        Neighbors Close;
        float Shares[4];
        bool Right, Low;
    };

    /// Points across the border.
    struct Normal
    {
        float X, Y, Clearness;
        bool Border;
    };

    void DrawSoft(const Layer& layer, const Grid<u8>* needed, int last)
    {
        for (int cy = First - Rim; cy < last + Rim - 1; cy++)
            for (int cx = -Rim; cx < Width + Rim - 1; cx++)
            {
                const Vec* plain = layer.Plain.At(cx, cy);
                const int stride = layer.Plain.Stride;
                const Vec *tensor = layer.Tensor.At(cx, cy), *wide = layer.Wide.At(cx, cy);
                const Vec* boosted = layer.Boosted.At(cx, cy);

                // Added contrast must not make bright rims. So the colors stay between those of the four
                // texels around. Next to a border that runs straight on, the ones behind them count too.
                Vec low = plain[0], high = plain[0];
                const auto include = [&](Vec& least, Vec& most, int from, int to) {
                    for (int y = from; y < to; y++)
                        for (int x = from; x < to; x++)
                        {
                            least = Least(least, plain[y * stride + x]);
                            most = Most(most, plain[y * stride + x]);
                        }
                };
                include(low, high, 0, 2);
                if (const float straight = std::min({wide[0][3], wide[1][3], wide[stride][3], wide[stride + 1][3]}); straight > 0)
                {
                    Vec lowest = low, highest = high;
                    include(lowest, highest, -1, 3);
                    low += (lowest - low) * straight;
                    high += (highest - high) * straight;
                }
                const bool even = Same(low, high) || (needed && !*needed->At(cx, cy));

                const size_t start = size_t((cy - First + Rim) * Scale) * Across + (cx + Rim) * Scale;
                for (int i = 0; i < Scale * Scale; i++)
                {
                    const Spot& spot = Spots[i];
                    const size_t at = start + size_t(i / Scale) * Across + i % Scale;
                    if (even)
                    {
                        Soft[at] = plain[0];
                        continue;
                    }
                    const auto here = [&](const Vec* at) {
                        return Vec(at[0] * spot.Shares[0] + at[1] * spot.Shares[1] + at[stride] * spot.Shares[2] + at[stride + 1] * spot.Shares[3]);
                    };
                    const Direction direction(here(tensor), here(wide));
                    const Vec* closest = boosted + (spot.Low ? stride : 0) + (spot.Right ? 1 : 0);
                    Soft[at] = Least(high, Most(low, spot.Close.Mix(closest, stride, direction)));
                    Normals[at] = {direction.AcrossX(), direction.AcrossY(), direction.Clearness, true};
                }
            }
    }

    /// Finds the border closest to a pixel and makes the way from one color to the other short.
    Vec Sharpen(const Vec* pixel, const Normal& normal) const
    {
        constexpr int Middle = Steps, End = 2 * Steps;
        Vec line[End + 1];
        bool known[End + 1] = {};
        const float dx = normal.X * Step * Scale, dy = normal.Y * Step * Scale;
        const auto color = [&](int i) -> const Vec& {
            if (!known[i])
            {
                line[i] = i == Middle ? *pixel : Between(pixel, Across, dx * (i - Middle), dy * (i - Middle));
                known[i] = true;
            }
            return line[i];
        };

        // The channel that changes most decides.
        const Vec change = Size(color(Middle + 1) - color(Middle - 1));
        const int channel = change[0] >= change[1] ? (change[0] >= change[2] ? 0 : 2) : (change[1] >= change[2] ? 1 : 2);
        const auto slope = [&](int i) { return color(i + 1)[channel] - color(i)[channel]; };

        // First to the steepest place nearby.
        const bool onwards = fabsf(slope(Middle)) >= fabsf(slope(Middle - 1));
        int steepest = onwards ? Middle : Middle - 1;
        for (int i = steepest + (onwards ? 1 : -1); i >= 0 && i < End && fabsf(slope(i)) > fabsf(slope(steepest)); i += onwards ? 1 : -1)
            steepest = i;
        const float steepness = slope(steepest), enough = Flattening * fabsf(steepness), sign = steepness < 0 ? -1 : 1;

        // Then to both of its ends. They lie between two steps, so that they never jump from one pixel
        // to the next.
        int first = steepest, last = steepest;
        while (first > 0 && slope(first - 1) * sign > enough) first--;
        while (last < End - 1 && slope(last + 1) * sign > enough) last++;
        const auto beyond = [&](int inner, int outer) {
            const float in = slope(inner) * sign, out = slope(outer) * sign;
            return (in - enough) / std::max(in - out, 1e-6f);
        };
        const float from = first > 0 ? first + .5f - beyond(first, first - 1) : .5f;
        const float to = last < End - 1 ? last + .5f + beyond(last, last + 1) : End - .5f;
        if (from >= Middle || to <= Middle) return *pixel;

        const auto between = [&](float at) {
            const int i = std::min(int(at), End - 1);
            return Vec(color(i) + (color(i + 1) - color(i)) * (at - i));
        };
        const Vec one = between(from), other = between(to);
        const float difference = other[channel] - one[channel];
        const float strength = Way(fabsf(difference), Faint, Clear) * Way((to - from) * Step, Gradient, Border);
        if (strength <= 0) return *pixel;
        // The pixels of the large picture meet the borders of the texels exactly, so a border along
        // the grid can be hard. Any other needs a soft pixel, or it would have small stairs.
        const float tilt = Way(std::min(fabsf(normal.X), fabsf(normal.Y)), .02f, .15f);
        const float soft = SoftnessOnGrid + (Softness - SoftnessOnGrid) * tilt;
        float share = ((*pixel)[channel] - one[channel]) / difference;
        share = std::clamp((share - .5f) / (2 * soft) + .5f, 0.f, 1.f);
        share *= share * (3 - 2 * share);
        return *pixel + (one + (other - one) * share - *pixel) * strength;
    }

    const int Width, Scale;
    /// Pixels around the picture, and all of them from left to right.
    const int Room, Across;
    int First = 0, Rows = 0;
    Spot Spots[16];
    std::vector<Vec> Soft, Crisp, Result;
    std::vector<Normal> Normals;
};

const u8* Texel(const PlainTexture& texture, int x, int y) { return &texture.Texels[(size_t(y) * texture.Width + x) * 4]; }

/// How different the visible colors of two texels are, up to 248.
int Contrast(const u8* a, const u8* b)
{
    int color = 0;
    for (int i = 0; i < 3; i++) color = std::max(color, abs(a[i] - b[i]));
    return color * std::min(a[3], b[3]) / 248;
}

/// Games often leave repeat on for a picture that is only there once. Then its opposite edges have
/// nothing to do with each other, and the trunk of a tree must not show up above its crown.
bool EdgesApart(const PlainTexture& texture, int axis)
{
    const int length = axis ? texture.Width : texture.Height, depth = axis ? texture.Height : texture.Width;
    // Borders that stand alone, by outline and by color. In noise there is one everywhere, which says nothing.
    const auto border = [](int before, int here, int after) { return here > 62 && here > 2 * std::max(before, after); };
    int fits = 0, outlines = 0, borders = 0, bordersInside = 0;
    for (int i = 0; i < length; i++)
    {
        const auto at = [&](int d) { return axis ? Texel(texture, i, d % depth) : Texel(texture, d % depth, i); };
        const auto veil = [&](int d) { return abs(at(d)[3] - at(d + 1)[3]); };
        // From one texel to the next, beginning with the way over the edge.
        const u8 *last = at(depth - 1), *first = at(0);
        int before = Contrast(at(depth - 2), last), here = Contrast(last, first);
        const int over = std::max(here, veil(depth - 1));
        for (int d = 0; d < depth; d++)
        {
            const int after = Contrast(at(d), at(d + 1));
            if (border(before, here, after)) (d ? bordersInside : borders)++;
            before = here;
            here = after;
        }
        if (border(veil(depth - 2), veil(depth - 1), veil(0))) outlines++;
        else if (over < 50 && std::max(first[3], last[3]) > 16) fits++;
    }
    // A picture of many small things has borders everywhere, and some just happen to be at its edge.
    return outlines * 3 > fits || (borders * 3 > fits && borders * (depth - 1) > 3 * bordersInside);
}

/// Gives hidden texels the color of the visible ones beside them. Otherwise a hidden color, which
/// can be anything, would show at the outline.
void FillHidden(Texels& colors, std::vector<u8> visible)
{
    // What is too far away for that gets the mean of all.
    Vec all {};
    int count = 0;
    for (size_t i = 0; i < visible.size(); i++)
        if (visible[i])
        {
            all += colors.Values[i];
            count++;
        }
    all /= float(std::max(count, 1));
    for (size_t i = 0; i < visible.size(); i++)
        if (!visible[i]) colors.Values[i] = all;

    std::vector<size_t> hidden, still;
    std::vector<std::pair<size_t, Vec>> found;
    for (int y = 1; y < colors.Rows - 1; y++)
        for (int x = 1; x < colors.Stride - 1; x++)
            if (const size_t at = size_t(y) * colors.Stride + x; !visible[at]) hidden.push_back(at);

    // As far as the filter can see from a visible texel.
    for (int round = 0; round < 6 && !hidden.empty(); round++)
    {
        still.clear();
        found.clear();
        for (const size_t at : hidden)
        {
            Vec sum {};
            float total = 0;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++)
                    if (const size_t other = at + size_t(dy * colors.Stride + dx); visible[other])
                    {
                        const float weight = dx && dy ? 1 : 2;
                        sum += colors.Values[other] * weight;
                        total += weight;
                    }
            if (total > 0) found.emplace_back(at, sum / total);
            else still.push_back(at);
        }
        for (const auto& [at, color] : found)
        {
            colors.Values[at] = color;
            visible[at] = 1;
        }
        hidden.swap(still);
    }
}
}

PlainTexture DecodeTexture(u32 textureParam, u32 texturePalette, const u8* texels, const u8* colors)
{
    const u32 format = (textureParam >> 26) & 7;
    PlainTexture result;
    result.Width = 8 << ((textureParam >> 20) & 7);
    result.Height = 8 << ((textureParam >> 23) & 7);
    for (int axis = 0; axis < 2; axis++)
        if (textureParam >> (16 + axis) & 1) result.Wrap[axis] = (textureParam >> (18 + axis) & 1) ? 2 : 1;

    const u32 start = (textureParam & 0xFFFF) << 3, palette = texturePalette << (format == 2 ? 3 : 4);
    const bool clear = textureParam & (1u << 29);
    const u32 area = u32(result.Width) * result.Height;
    result.Texels.resize(size_t(area) * 4);

    const auto byte = [&](u32 at) -> u32 { return texels[at & 0x7FFFF]; };
    const auto entry = [&](u32 index) -> u32 {
        const u32 at = (palette + index * 2) & 0x1FFFE;
        return colors[at] | colors[at + 1] << 8;
    };
    // The second color takes part with so many eighths. Alpha has 31 levels, like the colors.
    const auto put = [&](u32 at, u32 one, u32 other, u32 eighths, u32 alpha) {
        u8* texel = &result.Texels[size_t(at) * 4];
        for (int i = 0; i < 3; i++)
            texel[i] = u8((one >> (5 * i) & 31) * (8 - eighths) + (other >> (5 * i) & 31) * eighths);
        texel[3] = u8(alpha * 8);
    };
    const auto index = [&](u32 at, u32 value) { put(at, entry(value), 0, 0, clear && !value ? 0 : 31); };

    for (u32 i = 0; i < area; i++)
    {
        switch (format)
        {
        case 1:
        {
            const u32 value = byte(start + i), alpha = value >> 5;
            put(i, entry(value & 31), 0, 0, alpha * 4 + alpha / 2);
            break;
        }
        case 2: index(i, byte(start + i / 4) >> (i % 4 * 2) & 3); break;
        case 3: index(i, byte(start + i / 2) >> (i % 2 * 4) & 15); break;
        case 4: index(i, byte(start + i)); break;
        case 5:
        {
            const u32 x = i % result.Width, y = i / result.Width, block = y / 4 * (result.Width / 4) + x / 4;
            const u32 value = byte(start + block * 4 + y % 4) >> (x % 4 * 2) & 3;
            const u32 words = 0x20000 + ((start & 0x1FFFC) >> 1) + (start >= 0x40000 ? 0x10000 : 0);
            const u32 info = byte(words + block * 2) | byte(words + block * 2 + 1) << 8;
            const u32 first = (info & 0x3FFF) * 2;
            // Two modes mix the third and fourth color, two have a clear one.
            switch (info >> 14)
            {
            case 0: put(i, entry(first + value), 0, 0, value < 3 ? 31 : 0); break;
            case 1:
                if (value < 2) put(i, entry(first + value), 0, 0, 31);
                else put(i, entry(first), entry(first + 1), 4, value == 2 ? 31 : 0);
                break;
            case 2: put(i, entry(first + value), 0, 0, 31); break;
            case 3:
                if (value < 2) put(i, entry(first + value), 0, 0, 31);
                else put(i, entry(first), entry(first + 1), value == 2 ? 3 : 5, 31);
                break;
            }
            break;
        }
        case 6:
        {
            const u32 value = byte(start + i);
            put(i, entry(value & 7), 0, 0, value >> 3);
            break;
        }
        case 7:
        {
            const u32 value = byte(start + i * 2) | byte(start + i * 2 + 1) << 8;
            put(i, value, 0, 0, value >> 15 ? 31 : 0);
            break;
        }
        }
    }
    return result;
}

int Enlargement(int width, int height)
{
    const int longer = std::max(width, height);
    return longer <= 128 ? 4 : longer <= 512 ? 2 : 1;
}

LargeTexture Enlarge(const PlainTexture& texture, TextureStyle style, const std::atomic<bool>& stop, int scale)
{
    LargeTexture result;
    const int width = texture.Width, height = texture.Height;
    if (!scale) scale = Enlargement(width, height);
    if (width < 1 || height < 1 || scale < 2 || texture.Texels.size() != size_t(width) * height * 4) return result;

    int wrap[2];
    for (int axis = 0; axis < 2; axis++)
    {
        wrap[axis] = texture.Wrap[axis];
        if (wrap[axis] == 1 && EdgesApart(texture, axis))
        {
            wrap[axis] = 0;
            result.Apart |= 1 << axis;
        }
    }

    Texels colors(width, height, Margin), alphas(width, height, Margin);
    std::vector<u8> visible(colors.Values.size());
    bool allSolid = true, anyHidden = false, anyVeil = false;
    for (int y = -Margin; y < height + Margin; y++)
        for (int x = -Margin; x < width + Margin; x++)
        {
            const u8* texel = Texel(texture, Inside(x, width, wrap[0]), Inside(y, height, wrap[1]));
            *colors.At(x, y) = Vec {float(texel[0]), float(texel[1]), float(texel[2]), 0} / 248;
            *alphas.At(x, y) = Vec {texel[3] / 248.f, 0, 0, 0};
            visible[colors.At(x, y) - colors.Values.data()] = texel[3] > 0;
            allSolid = allSolid && texel[3] == 248;
            anyHidden = anyHidden || !texel[3];
            anyVeil = anyVeil || (texel[3] && texel[3] != 248);
        }

    // Colors only matter where something can be seen, and a little around it.
    std::optional<Grid<u8>> needed;
    if (anyHidden)
    {
        needed.emplace(width, height, Margin);
        for (int y = -Rim; y < height + Rim; y++)
            for (int x = -Rim; x < width + Rim; x++)
                for (int i = 0; i < 100 && !*needed->At(x, y); i++)
                    *needed->At(x, y) = visible[colors.At(x + i % 10 - 4, y + i / 10 - 4) - colors.Values.data()];
        FillHidden(colors, visible);
    }

    const Layer color(std::move(colors), width, height, wrap, anyHidden ? &visible : nullptr, true, stop);
    std::optional<Layer> alpha;
    // Where a texture can only be there or not, there is nothing between the two to mix them to.
    if (!allSolid) alpha.emplace(std::move(alphas), width, height, wrap, nullptr, anyVeil, stop);

    result.Image.Width = width * scale;
    result.Image.Height = height * scale;
    result.Image.Pixels.resize(size_t(width) * scale * height * scale * 4);
    Band colorBand(width, scale), alphaBand(width, scale);
    constexpr int BandRows = 32;
    for (int first = 0; first < height; first += BandRows)
    {
        if (stop) return {};
        const int last = std::min(first + BandRows, height);
        const std::vector<Vec>& rows = colorBand.Draw(color, needed ? &*needed : nullptr, first, last, style);
        const std::vector<Vec>* veil = alpha ? &alphaBand.Draw(*alpha, nullptr, first, last, style) : nullptr;
        u8* out = &result.Image.Pixels[size_t(first) * scale * width * scale * 4];
        for (size_t i = 0; i < rows.size(); i++, out += 4)
        {
            const float share = veil ? std::clamp((*veil)[i][0], 0.f, 1.f) : 1;
            const Vec pixel = Least(Most(rows[i], Vec {}), Vec {1, 1, 1, 1}) * share * 255 + .5f;
            for (int channel = 0; channel < 3; channel++) out[channel] = u8(pixel[channel]);
            out[3] = u8(share * 255 + .5f);
        }
    }
    return result;
}

std::atomic<TextureStyle> TextureFilter::Chosen = TextureStyle::Original;
std::atomic<int> TextureFilter::Missing = 0;

void TextureFilter::Choose(int style)
{
    // Until the renderer has seen the choice, nobody knows better.
    Missing = style ? 1 : 0;
    Chosen = style == 1 ? TextureStyle::Smooth : style == 2 ? TextureStyle::Sharp : TextureStyle::Original;
}

TextureFilter::TextureFilter()
{
    // The emulation, its sound and the picture need some processors for themselves.
    const int count = std::clamp(int(std::thread::hardware_concurrency()) / 3, 1, 3);
    for (int i = 0; i < count; i++) Threads.emplace_back([this] { Work(); });
}

TextureFilter::~TextureFilter()
{
    {
        std::lock_guard guard(Lock);
        Closed = true;
        Stop = true;
    }
    Wake.notify_all();
    for (std::thread& thread : Threads) thread.join();
}

void TextureFilter::Request(int number, PlainTexture&& texture, TextureStyle style)
{
    {
        std::lock_guard guard(Lock);
        Wanted.push_back({number, style, std::move(texture)});
    }
    Wake.notify_one();
}

std::optional<std::pair<int, LargeTexture>> TextureFilter::Take()
{
    std::optional<std::pair<int, LargeTexture>> result;
    {
        std::lock_guard guard(Lock);
        if (Finished.empty()) return result;
        result = std::move(Finished.front());
        Finished.pop_front();
        FinishedBytes -= result->second.Image.Pixels.size();
    }
    // A thread may have stopped at the memory limit.
    Wake.notify_one();
    return result;
}

void TextureFilter::Forget()
{
    {
        std::lock_guard guard(Lock);
        Wanted.clear();
        Finished.clear();
        FinishedBytes = 0;
        Round++;
    }
    Wake.notify_all();
}

void TextureFilter::Work()
{
    // Less important than the emulation.
    setpriority(PRIO_PROCESS, gettid(), 5);
    // Finished textures wait here until the renderer takes them. This limits their memory.
    constexpr size_t MaxFinishedBytes = 32 * 1024 * 1024;

    std::unique_lock guard(Lock);
    for (;;)
    {
        Wake.wait(guard, [this] { return Closed || (!Wanted.empty() && FinishedBytes < MaxFinishedBytes); });
        if (Closed) return;
        const Job job = std::move(Wanted.front());
        Wanted.pop_front();
        const u32 round = Round;
        guard.unlock();
        LargeTexture large = Enlarge(job.Texture, job.Style, Stop);
        guard.lock();
        if (round != Round) continue;
        FinishedBytes += large.Image.Pixels.size();
        Finished.emplace_back(job.Number, std::move(large));
    }
}

}

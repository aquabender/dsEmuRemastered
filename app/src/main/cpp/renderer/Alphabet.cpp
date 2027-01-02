#include "Alphabet.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <unordered_map>

namespace Twinleaf
{

namespace
{
using Point = TypefacePen::Point;

/// In the units of the drawings, where Y goes up from the line.
constexpr float CapitalHeight = 68, SmallHeight = 49.6f;
/// How thick most strokes are drawn, at the sides of a letter and above and below.
constexpr float Side = 11.6f, Flat = 8.6f;
/// A drawing that is not wider is a single stroke, perhaps with a dot.
constexpr float SingleStroke = 20;

struct Drawing
{
    TypefacePen::Outline Lines;
    Point Least = {1e9f, 1e9f}, Most = {-1e9f, -1e9f};
    /// How thick the strokes of this one are, at its sides and above and below.
    Point Strokes = {Side, Flat};
    /// How many of the lines are the letter. The others are a sign at it, and its strokes are this thick.
    size_t Letter = 0;
    float SignStroke = 0;
    /// The sign is one dot or two of them.
    bool Dots = false;

    void Add(const TypefacePen::Outline& lines, float right, float up)
    {
        for (const auto& line : lines)
        {
            auto& added = Lines.emplace_back();
            for (const Point point : line)
            {
                added.push_back({point.X + right, point.Y + up});
                Least = {std::min(Least.X, added.back().X), std::min(Least.Y, added.back().Y)};
                Most = {std::max(Most.X, added.back().X), std::max(Most.Y, added.back().Y)};
            }
        }
    }
};

/// The strokes of a character at its sides, those above and below, and its closed lines: X and Y of each point, with |
/// between two lines. All of it is in tenths of a unit.
constexpr struct { u16 Character; short Side, Flat; const char* Lines; } Drawn[] = {
#include "Alphabet.inc"
};

/// Letters with a sign above or below them: the letter, the sign, and the character that they make.
constexpr char16_t Together[][4] = {
    u"A`À", u"A´Á", u"A^Â", u"A˜Ã", u"A¨Ä", u"A˚Å", u"E`È", u"E´É", u"E^Ê", u"E¨Ë", u"I`Ì", u"I´Í", u"I^Î", u"I¨Ï", u"N˜Ñ",
    u"O`Ò", u"O´Ó", u"O^Ô", u"O˜Õ", u"O¨Ö", u"U`Ù", u"U´Ú", u"U^Û", u"U¨Ü", u"Y´Ý", u"Y¨Ÿ",
    u"a`à", u"a´á", u"a^â", u"a˜ã", u"a¨ä", u"a˚å", u"e`è", u"e´é", u"e^ê", u"e¨ë", u"ı`ì", u"ı´í", u"ı^î", u"ı¨ï", u"n˜ñ",
    u"o`ò", u"o´ó", u"o^ô", u"o˜õ", u"o¨ö", u"u`ù", u"u´ú", u"u^û", u"u¨ü", u"y´ý", u"y¨ÿ", u"c¸ç", u"C¸Ç", u"ı˙i", u"ȷ˙j",
};

bool IsCapital(u16 character) { return (character >= 'A' && character <= 'Z') || (character >= 0xC0 && character <= 0xDE && character != 0xD7) || character == 0x152 || character == 0x178; }
bool IsDigit(u16 character) { return character >= '0' && character <= '9'; }
bool IsSmall(u16 character) { return (character >= 'a' && character <= 'z') || (character >= 0xDF && character <= 0xFF && character != 0xF7) || character == 0x153 || character == 0x131; }

const Drawing* DrawingOf(u16 character)
{
    static const std::unordered_map<u16, Drawing> all = [] {
        std::unordered_map<u16, Drawing> drawings;
        for (const auto& [number, side, flat, text] : Drawn)
        {
            TypefacePen::Outline lines(1);
            for (const char* at = text; *at;)
            {
                if (*at == '|') lines.emplace_back(), at++;
                char* next;
                const float x = float(std::strtol(at, &next, 10)) / 10, y = float(std::strtol(next, &next, 10)) / 10;
                lines.back().push_back({x, y});
                at = next;
            }
            Drawing& drawing = drawings[number];
            drawing.Add(lines, 0, 0);
            drawing.Strokes = {float(side) / 10, float(flat) / 10};
        }
        for (const auto& [letter, sign, both, end] : Together)
        {
            const Drawing &below = drawings.at(letter), &above = drawings.at(sign);
            Drawing drawing;
            drawing.Add(below.Lines, 0, 0);
            drawing.Letter = drawing.Lines.size();
            drawing.Strokes = below.Strokes;
            drawing.Dots = sign == u'¨' || sign == u'˙';
            drawing.SignStroke = sign == u'˚' ? 5.6f : sign == u'¸' ? 6.7f : sign == u'˜' ? 7.6f : sign == u'¨' ? 6.f : 9.f;
            // The signs above are drawn for small letters. The stem of j lies at its right side.
            const float middle = sign == u'˙' ? below.Most.X - Side / 2 : (below.Least.X + below.Most.X) / 2;
            drawing.Add(above.Lines, middle - (above.Least.X + above.Most.X) / 2, IsCapital(letter) && sign != u'¸' ? CapitalHeight - SmallHeight : 0);
            drawings[both] = std::move(drawing);
        }
        return drawings;
    }();
    const auto known = all.find(character);
    return known == all.end() ? nullptr : &known->second;
}

/// Where the ink of a game's letter starts and ends. Soft edges say it more exactly than whole pixels.
struct Ink
{
    float Left, Top, Right = 0, Bottom = 0;

    Ink(const u8* cover, int width, int height) : Left(float(width)), Top(float(height))
    {
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++)
            {
                const float shade = float(cover[y * width + x]) / 255;
                if (shade <= 0) continue;
                Left = std::min(Left, float(x + 1) - shade), Right = std::max(Right, float(x) + shade);
                Top = std::min(Top, float(y + 1) - shade), Bottom = std::max(Bottom, float(y) + shade);
            }
    }
};

/// The one in the middle, or 0 if there is none.
float Middle(std::vector<float>& values)
{
    if (values.empty()) return 0;
    const auto middle = values.begin() + std::ptrdiff_t(values.size() / 2);
    std::nth_element(values.begin(), middle, values.end());
    return *middle;
}
}

u16 Alphabet::CharacterOf(u16 number, GameFont::Encoding numbers)
{
    if (numbers == GameFont::Windows1252 && number >= 0x80 && number < 0xA0)
    {
        constexpr char16_t own[] = u"€\0‚ƒ„…†‡ˆ‰Š‹Œ\0Ž\0\0‘’“”•–—˜™š›œ\0žŸ";
        number = own[number - 0x80];
    }
    else if (numbers == GameFont::ShiftJis && number >= 0x80)
    {
        constexpr struct { u16 From, To, First; } wide[] = {
            {0x824F, 0x8258, '0'}, {0x8260, 0x8279, 'A'}, {0x8281, 0x829A, 'a'}, {0x8143, 0x8144, 0}, {0x8146, 0x8149, 0},
        };
        u16 found = 0;
        for (const auto& [from, to, first] : wide)
            if (number >= from && number <= to) found = first ? u16(first + number - from) : number == 0x8143 ? ',' : number == 0x8144 ? '.' : ":;?!"[number - 0x8146];
        number = found;
    }
    // Japanese fonts have wide ones of all these signs.
    if (number > 0xFF00 && number < 0xFF5F) number = u16(number - 0xFEE0);
    if (number == '\'') number = 0x2019;
    if (number == 0x2010 || number == 0x2011 || number == 0xAD) number = '-';
    if (number == 0x2212) number = 0x2013;
    if (number == 0x2015) number = 0x2014;
    return DrawingOf(number) ? number : 0;
}

void Alphabet::Learn(u16 character, const u8* cover, int width, int height)
{
    const Drawing* drawing = DrawingOf(character);
    const Ink ink(cover, width, height);
    if (!drawing || character >= 0x80 || ink.Right <= ink.Left) return;
    const bool capital = IsCapital(character), digit = IsDigit(character);
    if (!capital && !digit && !IsSmall(character)) return;

    if (const float width = drawing->Most.X - drawing->Least.X; width > SingleStroke) Widths.push_back((ink.Right - ink.Left) / width);
    // J and Q can go below the line.
    const bool flat = !capital && !digit && std::strchr("acemnorsuvwxz", character);
    if (capital && character != 'J' && character != 'Q') CapitalTops.push_back(ink.Top);
    else if (digit) DigitTops.push_back(ink.Top);
    else if (flat) SmallTops.push_back(ink.Top);
    else return;
    Lines.push_back(ink.Bottom);
}

void Alphabet::Finish()
{
    Line = Middle(Lines), Top = Middle(CapitalTops.empty() ? DigitTops : CapitalTops), Small = Middle(SmallTops);
    if (CapitalTops.empty() && DigitTops.empty()) Top = Line - (Line - Small) * CapitalHeight / SmallHeight;
    if (SmallTops.empty()) Small = Line - (Line - Top) * SmallHeight / CapitalHeight;
    High = (Line - Top) / CapitalHeight;
    // Some fonts run a little wider or narrower than the drawings.
    Wide = std::clamp(Middle(Widths), High * 0.8f, High * 1.25f);
}

TypefacePen::Letter Alphabet::Fit(u16 character, const u8* cover, int width, int height, float stroke) const
{
    const Drawing* drawing = DrawingOf(character);
    const Ink ink(cover, width, height);
    if (!drawing || ink.Right <= ink.Left || Line - Top < 3) return {};
    const Point least = drawing->Least, most = drawing->Most, own = {most.X - least.X, most.Y - least.Y};
    const Point theirs = {ink.Right - ink.Left, ink.Bottom - ink.Top};
    const bool capital = IsCapital(character), small = IsSmall(character), letter = capital || small || IsDigit(character);
    const bool single = own.X < SingleStroke, flat = own.Y < 13 && own.X > SingleStroke;
    const bool dots = std::u16string_view(u".,:;…·•‘’‚“”„").find(character) != std::u16string_view::npos;
    // Brackets, % and others are as high as the letters. What is smaller keeps the size that it has beside them.
    const bool fills = letter || (own.Y > 50 && theirs.Y > own.Y * High * 0.7f && theirs.Y < own.Y * High * 1.4f);

    // The letters of the game have a space between them. A letter may only use a part of it.
    float across = own.X * (dots ? High : Wide), size = 1;
    // Between thin strokes, dots are small.
    if (dots && stroke > 0) size = std::clamp(stroke * 2 / ((Side + Flat) * High), 0.7f, 1.3f), across *= size;
    if (flat) across = std::clamp(across, std::max(theirs.X - 0.3f, 0.5f), theirs.X + 0.6f);
    else if (!fills)
    {
        const float fitting = std::min(1.f, (theirs.X + 0.9f) / across);
        size *= fitting, across *= fitting;
    }
    else if (!single) across = std::clamp(across, theirs.X * 0.75f, theirs.X + 0.5f);

    // Which heights of the drawing come to which rows, from below. The last value is where the ink is not: 1 for above.
    std::vector<std::array<float, 3>> rows;
    if (fills)
    {
        rows.push_back({least.Y, ink.Bottom, -1});
        if (letter && least.Y < -5 && ink.Bottom > Line + 0.6f) rows.push_back({0, Line, -1});
        // A dot needs room for itself and for the space below it.
        const float top = drawing->Dots ? std::max(Small, ink.Top + 13 * High) : Small;
        if (small && most.Y > 53 && ink.Top < top - 0.6f) rows.push_back({SmallHeight, top, 1});
        if (capital && most.Y > 72 && ink.Top < Top - 1.2f) rows.push_back({CapitalHeight, Top, 1});
        rows.push_back({most.Y, ink.Top, 1});
    }
    else
    {
        // A sign has its place beside the letters, and the game can have another one for it.
        rows = {{least.Y, Line - least.Y * High * size, 0}, {most.Y, Line - most.Y * High * size, 0}};
        const float other = (ink.Top + ink.Bottom - rows[0][1] - rows[1][1]) / 2;
        if (least.Y > 14 || std::abs(other) > 1.5f) rows[0][1] += other, rows[1][1] += other;
    }
    for (size_t i = 1; i < rows.size(); i++)
        if (rows[i][1] >= rows[i - 1][1]) return {};

    // A pen around the outline makes the strokes thicker or, if it is less than nothing, thinner. What fills its place
    // gets a little smaller or larger before, so that its size stays the same.
    Point pen, scale;
    // The signs at letters have little room, and a pen must not wipe out their strokes.
    float tight = 0;
    const auto rowOf = [&](size_t step, float pen) { return rows[step][1] + rows[step][2] * pen; };
    for (int i = 0; i < 4; i++)
    {
        scale = {(across - (flat || (fills && !single) ? pen.X * 2 : 0)) / own.X, (rowOf(0, pen.Y) - rowOf(rows.size() - 1, pen.Y)) / own.Y};
        if (dots) break;
        tight = scale.Y;
        for (size_t step = 1; step < rows.size(); step++) tight = std::min(tight, (rowOf(step - 1, pen.Y) - rowOf(step, pen.Y)) / (rows[step][0] - rows[step - 1][0]));
        const auto next = [&](float drawn, float usual, float here, float least) {
            // Where a letter had to become narrower, its strokes should not look much thinner than those beside it.
            // The letters run a little narrower than those of a game, so their strokes need to be thicker for as much ink.
            const float wanted = stroke > 0 ? (stroke * 2.14f * usual / (Side + Flat) - drawn * here) / 2 : drawn * (High - here) * 0.3f;
            return std::clamp(wanted, drawn * least * -0.36f, std::min(drawn * here * 0.4f, (Line - Top) * 0.035f));
        };
        pen = {next(drawing->Strokes.X, Side, scale.X, scale.X), next(drawing->Strokes.Y, Flat, scale.Y, tight)};
        // The length of a dash says nothing about its thickness.
        if (flat) pen.X = pen.Y;
        // A pen works in one direction.
        if ((pen.X < 0) != (pen.Y < 0)) pen.X = pen.Y = (pen.X + pen.Y) / 2;
    }

    // The strokes of a sign at the letter are finer, so a pen that makes the letter thin would take too much of them.
    Point signPen = pen;
    if (const float own = (stroke * 0.8f - drawing->SignStroke * tight) / 2; drawing->Letter && stroke > 0 && own > std::min(pen.X, pen.Y)) signPen = {own, own};
    TypefacePen::Letter result;
    result.Pen = pen;
    result.Sign = drawing->Letter;
    result.SignPen = signPen;
    result.Lines = drawing->Lines;
    for (size_t i = 0; i < result.Lines.size(); i++)
    {
        Point first = {1e9f, 1e9f}, last = {-1e9f, -1e9f};
        for (Point& point : result.Lines[i])
        {
            size_t step = 1;
            while (step + 1 < rows.size() && point.Y > rows[step][0]) step++;
            const float around = i < drawing->Letter ? pen.Y : signPen.Y;
            const float part = (point.Y - rows[step - 1][0]) / (rows[step][0] - rows[step - 1][0]), lower = rowOf(step - 1, around);
            point = {(ink.Left + ink.Right) / 2 + (point.X - (least.X + most.X) / 2) * scale.X, lower + (rowOf(step, around) - lower) * part};
            first = {std::min(first.X, point.X), std::min(first.Y, point.Y)}, last = {std::max(last.X, point.X), std::max(last.Y, point.Y)};
        }
        // A dot stays round where the game has little room above the letter.
        const float narrower = (last.Y - first.Y) / (last.X - first.X);
        if (drawing->Dots && i >= drawing->Letter && narrower < 1)
            for (Point& point : result.Lines[i]) point.X = (first.X + last.X) / 2 + (point.X - (first.X + last.X) / 2) * narrower;
    }
    return result;
}

}

// What a pack adds to the core's compositor: 3D at full color depth and redrawn letters.
#pragma once

#include <memory>
#include <vector>

#include "GlyphFinder.h"
#include "PlatformOGL.h"
#include "TexturePack.h"

namespace melonDS { class GLCompositor; }

namespace Twinleaf
{

class PackCompositor
{
public:
    /// The state that goes with a compositor, or null when it should draw as the core does.
    static PackCompositor* For(const melonDS::GLCompositor* owner);
    static void Drop(const melonDS::GLCompositor* owner);

    PackCompositor() = default;
    PackCompositor(const PackCompositor&) = delete;
    PackCompositor& operator=(const PackCompositor&) = delete;
    ~PackCompositor();

    /// Finds letters and points both screens at copies without them.
    void FindLetters(const melonDS::u32* screens[2], int scale);

    /// Selects the program that replaces the core's.
    void Use(int scale) const;

    /// Draws the redrawn letters over the finished picture. The LCDs start at this column.
    void DrawLetters(int scale, int left);

private:
    bool Prepare(std::shared_ptr<TexturePack> pack);
    void ClearFonts();

    struct Screen
    {
        std::vector<melonDS::u32> Original, Cleaned;
        std::vector<GlyphFinder::Letter> Letters;
    };

    std::shared_ptr<TexturePack> Pack;
    std::unique_ptr<GlyphFinder> Finder;
    std::vector<GLuint> Sheets;
    Screen Screens[2];

    enum : u8 { Untried, Ready, Broken } State = Untried;
    GLuint Program = 0, LetterProgram = 0;
    GLint ScaleLocation = -1, DetailLocation = -1;
    GLuint VertexArray = 0, VertexBuffer = 0;
};

}

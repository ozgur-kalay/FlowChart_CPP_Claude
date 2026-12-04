#pragma once

#include "math_types.hpp"
#include "text/rich_text.hpp"

#include <raylib.h>

#include <map>
#include <string>
#include <string_view>
#include <utility>

// Loads fonts at exactly the pixel size they are drawn at (sharp text at any zoom), per family and face
// (regular / bold / italic / bold italic). Family "" = the default (Segoe UI). A family that is not installed
// falls back to the default. A missing bold / italic file is faked (11c-3): bold drawn twice, italic slanted.
class FontCache
{
public:
    static FontCache& GetInstance();

    FontCache(const FontCache&) = delete;
    FontCache& operator=(const FontCache&) = delete;

    // Font atlas rendered at exactly `pixelSize` (clamped). Fake styles are not applied here.
    const Font& Get(int pixelSize, FontFace face = FontFace::Regular, const std::string& family = {});

    int  MeasureWidth(std::string_view text, int pixelSize, FontFace face = FontFace::Regular,
                      const std::string& family = {});
    void DrawLine(std::string_view text, const Vec2i& screenPos, int pixelSize, Color colour,
                  FontFace face = FontFace::Regular, const std::string& family = {});

    // True when the family is installed (or "" / the default). Unknown until the font scan is done.
    bool IsAvailable(const std::string& family) const;

    void UnloadAll(); // before the window closes

private:
    FontCache() = default;

    struct Resolved
    {
        std::string path; // "" = raylib's built-in font
        bool fakeBold = false;
        bool fakeItalic = false;
    };
    Resolved Resolve(const std::string& family, FontFace face);
    const Font& Load(const std::string& path, int pixelSize);

    std::map<std::pair<std::string, int>, Font> m_fonts;        // (file, pixel size)
    std::map<std::pair<std::string, int>, Resolved> m_resolved; // (family, face), once the scan is done
    int m_defaultState[4] = { 0, 0, 0, 0 };                     // default faces: 0 = not checked, 1 = ok, 2 = missing
};

// UI text in the app font (Segoe UI), with raylib's DrawText / MeasureText argument order (11d-4: every
// screen uses the app font, not raylib's built-in pixel font).
inline void UiText(std::string_view text, int x, int y, int size, Color colour)
{
    FontCache::GetInstance().DrawLine(text, { x, y }, size, colour);
}

inline int UiTextWidth(std::string_view text, int size)
{
    return FontCache::GetInstance().MeasureWidth(text, size);
}

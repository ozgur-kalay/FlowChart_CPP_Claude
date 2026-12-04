#include "text/font_cache.hpp"

#include "constants/text_constants.hpp"
#include "raylib_convert.hpp"
#include "text/font_registry.hpp"

#include <rlgl.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

using namespace TextConstants;

namespace
{
    int FakeBoldOffset(int pixelSize) { return std::max(1, pixelSize / kFakeBoldDivisor); }

    // Text slanted like italic (for fonts without an italic file): each glyph quad is sheared around the
    // baseline. Mirrors raylib's DrawTextCodepoint, with spacing 0 like the rest of the app.
    void DrawSlanted(const Font& font, std::string_view text, Vector2 pos, float size, Color colour)
    {
        if (font.texture.id == 0 || font.baseSize <= 0)
            return;
        const float scale = size / static_cast<float>(font.baseSize);
        const float skew = static_cast<float>(kFakeItalicSkewPercent) / 100.0f;
        const float baseline = pos.y + size * static_cast<float>(kBaselinePercent) / 100.0f;
        const float pad = static_cast<float>(font.glyphPadding);
        const float tw = static_cast<float>(font.texture.width), th = static_cast<float>(font.texture.height);
        float x = pos.x;
        for (const char ch : text)
        {
            const int cp = static_cast<unsigned char>(ch);
            const int i = GetGlyphIndex(font, cp);
            const Rectangle rec = font.recs[i];
            if (cp != ' ' && cp != '\t')
            {
                const Rectangle src{ rec.x - pad, rec.y - pad, rec.width + 2 * pad, rec.height + 2 * pad };
                const float dx = x + static_cast<float>(font.glyphs[i].offsetX) * scale - pad * scale;
                const float dy = pos.y + static_cast<float>(font.glyphs[i].offsetY) * scale - pad * scale;
                const float w = src.width * scale, h = src.height * scale;
                const float topShift = (baseline - dy) * skew, bottomShift = (baseline - (dy + h)) * skew;
                rlCheckRenderBatchLimit(4);
                rlSetTexture(font.texture.id);
                rlBegin(RL_QUADS);
                rlColor4ub(colour.r, colour.g, colour.b, colour.a);
                rlNormal3f(0.0f, 0.0f, 1.0f);
                rlTexCoord2f(src.x / tw, src.y / th);
                rlVertex2f(dx + topShift, dy);
                rlTexCoord2f(src.x / tw, (src.y + src.height) / th);
                rlVertex2f(dx + bottomShift, dy + h);
                rlTexCoord2f((src.x + src.width) / tw, (src.y + src.height) / th);
                rlVertex2f(dx + w + bottomShift, dy + h);
                rlTexCoord2f((src.x + src.width) / tw, src.y / th);
                rlVertex2f(dx + w + topShift, dy);
                rlEnd();
                rlSetTexture(0);
            }
            x += font.glyphs[i].advanceX == 0 ? rec.width * scale : static_cast<float>(font.glyphs[i].advanceX) * scale;
        }
    }
}

FontCache& FontCache::GetInstance()
{
    static FontCache instance;
    return instance;
}

bool FontCache::IsAvailable(const std::string& family) const
{
    if (family.empty() || family == kDefaultFontFamily)
        return true;
    return FontRegistry::GetInstance().Files(family).has_value();
}

FontCache::Resolved FontCache::Resolve(const std::string& family, FontFace face)
{
    const int f = static_cast<int>(face);
    const std::pair<std::string, int> key{ family, f };
    if (const auto it = m_resolved.find(key); it != m_resolved.end())
        return it->second;

    // The family's files; unknown / not installed: the default (Segoe UI) files.
    const FontRegistry& registry = FontRegistry::GetInstance();
    std::optional<std::array<std::string, 4>> files;
    if (!family.empty())
        files = registry.Files(family);
    const bool settled = family.empty() || registry.Ready(); // before the scan ends, don't remember fallbacks
    if (!files)
    {
        files.emplace();
        for (int i = 0; i < 4; ++i)
        {
            if (m_defaultState[i] == 0)
                m_defaultState[i] = FileExists(kDefaultFontFaces[i]) ? 1 : 2;
            if (m_defaultState[i] == 1)
                (*files)[static_cast<size_t>(i)] = kDefaultFontFaces[i];
        }
    }
    const auto& fl = *files;

    Resolved r;
    const bool wantBold = face == FontFace::Bold || face == FontFace::BoldItalic;
    const bool wantItalic = face == FontFace::Italic || face == FontFace::BoldItalic;
    if (!fl[static_cast<size_t>(f)].empty())
        r.path = fl[static_cast<size_t>(f)];
    else if (face == FontFace::BoldItalic && !fl[1].empty())
    {
        r.path = fl[1]; // real bold, slanted
        r.fakeItalic = true;
    }
    else if (face == FontFace::BoldItalic && !fl[2].empty())
    {
        r.path = fl[2]; // real italic, thickened
        r.fakeBold = true;
    }
    else
    {
        r.path = fl[0];
        r.fakeBold = wantBold;
        r.fakeItalic = wantItalic;
    }
    if (settled)
        m_resolved.emplace(key, r);
    return r;
}

const Font& FontCache::Load(const std::string& path, int pixelSize)
{
    pixelSize = std::clamp(pixelSize, 1, kMaxRenderPx);
    const std::pair<std::string, int> key{ path, pixelSize };
    if (const auto it = m_fonts.find(key); it != m_fonts.end())
        return it->second;
    Font font = GetFontDefault();
    if (!path.empty())
    {
        // nullptr codepoints = the 95 printable ASCII characters (English only, as agreed).
        Font loaded = LoadFontEx(path.c_str(), pixelSize, nullptr, 0);
        if (loaded.texture.id != 0 || loaded.glyphCount > 0)
        {
            font = loaded;
            SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
        }
    }
    return m_fonts.emplace(key, font).first->second;
}

const Font& FontCache::Get(int pixelSize, FontFace face, const std::string& family)
{
    return Load(Resolve(family, face).path, pixelSize);
}

int FontCache::MeasureWidth(std::string_view text, int pixelSize, FontFace face, const std::string& family)
{
    if (text.empty())
        return 0;
    const Resolved r = Resolve(family, face);
    const std::string s(text); // raylib needs a terminated string
    const Vector2 size = MeasureTextEx(Load(r.path, pixelSize), s.c_str(), static_cast<float>(pixelSize), 0.0f);
    return static_cast<int>(std::lround(size.x)) + (r.fakeBold ? FakeBoldOffset(pixelSize) : 0);
}

void FontCache::DrawLine(std::string_view text, const Vec2i& screenPos, int pixelSize, Color colour, FontFace face,
                         const std::string& family)
{
    if (text.empty())
        return;
    const Resolved r = Resolve(family, face);
    const Font& font = Load(r.path, pixelSize);
    const std::string s(text);
    const int passes = r.fakeBold ? 2 : 1;
    for (int pass = 0; pass < passes; ++pass)
    {
        const Vector2 at = ToVector2({ screenPos.x + pass * FakeBoldOffset(pixelSize), screenPos.y });
        if (r.fakeItalic)
            DrawSlanted(font, s, at, static_cast<float>(pixelSize), colour);
        else
            DrawTextEx(font, s.c_str(), at, static_cast<float>(pixelSize), 0.0f, colour);
    }
}

void FontCache::UnloadAll()
{
    for (auto& [key, font] : m_fonts)
        if (!key.first.empty() && font.texture.id != GetFontDefault().texture.id)
            UnloadFont(font);
    m_fonts.clear();
    m_resolved.clear();
}

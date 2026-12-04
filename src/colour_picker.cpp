#include "colour_picker.hpp"

#include "constants/colour_constants.hpp"
#include "constants/style_constants.hpp"
#include "raylib_convert.hpp"
#include "text/font_cache.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <vector>

using namespace StyleConstants;

namespace
{
    std::vector<Color>& Recent()
    {
        static std::vector<Color> recent;
        return recent;
    }

    bool Same(Color a, Color b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

    void DrawSwatch(const Recti& r, Color c, bool highlight)
    {
        DrawRectangle(r.x, r.y, r.width, r.height, c);
        DrawRectangleLinesEx(ToRectangle(r), 1.0f, highlight ? ColourConstants::kMenuAccentText : ColourConstants::kMenuBorder);
        if (highlight)
            DrawRectangleLinesEx(ToRectangle(r.Expanded(2)), 1.0f, ColourConstants::kMenuAccentText);
    }

    void Text(const std::string& s, int x, int y, Color c)
    {
        FontCache::GetInstance().DrawLine(s, { x, y }, kStyleFontSize, c);
    }

    void RgbToHsv(Color c, int& h, int& s, int& v)
    {
        const int r = c.r, g = c.g, b = c.b;
        const int mx = std::max({ r, g, b }), mn = std::min({ r, g, b }), d = mx - mn;
        v = mx * 100 / 255;
        s = mx == 0 ? 0 : d * 100 / mx;
        if (d == 0)
            h = 0;
        else if (mx == r)
            h = (60 * (g - b) / d + 360) % 360;
        else if (mx == g)
            h = 60 * (b - r) / d + 120;
        else
            h = 60 * (r - g) / d + 240;
    }
}

Color ColourFromHsv(int hue, int sat, int val)
{
    hue = ((hue % 360) + 360) % 360;
    sat = std::clamp(sat, 0, 100);
    val = std::clamp(val, 0, 100);
    const int v = val * 255 / 100;
    const int c = v * sat / 100;                          // chroma
    const int hp = hue % 120;                             // position inside a 120 degree pair
    const int x = c * (60 - std::abs(hp - 60)) / 60;      // second largest component
    const int m = v - c;
    int r = 0, g = 0, b = 0;
    switch (hue / 60)
    {
    case 0: r = c; g = x; break;
    case 1: r = x; g = c; break;
    case 2: g = c; b = x; break;
    case 3: g = x; b = c; break;
    case 4: r = x; b = c; break;
    default: r = c; b = x; break;
    }
    return { static_cast<unsigned char>(r + m), static_cast<unsigned char>(g + m), static_cast<unsigned char>(b + m), 255 };
}

std::string ColourToHex(Color c)
{
    char buf[8];
    std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", c.r, c.g, c.b);
    return buf;
}

std::optional<Color> ColourFromHex(const std::string& hex)
{
    std::string h = hex;
    if (!h.empty() && h[0] == '#')
        h.erase(0, 1);
    if (h.size() != 6)
        return std::nullopt;
    unsigned int value = 0;
    for (char ch : h)
    {
        value <<= 4;
        if (ch >= '0' && ch <= '9') value |= static_cast<unsigned>(ch - '0');
        else if (ch >= 'a' && ch <= 'f') value |= static_cast<unsigned>(ch - 'a' + 10);
        else if (ch >= 'A' && ch <= 'F') value |= static_cast<unsigned>(ch - 'A' + 10);
        else return std::nullopt;
    }
    return Color{ static_cast<unsigned char>(value >> 16), static_cast<unsigned char>((value >> 8) & 0xFF),
                  static_cast<unsigned char>(value & 0xFF), 255 };
}

void ColourPicker::AddRecent(Color c)
{
    auto& recent = Recent();
    recent.erase(std::remove_if(recent.begin(), recent.end(), [&](Color o) { return Same(o, c); }), recent.end());
    recent.insert(recent.begin(), c);
    if (static_cast<int>(recent.size()) > kRecentColours)
        recent.resize(static_cast<size_t>(kRecentColours));
}

std::vector<Color> ColourPicker::RecentColours()
{
    return Recent();
}

void ColourPicker::SetRecentColours(std::vector<Color> colours)
{
    if (static_cast<int>(colours.size()) > kRecentColours)
        colours.resize(static_cast<size_t>(kRecentColours));
    Recent() = std::move(colours);
}

void ColourPicker::SetFromColour(Color c)
{
    RgbToHsv(c, m_hue, m_sat, m_val);
    m_hex = ColourToHex(c);
}

Color ColourPicker::Current() const
{
    return ColourFromHsv(m_hue, m_sat, m_val);
}

void ColourPicker::Open(const Vec2i& topLeft, std::optional<Color> current)
{
    m_open = true;
    m_custom = false;
    m_at = topLeft;
    m_dragSquare = m_dragHue = m_hexFocus = false;
    SetFromColour(current.value_or(Color{ 255, 255, 255, 255 }));
}

ColourPicker::Layout ColourPicker::ComputeLayout() const
{
    Layout l;
    const int rowW = 8 * kPickerSwatch + 7 * kPickerGap;
    const int rows = static_cast<int>((kPalette.size() + 7) / 8);
    int y = m_at.y + kPickerPad;
    const int x = m_at.x + kPickerPad;
    l.palette = { x, y, rowW, rows * kPickerSwatch + (rows - 1) * kPickerGap };
    y = l.palette.Bottom() + kPickerGap + kStyleFontSize + kPickerGap; // "Recent" caption
    l.recent = { x, y, rowW, kPickerSwatch };
    y = l.recent.Bottom() + kPickerPad;
    l.customButton = { x + rowW - 80, y, 80, kStyleControlH };
    y = l.customButton.Bottom();
    int width = rowW;
    if (m_custom)
    {
        y += kPickerPad;
        l.square = { x, y, kPickerSquare, kPickerSquare };
        l.hue = { l.square.Right() + kPickerGap * 2, y, kPickerHueWidth, kPickerSquare };
        width = std::max(width, l.hue.Right() - x);
        y = l.square.Bottom() + kPickerPad;
        l.preview = { x, y, kStyleControlH, kStyleControlH };
        l.hex = { l.preview.Right() + kPickerGap, y, 90, kStyleControlH };
        l.apply = { x + width - 70, y, 70, kStyleControlH };
        y = l.apply.Bottom();
    }
    Recti box{ m_at.x, m_at.y, width + 2 * kPickerPad, y + kPickerPad - m_at.y };
    // Keep on screen.
    const int dx = std::min(0, GetScreenWidth() - box.Right());
    const int dy = std::min(0, GetScreenHeight() - box.Bottom());
    if (dx != 0 || dy != 0)
        for (Recti* r : { &l.palette, &l.recent, &l.customButton, &l.square, &l.hue, &l.preview, &l.hex, &l.apply, &box })
        {
            r->x += dx;
            r->y += dy;
        }
    l.box = box;
    return l;
}

std::optional<Color> ColourPicker::Update()
{
    if (!m_open)
        return std::nullopt;
    const Layout l = ComputeLayout();
    m_bounds = l.box;
    const Vec2i mouse = MouseScreenPosition();

    if (IsKeyPressed(KEY_ESCAPE))
    {
        Close();
        return std::nullopt;
    }
    if ((IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) && !l.box.Contains(mouse))
    {
        Close();
        return std::nullopt;
    }

    const auto pick = [&](Color c) -> std::optional<Color> {
        AddRecent(c);
        Close();
        return c;
    };
    const auto cell = [&](const Recti& area, int index) {
        return Recti{ area.x + (index % 8) * (kPickerSwatch + kPickerGap), area.y + (index / 8) * (kPickerSwatch + kPickerGap),
                      kPickerSwatch, kPickerSwatch };
    };

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        m_hexFocus = m_custom && l.hex.Contains(mouse);
        for (int i = 0; i < static_cast<int>(kPalette.size()); ++i)
            if (cell(l.palette, i).Contains(mouse))
                return pick(kPalette[static_cast<size_t>(i)]);
        const auto& recent = Recent();
        for (int i = 0; i < static_cast<int>(recent.size()); ++i)
            if (cell(l.recent, i).Contains(mouse))
                return pick(recent[static_cast<size_t>(i)]);
        if (l.customButton.Contains(mouse))
        {
            m_custom = !m_custom;
            return std::nullopt;
        }
        if (m_custom && l.square.Contains(mouse))
            m_dragSquare = true;
        if (m_custom && l.hue.Contains(mouse))
            m_dragHue = true;
        if (m_custom && l.apply.Contains(mouse))
        {
            if (const auto typed = ColourFromHex(m_hex))
                return pick(*typed);
            return pick(Current());
        }
    }
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT))
        m_dragSquare = m_dragHue = false;
    if (m_dragSquare)
    {
        m_sat = std::clamp((mouse.x - l.square.x) * 100 / std::max(1, l.square.width - 1), 0, 100);
        m_val = std::clamp(100 - (mouse.y - l.square.y) * 100 / std::max(1, l.square.height - 1), 0, 100);
        m_hex = ColourToHex(Current());
    }
    if (m_dragHue)
    {
        m_hue = std::clamp((mouse.y - l.hue.y) * 359 / std::max(1, l.hue.height - 1), 0, 359);
        m_hex = ColourToHex(Current());
    }

    // Hex typing (custom panel): 0-9 a-f, Backspace, Enter = apply.
    if (m_custom && m_hexFocus)
    {
        for (int c = GetCharPressed(); c > 0; c = GetCharPressed())
            if (m_hex.size() < 7 && (std::isxdigit(c) || (c == '#' && m_hex.empty())))
                m_hex.push_back(static_cast<char>(std::toupper(c)));
        if (IsKeyPressed(KEY_BACKSPACE) && !m_hex.empty())
            m_hex.pop_back();
        if (const auto typed = ColourFromHex(m_hex))
            RgbToHsv(*typed, m_hue, m_sat, m_val);
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))
            if (const auto typed = ColourFromHex(m_hex))
                return pick(*typed);
    }
    return std::nullopt;
}

void ColourPicker::Draw() const
{
    if (!m_open)
        return;
    const Layout l = ComputeLayout();
    DrawRectangle(l.box.x, l.box.y, l.box.width, l.box.height, ColourConstants::kMenuBackground);
    DrawRectangleLinesEx(ToRectangle(l.box), 1.0f, ColourConstants::kMenuBorder);

    const Color current = Current();
    const auto cell = [&](const Recti& area, int index) {
        return Recti{ area.x + (index % 8) * (kPickerSwatch + kPickerGap), area.y + (index / 8) * (kPickerSwatch + kPickerGap),
                      kPickerSwatch, kPickerSwatch };
    };
    for (int i = 0; i < static_cast<int>(kPalette.size()); ++i)
        DrawSwatch(cell(l.palette, i), kPalette[static_cast<size_t>(i)], Same(kPalette[static_cast<size_t>(i)], current));
    Text("Recent", l.recent.x, l.recent.y - kPickerGap - kStyleFontSize, ColourConstants::kMenuShortcutText);
    const auto& recent = Recent();
    for (int i = 0; i < static_cast<int>(recent.size()); ++i)
        DrawSwatch(cell(l.recent, i), recent[static_cast<size_t>(i)], false);
    if (recent.empty())
        Text("none yet", l.recent.x, l.recent.y + 2, ColourConstants::kMenuDisabledText);

    const auto button = [&](const Recti& r, const char* label, bool on) {
        DrawRectangle(r.x, r.y, r.width, r.height, on ? ColourConstants::kMenuAccentFill : ColourConstants::kMenuBackground);
        DrawRectangleLinesEx(ToRectangle(r), 1.0f, ColourConstants::kMenuBorder);
        const int w = FontCache::GetInstance().MeasureWidth(label, kStyleFontSize);
        Text(label, r.x + (r.width - w) / 2, r.y + (r.height - kStyleFontSize) / 2 - 1,
             on ? ColourConstants::kMenuAccentText : ColourConstants::kMenuText);
    };
    button(l.customButton, "Custom...", m_custom);

    if (!m_custom)
        return;
    // Saturation (left -> right) / value (top -> bottom) square for the current hue.
    const Color pure = ColourFromHsv(m_hue, 100, 100);
    DrawRectangleGradientH(l.square.x, l.square.y, l.square.width, l.square.height, Color{ 255, 255, 255, 255 }, pure);
    DrawRectangleGradientV(l.square.x, l.square.y, l.square.width, l.square.height, Color{ 0, 0, 0, 0 }, Color{ 0, 0, 0, 255 });
    DrawRectangleLinesEx(ToRectangle(l.square), 1.0f, ColourConstants::kMenuBorder);
    const Vec2i dot{ l.square.x + m_sat * (l.square.width - 1) / 100, l.square.y + (100 - m_val) * (l.square.height - 1) / 100 };
    DrawRectangleLines(dot.x - 4, dot.y - 4, 9, 9, Color{ 255, 255, 255, 255 });
    DrawRectangleLines(dot.x - 5, dot.y - 5, 11, 11, Color{ 0, 0, 0, 255 });
    // Hue bar (6 gradient bands).
    for (int i = 0; i < 6; ++i)
    {
        const int y0 = l.hue.y + i * l.hue.height / 6, y1 = l.hue.y + (i + 1) * l.hue.height / 6;
        DrawRectangleGradientV(l.hue.x, y0, l.hue.width, y1 - y0, ColourFromHsv(i * 60, 100, 100),
                               ColourFromHsv((i + 1) * 60 % 360 == 0 ? 359 : (i + 1) * 60, 100, 100));
    }
    DrawRectangleLinesEx(ToRectangle(l.hue), 1.0f, ColourConstants::kMenuBorder);
    const int hy = l.hue.y + m_hue * (l.hue.height - 1) / 359;
    DrawRectangle(l.hue.x - 2, hy - 1, l.hue.width + 4, 3, Color{ 0, 0, 0, 255 });

    DrawSwatch(l.preview, current, false);
    DrawRectangle(l.hex.x, l.hex.y, l.hex.width, l.hex.height, ColourConstants::kMenuBackground);
    DrawRectangleLinesEx(ToRectangle(l.hex), 1.0f, m_hexFocus ? ColourConstants::kMenuAccentText : ColourConstants::kMenuBorder);
    Text(m_hex, l.hex.x + 6, l.hex.y + (l.hex.height - kStyleFontSize) / 2 - 1, ColourConstants::kMenuText);
    button(l.apply, "Apply", false);
}

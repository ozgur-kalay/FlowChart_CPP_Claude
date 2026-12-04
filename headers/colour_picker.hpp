#pragma once

#include "math_types.hpp"

#include <raylib.h>

#include <optional>
#include <string>
#include <vector>

// Colour picker popup (11b): preset palette, recent colours (this session), and Custom (saturation/value
// square + hue bar + hex). Picking closes it and returns the colour. Esc / a press outside closes it.
// Colours are RGBA; the picker always gives alpha 255 for now (opacity can be added later).
class ColourPicker
{
public:
    void Open(const Vec2i& topLeft, std::optional<Color> current);
    void Close() { m_open = false; }
    bool IsOpen() const { return m_open; }
    bool Contains(const Vec2i& p) const { return m_open && m_bounds.Contains(p); }

    std::optional<Color> Update();
    void Draw() const;

    static void AddRecent(Color c);
    static std::vector<Color> RecentColours();          // newest first (saved in the app settings)
    static void SetRecentColours(std::vector<Color> colours);

private:
    struct Layout
    {
        Recti box, palette, recent, customButton, square, hue, preview, hex, apply;
    };
    Layout ComputeLayout() const;
    Color Current() const;
    void SetFromColour(Color c);

    bool m_open = false;
    bool m_custom = false;
    Vec2i m_at{};
    Recti m_bounds{};
    int m_hue = 0, m_sat = 0, m_val = 100; // 0..359, 0..100, 0..100
    bool m_dragSquare = false, m_dragHue = false;
    bool m_hexFocus = false;
    std::string m_hex;
};

// Integer HSV -> RGB (alpha 255).
Color ColourFromHsv(int hue, int sat, int val);
std::string ColourToHex(Color c);
std::optional<Color> ColourFromHex(const std::string& hex); // "#RRGGBB" or "RRGGBB"

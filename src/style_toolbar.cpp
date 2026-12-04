#include "style_toolbar.hpp"

#include "constants/colour_constants.hpp"
#include "constants/style_constants.hpp"
#include "raylib_convert.hpp"
#include "constants/text_constants.hpp"
#include "text/font_cache.hpp"
#include "text/font_registry.hpp"

#include <raylib.h>

#include <string>

using namespace StyleConstants;
using Prop = NodeEditor::StyleProp;

namespace
{
    int TextW(const std::string& s) { return FontCache::GetInstance().MeasureWidth(s, kStyleFontSize); }

    void Label(const std::string& s, int x, const Recti& row, Color c)
    {
        FontCache::GetInstance().DrawLine(s, { x, row.y + (row.height - kStyleFontSize) / 2 - 1 }, kStyleFontSize, c);
    }

    std::optional<Color> ColourOf(const NodeEditor::StyleState& st, Prop p)
    {
        switch (p)
        {
        case Prop::Fill: return st.fill;
        case Prop::Outline: return st.outline;
        case Prop::Header: return st.header;
        case Prop::TextColour: return st.textColour;
        case Prop::LineColour: return st.lineColour;
        default: return std::nullopt;
        }
    }

    std::optional<int> ValueOf(const NodeEditor::StyleState& st, Prop p)
    {
        switch (p)
        {
        case Prop::OutlineWidth: return st.outlineWidth;
        case Prop::TextSize: return st.textSize;
        case Prop::Thickness: return st.thickness;
        case Prop::SeparatorWidth: return st.separatorWidth;
        case Prop::HAlign: return st.hAlign;
        case Prop::VAlign: return st.vAlign;
        default: return std::nullopt;
        }
    }

    std::optional<bool> FlagOf(const NodeEditor::StyleState& st, Prop p)
    {
        switch (p)
        {
        case Prop::Bold: return st.bold;
        case Prop::Italic: return st.italic;
        case Prop::Underline: return st.underline;
        case Prop::Strike: return st.strike;
        default: return std::nullopt;
        }
    }

    std::string ValueText(Prop p, std::optional<int> v)
    {
        if (!v)
            return "-";
        return std::to_string(*v) + (p == Prop::TextSize ? "" : " px");
    }

    bool IsAlign(Prop p) { return p == Prop::HAlign || p == Prop::VAlign; }

    // Alignment icons (drawn, no font): text lines in a box.
    void DrawAlignIcon(Prop p, int value, int cx, int cy, Color c)
    {
        constexpr int w = kStyleAlignIconSize, half = w / 2;
        const int x0 = cx - half, y0 = cy - half;
        if (p == Prop::HAlign)
        {
            const int widths[4] = { w, w * 6 / 10, w, w * 6 / 10 };
            for (int i = 0; i < 4; ++i)
            {
                int lw = widths[i];
                if (value == static_cast<int>(HAlign::Justify))
                    lw = i == 3 ? w * 6 / 10 : w; // justified: full lines, last line short (left)
                const int lx = value == static_cast<int>(HAlign::Right)    ? x0 + w - lw
                               : value == static_cast<int>(HAlign::Centre) ? cx - lw / 2
                                                                           : x0;
                DrawRectangle(lx, y0 + 1 + i * (w - 2) / 3, lw, 2, c);
            }
            return;
        }
        // Vertical: a frame with two text lines at the top / middle / bottom.
        DrawRectangleLines(x0, y0, w, w + 1, c);
        const int blockH = 5;
        const int by = value == static_cast<int>(VAlign::Top)      ? y0 + 2
                       : value == static_cast<int>(VAlign::Bottom) ? y0 + w - 1 - blockH
                                                                   : cy - blockH / 2;
        DrawRectangle(x0 + 3, by, w - 6, 2, c);
        DrawRectangle(x0 + 3, by + 3, (w - 6) * 6 / 10, 2, c);
    }

    // Striped swatch = mixed values.
    void DrawMixed(const Recti& r)
    {
        DrawRectangle(r.x, r.y, r.width, r.height, ColourConstants::kMenuBackground);
        for (int i = -r.height; i < r.width; i += 4)
            DrawLine(std::max(r.x, r.x + i), r.y + std::max(0, -i), std::min(r.Right(), r.x + i + r.height),
                     r.y + std::min(r.height, r.width - i), ColourConstants::kMenuBorder);
    }
}

Recti StyleToolbar::BoundsFor(int screenWidth, int top)
{
    return { 0, top, screenWidth, kStyleBarHeight };
}

std::vector<StyleToolbar::Control> StyleToolbar::Layout(const Recti& bounds, const NodeEditor::StyleState& st) const
{
    struct Spec { Kind kind; Prop prop; const char* label; bool enabled; bool visible; };
    const Spec specs[] = {
        { Kind::Colour, Prop::Fill, "Fill", st.shapes, true },
        { Kind::Colour, Prop::Outline, "Outline", st.shapes, true },
        { Kind::Dropdown, Prop::OutlineWidth, "", st.shapes, true },
        { Kind::Colour, Prop::Header, "Header", st.groups, st.groups },
        { Kind::Dropdown, Prop::SeparatorWidth, "", st.groups, st.groups }, // header/body line
        { Kind::Separator, Prop::Fill, "", true, true },
        { Kind::Colour, Prop::TextColour, "Text", st.text, true },
        { Kind::Font, Prop::Font, "", st.text, true },
        { Kind::Dropdown, Prop::TextSize, "", st.text, true },
        { Kind::Toggle, Prop::Bold, "B", st.text, true },
        { Kind::Toggle, Prop::Italic, "I", st.text, true },
        { Kind::Toggle, Prop::Underline, "U", st.text, true },
        { Kind::Toggle, Prop::Strike, "S", st.text, true },
        { Kind::Dropdown, Prop::HAlign, "", st.text, true },
        { Kind::Dropdown, Prop::VAlign, "", st.vAlignAllowed, true },
        { Kind::Separator, Prop::Fill, "", true, true },
        { Kind::Colour, Prop::LineColour, "Line", st.lines, true },
        { Kind::Dropdown, Prop::Thickness, "", st.lines, true },
        { Kind::Separator, Prop::Fill, "", true, true },
        { Kind::Lock, Prop::Fill, "Lock", true, true },
    };
    std::vector<Control> out;
    int x = bounds.x + kStylePadX;
    const int y = bounds.y + (bounds.height - kStyleControlH) / 2;
    for (const Spec& s : specs)
    {
        if (!s.visible)
            continue;
        int w = 0;
        switch (s.kind)
        {
        case Kind::Colour: w = kStyleControlPadX * 2 + TextW(s.label) + kStyleGap + kStyleSwatch; break;
        case Kind::Dropdown:
            w = IsAlign(s.prop) ? kStyleControlPadX * 2 + kStyleAlignIconSize + 12 : kStyleControlPadX * 2 + TextW("00 px") + 10;
            break;
        case Kind::Lock: w = kStyleControlPadX * 2 + TextW("Unlock"); break;
        case Kind::Toggle: w = kStyleControlH; break; // square
        case Kind::Font: w = kStyleFontBoxWidth; break;
        case Kind::Separator: w = 1 + 2 * kStyleGroupGap - 2 * kStyleGap; break;
        }
        out.push_back({ s.kind, s.prop, s.label, { x, y, w, kStyleControlH }, s.enabled });
        x += w + kStyleGap;
    }
    return out;
}

void StyleToolbar::ClosePopups()
{
    m_fontPicker.Close();
    m_picker.Close();
    m_dropdown.Close();
}

std::optional<StyleToolbar::Request> StyleToolbar::Update(const Recti& bounds, const NodeEditor::StyleState& st,
                                                          LockState lock, bool inputEnabled)
{
    // Open popups take all input.
    if (m_picker.IsOpen())
    {
        if (const auto colour = m_picker.Update())
            return Request{ false, m_openProp, *colour, 0, {} };
        return std::nullopt;
    }
    if (m_fontPicker.IsOpen())
    {
        if (auto family = m_fontPicker.Update())
        {
            Request r{ false, Prop::Font, {}, 0, {} };
            r.font = std::move(*family);
            return r;
        }
        return std::nullopt;
    }
    if (m_dropdown.IsOpen())
    {
        bool outside = false;
        if (const int action = m_dropdown.Update(outside); action > 0)
            return Request{ false, m_openProp, {}, IsAlign(m_openProp) ? action - 1 : action, {} }; // align: enum + 1
        return std::nullopt;
    }

    if (!inputEnabled || !IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        return std::nullopt;
    const Vec2i mouse = MouseScreenPosition();
    for (const Control& c : Layout(bounds, st))
    {
        if (!c.rect.Contains(mouse) || c.kind == Kind::Separator)
            continue;
        if (c.kind == Kind::Lock)
            return lock.enabled ? std::optional<Request>(Request{ true, Prop::Fill, {}, 0, {} }) : std::nullopt;
        if (!c.enabled)
            return std::nullopt;
        if (c.kind == Kind::Toggle) // on unless every selected character already has it
            return Request{ false, c.prop, {}, FlagOf(st, c.prop) == true ? 0 : 1, {} };
        m_openProp = c.prop;
        const Vec2i below{ c.rect.x, bounds.Bottom() };
        if (c.kind == Kind::Font)
            m_fontPicker.Open(below, st.font);
        else if (c.kind == Kind::Colour)
            m_picker.Open(below, ColourOf(st, c.prop));
        else
        {
            const std::optional<int> current = ValueOf(st, c.prop);
            std::vector<MenuItem> items;
            const auto add = [&](int v) {
                MenuItem item;
                item.label = ValueText(c.prop, v);
                item.action = v; // the value itself (all > 0)
                item.checked = current && *current == v;
                items.push_back(item);
            };
            if (IsAlign(c.prop))
            {
                const char* const hNames[] = { "Left", "Centre", "Right", "Justify" };
                const char* const hKeys[] = { "Ctrl+Shift+W", "Ctrl+Shift+E", "Ctrl+Shift+R", "Ctrl+Shift+T" };
                const char* const vNames[] = { "Top", "Middle", "Bottom" };
                const int count = c.prop == Prop::HAlign ? 4 : 3;
                for (int v = 0; v < count; ++v)
                {
                    MenuItem item;
                    item.label = c.prop == Prop::HAlign ? hNames[v] : vNames[v];
                    if (c.prop == Prop::HAlign)
                        item.shortcut = hKeys[v];
                    item.action = v + 1; // actions must be > 0
                    const Prop prop = c.prop;
                    item.icon = [prop, v](int cx, int cy, Color colour) { DrawAlignIcon(prop, v, cx, cy, colour); };
                    item.checked = current && *current == v;
                    items.push_back(item);
                }
            }
            else if (c.prop == Prop::TextSize)
                for (int v : kTextSizeChoices)
                    add(v);
            else
                for (int v : kWidthChoices)
                    add(v);
            m_dropdown.Open(below, std::move(items));
        }
        return std::nullopt;
    }
    return std::nullopt;
}

void StyleToolbar::Draw(const Recti& bounds, const NodeEditor::StyleState& st, LockState lock) const
{
    DrawRectangle(bounds.x, bounds.y, bounds.width, bounds.height, ColourConstants::kMenuBarBackground);
    DrawRectangle(bounds.x, bounds.Bottom() - 1, bounds.width, 1, ColourConstants::kMenuBarBottomLine);

    const Vec2i mouse = MouseScreenPosition();
    for (const Control& c : Layout(bounds, st))
    {
        const Recti& r = c.rect;
        if (c.kind == Kind::Separator)
        {
            DrawRectangle(r.x + r.width / 2, r.y + 3, 1, r.height - 6, ColourConstants::kMenuBorder);
            continue;
        }
        const bool enabled = c.kind == Kind::Lock ? lock.enabled : c.enabled;
        const bool open = IsPopupOpen() && c.prop == m_openProp && c.kind != Kind::Lock;
        const bool active = (c.kind == Kind::Lock && lock.enabled && lock.locked) ||
                            (c.kind == Kind::Toggle && enabled && FlagOf(st, c.prop) == true);
        if (open || active)
            DrawRectangle(r.x, r.y, r.width, r.height, ColourConstants::kMenuAccentFill);
        else if (enabled && r.Contains(mouse) && !IsPopupOpen())
            DrawRectangle(r.x, r.y, r.width, r.height, ColourConstants::kMenuSeparator);
        const Color text = !enabled ? ColourConstants::kMenuDisabledText
                           : (open || active) ? ColourConstants::kMenuAccentText
                                              : ColourConstants::kMenuText;
        const int x = r.x + kStyleControlPadX;
        switch (c.kind)
        {
        case Kind::Colour:
        {
            Label(c.label, x, r, text);
            const Recti sw{ r.Right() - kStyleControlPadX - kStyleSwatch, r.y + (r.height - kStyleSwatch) / 2,
                            kStyleSwatch, kStyleSwatch };
            const std::optional<Color> colour = ColourOf(st, c.prop);
            if (!enabled)
                DrawRectangle(sw.x, sw.y, sw.width, sw.height, ColourConstants::kMenuSeparator);
            else if (colour)
                DrawRectangle(sw.x, sw.y, sw.width, sw.height, *colour);
            else
                DrawMixed(sw);
            DrawRectangleLinesEx(ToRectangle(sw), 1.0f, enabled ? ColourConstants::kMenuShortcutText : ColourConstants::kMenuBorder);
            break;
        }
        case Kind::Dropdown:
        {
            DrawRectangleLinesEx(ToRectangle(r), 1.0f, ColourConstants::kMenuBorder);
            if (IsAlign(c.prop)) // icon of the current alignment (mixed / disabled: the default look, greyed)
            {
                const std::optional<int> v = ValueOf(st, c.prop);
                const int def = c.prop == Prop::HAlign ? static_cast<int>(HAlign::Centre) : static_cast<int>(VAlign::Middle);
                DrawAlignIcon(c.prop, enabled && v ? *v : def, x + kStyleAlignIconSize / 2, r.y + r.height / 2,
                              enabled && v ? text : ColourConstants::kMenuDisabledText);
            }
            else
                Label(enabled ? ValueText(c.prop, ValueOf(st, c.prop)) : std::string("-"), x, r, text);
            const int ax = r.Right() - 9, ay = r.y + r.height / 2;
            DrawTriangle(ToVector2({ ax - 3, ay - 2 }), ToVector2({ ax, ay + 2 }), ToVector2({ ax + 3, ay - 2 }), text);
            break;
        }
        case Kind::Lock:
            Label(lock.enabled && lock.locked ? "Unlock" : "Lock", x, r, text);
            break;
        case Kind::Font:
        {
            // The family name ("-" when mixed); a font that is not installed is shown greyed.
            DrawRectangleLinesEx(ToRectangle(r), 1.0f, ColourConstants::kMenuBorder);
            std::string name = "-";
            Color colour = text;
            if (enabled && st.font)
            {
                name = st.font->empty() ? std::string(TextConstants::kDefaultFontFamily) : *st.font;
                if (FontRegistry::GetInstance().Ready() && !FontCache::GetInstance().IsAvailable(*st.font))
                    colour = ColourConstants::kMenuDisabledText;
            }
            const int maxW = r.width - 2 * kStyleControlPadX - 12;
            FontCache& fonts = FontCache::GetInstance();
            if (fonts.MeasureWidth(name, kStyleFontSize) > maxW)
            {
                while (!name.empty() && fonts.MeasureWidth(name + "...", kStyleFontSize) > maxW)
                    name.pop_back();
                name += "...";
            }
            Label(name, x, r, colour);
            const int ax = r.Right() - 9, ay = r.y + r.height / 2;
            DrawTriangle(ToVector2({ ax - 3, ay - 2 }), ToVector2({ ax, ay + 2 }), ToVector2({ ax + 3, ay - 2 }), text);
            break;
        }
        case Kind::Toggle:
        {
            // The letter drawn in its own style: bold B, italic I, underlined U, struck-through S.
            const FontFace face = c.prop == Prop::Bold ? FontFace::Bold : c.prop == Prop::Italic ? FontFace::Italic
                                                                                                 : FontFace::Regular;
            const int size = kStyleFontSize + 2;
            const int w = FontCache::GetInstance().MeasureWidth(c.label, size, face);
            const int lx = r.x + (r.width - w) / 2, ly = r.y + (r.height - size) / 2 - 1;
            FontCache::GetInstance().DrawLine(c.label, { lx, ly }, size, text, face);
            if (c.prop == Prop::Underline)
                DrawRectangle(lx, ly + size, w, 1, text);
            if (c.prop == Prop::Strike)
                DrawRectangle(lx - 1, ly + size * 55 / 100, w + 2, 1, text);
            break;
        }
        case Kind::Separator:
            break;
        }
    }
    m_picker.Draw();
    m_dropdown.Draw();
    m_fontPicker.Draw();
}

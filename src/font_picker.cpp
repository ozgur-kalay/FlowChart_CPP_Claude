#include "font_picker.hpp"

#include "constants/colour_constants.hpp"
#include "constants/style_constants.hpp"
#include "constants/text_constants.hpp"
#include "raylib_convert.hpp"
#include "text/font_cache.hpp"
#include "text/font_registry.hpp"

#include <raylib.h>

#include <algorithm>
#include <cctype>

using namespace StyleConstants;

namespace
{
    std::string Lower(std::string s)
    {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }

    int RowHeight(int kind) // Row::Kind as int: Font, Separator, Heading, Message
    {
        return kind == 1 ? kFontPickerSeparatorH : kFontPickerRowH;
    }

    std::string Shorten(const std::string& s, int maxWidth, int size, FontFace face, const std::string& family)
    {
        FontCache& fonts = FontCache::GetInstance();
        if (fonts.MeasureWidth(s, size, face, family) <= maxWidth)
            return s;
        std::string out = s;
        while (!out.empty() && fonts.MeasureWidth(out + "...", size, face, family) > maxWidth)
            out.pop_back();
        return out + "...";
    }
}

Recti FontPicker::SearchRect() const
{
    return { m_bounds.x + kFontPickerPad, m_bounds.y + kFontPickerPad, m_bounds.width - 2 * kFontPickerPad,
             kFontPickerSearchH };
}

Recti FontPicker::ListRect() const
{
    const Recti s = SearchRect();
    const int top = s.Bottom() + kFontPickerPad;
    return { m_bounds.x + 1, top, m_bounds.width - 2, m_bounds.Bottom() - 1 - top };
}

void FontPicker::Open(const Vec2i& topLeft, const std::optional<std::string>& current)
{
    m_open = true;
    m_current = current.value_or("");
    if (m_current.empty())
        m_current = TextConstants::kDefaultFontFamily;
    m_filter.clear();
    m_frame = 0;
    m_dragThumb = false;
    const int height = kFontPickerPad * 3 + kFontPickerSearchH + kFontPickerVisibleRows * kFontPickerRowH + 2;
    Vec2i at = topLeft;
    at.x = std::clamp(at.x, 0, std::max(0, GetScreenWidth() - kFontPickerWidth));
    m_bounds = { at.x, at.y, kFontPickerWidth, height };
    Rebuild();
    // Start with the current font in view (and highlighted).
    m_hover = -1;
    for (int i = 0; i < static_cast<int>(m_rows.size()); ++i)
        if (m_rows[static_cast<size_t>(i)].kind == Row::Kind::Font && Lower(m_rows[static_cast<size_t>(i)].name) == Lower(m_current))
            m_hover = i;
    m_scroll = 0;
    if (m_hover >= 0)
        m_scroll = std::max(0, RowTop(m_hover) - ListRect().height / 2);
    ScrollTo(std::max(m_hover, 0));
}

void FontPicker::Rebuild()
{
    m_rows.clear();
    const FontRegistry& registry = FontRegistry::GetInstance();
    m_builtReady = registry.Ready();
    if (!m_builtReady)
    {
        m_rows.push_back({ Row::Kind::Message, "Loading fonts..." });
        return;
    }
    const std::string filter = Lower(m_filter);
    bool importedStarted = false;
    for (const FontFamily& f : registry.Families())
    {
        if (!filter.empty() && Lower(f.name).find(filter) == std::string::npos)
            continue;
        if (f.imported && !importedStarted)
        {
            importedStarted = true;
            if (!m_rows.empty())
                m_rows.push_back({ Row::Kind::Separator, "" });
            m_rows.push_back({ Row::Kind::Heading, "Imported fonts" });
        }
        m_rows.push_back({ Row::Kind::Font, f.name, f.symbol });
    }
    if (m_rows.empty())
        m_rows.push_back({ Row::Kind::Message, "No fonts match" });
}

int FontPicker::RowTop(int index) const
{
    int y = 0;
    for (int i = 0; i < index && i < static_cast<int>(m_rows.size()); ++i)
        y += RowHeight(static_cast<int>(m_rows[static_cast<size_t>(i)].kind));
    return y;
}

int FontPicker::RowsHeight() const
{
    return RowTop(static_cast<int>(m_rows.size()));
}

int FontPicker::IndexAt(int listY) const
{
    int y = -m_scroll;
    for (int i = 0; i < static_cast<int>(m_rows.size()); ++i)
    {
        const int h = RowHeight(static_cast<int>(m_rows[static_cast<size_t>(i)].kind));
        if (listY >= y && listY < y + h)
            return i;
        y += h;
    }
    return -1;
}

void FontPicker::ScrollTo(int index)
{
    const int listH = ListRect().height;
    const int maxScroll = std::max(0, RowsHeight() - listH);
    if (index >= 0 && index < static_cast<int>(m_rows.size()))
    {
        const int top = RowTop(index), bottom = top + RowHeight(static_cast<int>(m_rows[static_cast<size_t>(index)].kind));
        if (top < m_scroll)
            m_scroll = top;
        if (bottom > m_scroll + listH)
            m_scroll = bottom - listH;
    }
    m_scroll = std::clamp(m_scroll, 0, maxScroll);
}

int FontPicker::NextFont(int from, int step) const
{
    for (int i = from + step; i >= 0 && i < static_cast<int>(m_rows.size()); i += step)
        if (m_rows[static_cast<size_t>(i)].kind == Row::Kind::Font)
            return i;
    return from;
}

std::optional<std::string> FontPicker::Update()
{
    if (!m_open)
        return std::nullopt;
    ++m_frame;
    if (!m_builtReady && FontRegistry::GetInstance().Ready())
        Rebuild(); // the scan finished while open

    // ---- Search box: typing filters ----
    bool filterChanged = false;
    for (int c = GetCharPressed(); c > 0; c = GetCharPressed())
        if (c >= 32 && c <= 126 && static_cast<int>(m_filter.size()) < kFontPickerMaxFilter)
        {
            m_filter.push_back(static_cast<char>(c));
            filterChanged = true;
        }
    if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !m_filter.empty())
    {
        m_filter.pop_back();
        filterChanged = true;
    }
    if (filterChanged)
    {
        m_frame = 0;
        Rebuild();
        m_scroll = 0;
        m_hover = NextFont(-1, 1);
        if (m_hover >= 0 && m_rows[static_cast<size_t>(m_hover)].kind != Row::Kind::Font)
            m_hover = -1;
    }

    // ---- Keyboard ----
    if (IsKeyPressed(KEY_ESCAPE))
    {
        m_open = false;
        return std::nullopt;
    }
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN))
    {
        m_hover = NextFont(m_hover, 1);
        ScrollTo(m_hover);
    }
    if (IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP))
    {
        m_hover = m_hover < 0 ? NextFont(-1, 1) : NextFont(m_hover, -1);
        ScrollTo(m_hover);
    }
    const auto pick = [&](int index) -> std::optional<std::string> {
        if (index < 0 || index >= static_cast<int>(m_rows.size()) || m_rows[static_cast<size_t>(index)].kind != Row::Kind::Font)
            return std::nullopt;
        m_open = false;
        return m_rows[static_cast<size_t>(index)].name;
    };
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))
        return pick(m_hover);

    // ---- Mouse: wheel, scrollbar, hover, click ----
    const Vec2i mouse = MouseScreenPosition();
    const Recti list = ListRect();
    const int total = RowsHeight();
    const int maxScroll = std::max(0, total - list.height);
    if (m_bounds.Contains(mouse))
    {
        const float wheel = GetMouseWheelMove();
        if (wheel != 0.0f)
            m_scroll = std::clamp(m_scroll - static_cast<int>(wheel) * kFontPickerWheelRows * kFontPickerRowH, 0, maxScroll);
    }
    const Recti track{ list.Right() - kFontPickerScrollbarW, list.y, kFontPickerScrollbarW, list.height };
    const int thumbH = total > 0 ? std::max(kFontPickerRowH, list.height * list.height / std::max(total, 1)) : list.height;
    const int thumbY = maxScroll > 0 ? track.y + (track.height - thumbH) * m_scroll / maxScroll : track.y;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        if (!m_bounds.Contains(mouse))
        {
            m_open = false; // a press outside closes it
            return std::nullopt;
        }
        if (maxScroll > 0 && track.Contains(mouse))
        {
            m_dragThumb = true;
            m_dragOffset = (mouse.y >= thumbY && mouse.y < thumbY + thumbH) ? mouse.y - thumbY : thumbH / 2;
        }
        else if (list.Contains(mouse))
            return pick(IndexAt(mouse.y - list.y));
    }
    if (m_dragThumb)
    {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && track.height > thumbH)
            m_scroll = std::clamp((mouse.y - m_dragOffset - track.y) * maxScroll / (track.height - thumbH), 0, maxScroll);
        else
            m_dragThumb = false;
    }
    else if (list.Contains(mouse) && !track.Contains(mouse))
    {
        const int i = IndexAt(mouse.y - list.y);
        if (i >= 0 && m_rows[static_cast<size_t>(i)].kind == Row::Kind::Font)
            m_hover = i;
    }
    return std::nullopt;
}

void FontPicker::Draw() const
{
    if (!m_open)
        return;
    using namespace ColourConstants;
    FontCache& fonts = FontCache::GetInstance();
    DrawRectangle(m_bounds.x, m_bounds.y, m_bounds.width, m_bounds.height, kMenuBackground);
    DrawRectangleLinesEx(ToRectangle(m_bounds), 1.0f, kMenuBorder);

    // Search box with a hint / the filter and a blinking caret.
    const Recti s = SearchRect();
    DrawRectangle(s.x, s.y, s.width, s.height, kTextInputBackground);
    DrawRectangleLinesEx(ToRectangle(s), 1.0f, kMenuAccentText);
    const int ty = s.y + (s.height - kStyleFontSize) / 2 - 1;
    if (m_filter.empty())
        fonts.DrawLine("Search fonts", { s.x + kStyleControlPadX, ty }, kStyleFontSize, kMenuDisabledText);
    else
        fonts.DrawLine(m_filter, { s.x + kStyleControlPadX, ty }, kStyleFontSize, kMenuText);
    if ((m_frame / TextConstants::kCaretBlinkFrames) % 2 == 0)
        DrawRectangle(s.x + kStyleControlPadX + fonts.MeasureWidth(m_filter, kStyleFontSize), ty, 1, kStyleFontSize, kMenuText);

    // Rows (clipped to the list).
    const Recti list = ListRect();
    const int total = RowsHeight();
    const bool scrollbar = total > list.height;
    const int rowW = list.width - (scrollbar ? kFontPickerScrollbarW : 0);
    int loadsLeft = kFontPickerLoadsPerFrame;
    BeginScissorMode(list.x, list.y, list.width, list.height);
    int y = list.y - m_scroll;
    for (int i = 0; i < static_cast<int>(m_rows.size()); ++i)
    {
        const Row& row = m_rows[static_cast<size_t>(i)];
        const int h = RowHeight(static_cast<int>(row.kind));
        if (y + h >= list.y && y < list.Bottom())
        {
            const int x = list.x + kFontPickerPad;
            switch (row.kind)
            {
            case Row::Kind::Separator:
                DrawRectangle(list.x + kFontPickerPad, y + h / 2, rowW - 2 * kFontPickerPad, 1, kMenuSeparator);
                break;
            case Row::Kind::Heading:
            case Row::Kind::Message:
                fonts.DrawLine(row.name, { x, y + (h - kStyleFontSize) / 2 - 1 }, kStyleFontSize, kMenuShortcutText);
                break;
            case Row::Kind::Font:
            {
                const bool current = Lower(row.name) == Lower(m_current);
                if (i == m_hover)
                    DrawRectangle(list.x, y, rowW, h, kMenuAccentFill);
                const Color c = i == m_hover ? kMenuAccentText : kMenuText;
                if (current) // check mark
                {
                    const int cx = list.x + kFontPickerPad + 4, cy = y + h / 2;
                    DrawLineEx(ToVector2({ cx - 4, cy }), ToVector2({ cx - 1, cy + 3 }), 2.0f, c);
                    DrawLineEx(ToVector2({ cx - 1, cy + 3 }), ToVector2({ cx + 5, cy - 4 }), 2.0f, c);
                }
                // The name in its own font (symbol fonts: the default font). New fonts load a few per frame.
                std::string family = row.symbol ? std::string{} : row.name;
                if (!family.empty() && !m_previewed.count(family))
                {
                    if (loadsLeft > 0)
                    {
                        --loadsLeft;
                        m_previewed.insert(family);
                    }
                    else
                        family.clear();
                }
                const int nameX = x + kFontPickerCheckW;
                const std::string shown = Shorten(row.name, rowW - (nameX - list.x) - kFontPickerPad,
                                                  kFontPickerPreviewSize, FontFace::Regular, family);
                fonts.DrawLine(shown, { nameX, y + (h - kFontPickerPreviewSize) / 2 - 1 }, kFontPickerPreviewSize, c,
                               FontFace::Regular, family);
                break;
            }
            }
        }
        y += h;
    }
    EndScissorMode();

    if (scrollbar)
    {
        const int maxScroll = total - list.height;
        const Recti track{ list.Right() - kFontPickerScrollbarW, list.y, kFontPickerScrollbarW, list.height };
        const int thumbH = std::max(kFontPickerRowH, list.height * list.height / total);
        const int thumbY = track.y + (track.height - thumbH) * m_scroll / std::max(maxScroll, 1);
        DrawRectangle(track.x, track.y, track.width, track.height, kMenuSeparator);
        DrawRectangle(track.x + 2, thumbY + 2, track.width - 4, thumbH - 4, kMenuShortcutText);
    }
}

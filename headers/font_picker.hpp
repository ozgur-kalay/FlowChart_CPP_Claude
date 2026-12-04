#pragma once

#include "math_types.hpp"

#include <optional>
#include <set>
#include <string>
#include <vector>

// Font picker popup (11c-3): a search box and a scrolling list of font families, each name drawn in its own
// font. System fonts A-Z first, then a line, an "Imported fonts" heading and the ImportedFonts folder's fonts.
// Typing filters the list; Up / Down + Enter or a click picks; Esc / a press outside closes it.
class FontPicker
{
public:
    void Open(const Vec2i& topLeft, const std::optional<std::string>& current);
    void Close() { m_open = false; }
    bool IsOpen() const { return m_open; }
    bool Contains(const Vec2i& p) const { return m_open && m_bounds.Contains(p); }

    std::optional<std::string> Update(); // the chosen family
    void Draw() const;

private:
    struct Row
    {
        enum class Kind { Font, Separator, Heading, Message } kind;
        std::string name;
        bool symbol = false;
    };
    void Rebuild();                   // rows from the registry + filter
    int  RowsHeight() const;          // all rows (px)
    int  RowTop(int index) const;     // relative to the list top, before scrolling
    int  IndexAt(int listY) const;    // row under a y inside the list (-1 = none)
    void ScrollTo(int index);         // make a row visible
    int  NextFont(int from, int step) const;
    Recti SearchRect() const;
    Recti ListRect() const;

    bool m_open = false;
    Recti m_bounds{};
    std::string m_current;            // family shown as selected ("" = default)
    std::string m_filter;
    std::vector<Row> m_rows;
    bool m_builtReady = false;        // rows were built after the scan finished
    int m_scroll = 0;                 // px
    int m_hover = -1;                 // row index (keyboard / mouse)
    bool m_dragThumb = false;
    int m_dragOffset = 0;
    int m_frame = 0;                  // caret blink
    mutable std::set<std::string> m_previewed; // families already drawn in their own font (loads are spread out)
};

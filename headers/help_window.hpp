#pragma once

#include "math_types.hpp"

// Help (12c): a movable window with two tabs, Keyboard shortcuts (from Shortcuts::kTable) and How to use (short
// sections). No dim behind it; Esc or the x closes it. F1 / Help menu open it.
class HelpWindow
{
public:
    enum class Tab { Shortcuts, Guide };

    void Open(Tab tab);
    void Close() { m_open = false; }
    bool IsOpen() const { return m_open; }
    Tab CurrentTab() const { return m_tab; }

    void Update();
    void Draw() const;

private:
    Recti Box() const;
    Recti HeaderRect() const;
    Recti CloseRect() const;
    Recti TabRect(int index) const;
    Recti BodyRect() const;
    int ContentHeight() const; // of the current tab (for scrolling)

    bool m_open = false;
    Tab m_tab = Tab::Shortcuts;
    bool m_moved = false;
    Vec2i m_pos{};
    bool m_dragging = false;
    Vec2i m_dragOffset{};
    int m_scroll = 0; // px, How to use tab
};

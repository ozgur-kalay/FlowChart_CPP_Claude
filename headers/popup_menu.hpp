#pragma once

#include "math_types.hpp"

#include <string>
#include <vector>

// Simple popup list menu (zoom levels, + menu, tab menu).
// An empty option string "" is drawn as a separator line (not clickable).
// Closes on: choosing an option, left/right click outside, or Esc.
class PopupMenu
{
public:
    enum class Direction
    {
        Above, // opens above the anchor (status bar)
        Below, // opens below the anchor (tab bar, at the mouse)
    };

    void Open(const Recti& anchor, std::vector<std::string> options, int currentIndex,
              Direction direction = Direction::Above);
    void Close();
    bool IsOpen() const { return m_isOpen; }

    // Handles input. Returns the chosen option index this frame, or -1.
    int Update();

    void Draw() const;

private:
    Recti OptionBounds(int index) const;
    bool IsSeparator(int index) const { return m_options[static_cast<size_t>(index)].empty(); }

    bool m_isOpen = false;
    Recti m_bounds{};
    std::vector<std::string> m_options;
    int m_currentIndex = -1; // highlighted as "active"
};

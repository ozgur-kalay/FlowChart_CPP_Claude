#pragma once

#include "math_types.hpp"

#include <string>
#include <vector>

// What the user did in the tab bar this frame.
struct TabBarAction
{
    int   selectTab   = -1;    // left-clicked a tab
    int   closeTab    = -1;    // clicked a tab's x
    int   tabMenuTab  = -1;    // right-clicked a tab (open the tab menu)
    bool  openAddMenu = false; // clicked +
    Recti addButton{};         // where + is (anchor for its menu)
    bool  backToStart = false; // set by the scene for File > New / Open / Close project (the button was removed)
    Recti renameBox{};         // the name box of the tab being renamed (empty if none)
};

class TextInput;

// Tab bar at the top of the editor (immediate mode: draws and reports clicks).
namespace TabBar
{
    Recti BoundsFor(int screenWidth);

    // inputEnabled = false while a popup is open (draw only, no clicks).
    // renameIndex >= 0: that tab shows `renameInput` (an editable name box) instead of its name.
    TabBarAction Draw(const Recti& bounds, const std::vector<std::string>& names, int activeIndex,
                      bool inputEnabled, int renameIndex = -1, const TextInput* renameInput = nullptr);
}

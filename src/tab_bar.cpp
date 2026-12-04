#include "tab_bar.hpp"

#include "constants/colour_constants.hpp"
#include "constants/ui_constants.hpp"
#include "raylib_convert.hpp"
#include "text_input.hpp"
#include "ui_button.hpp"
#include "text/font_cache.hpp"

#include <raylib.h>

#include <algorithm>

namespace TabBar
{
    Recti BoundsFor(int screenWidth)
    {
        return { 0, 0, screenWidth, UiConstants::kTabBarHeight };
    }

    TabBarAction Draw(const Recti& bounds, const std::vector<std::string>& names, int activeIndex,
                      bool inputEnabled, int renameIndex, const TextInput* renameInput)
    {
        using namespace UiConstants;

        TabBarAction action;
        const Vec2i mouse = MouseScreenPosition();
        const bool clicked = inputEnabled && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
        const bool rightClicked = inputEnabled && IsMouseButtonReleased(MOUSE_BUTTON_RIGHT);

        DrawRectangle(bounds.x, bounds.y, bounds.width, bounds.height, ColourConstants::kTabBarBackground);
        DrawRectangle(bounds.x, bounds.Bottom() - 1, bounds.width, 1, ColourConstants::kTabBarBottomLine);

        int x = bounds.x + kTabGap;
        for (int i = 0; i < static_cast<int>(names.size()); ++i)
        {
            const char* label = names[static_cast<size_t>(i)].c_str();
            const bool renaming = i == renameIndex && renameInput;
            const int textWidth = renaming ? std::max(kTabRenameMinWidth,
                                                      UiTextWidth(renameInput->Text().c_str(), kTabFontSize) + 2 * kTextInputPaddingX + 4)
                                           : UiTextWidth(label, kTabFontSize);
            const Recti tab{ x, bounds.y + 2, kTabPaddingX + textWidth + kTabPaddingX + kTabCloseSize + kTabPaddingX / 2,
                             bounds.height - 2 };
            const Recti closeBox{ tab.Right() - kTabCloseSize - kTabPaddingX / 2,
                                  tab.y + (tab.height - kTabCloseSize) / 2, kTabCloseSize, kTabCloseSize };

            const bool hoverTab = inputEnabled && tab.Contains(mouse);
            const bool hoverClose = inputEnabled && closeBox.Contains(mouse);

            Color background = ColourConstants::kTabBackground;
            if (i == activeIndex)
                background = ColourConstants::kTabActive;
            else if (hoverTab)
                background = ColourConstants::kTabHover;
            DrawRectangle(tab.x, tab.y, tab.width, tab.height, background);

            if (renaming)
            {
                action.renameBox = { tab.x + kTabPaddingX - kTextInputPaddingX, tab.y + 3, textWidth, tab.height - 6 };
                renameInput->Draw(action.renameBox, kTabFontSize, true);
            }
            else
                UiText(label, tab.x + kTabPaddingX, tab.y + (tab.height - kTabFontSize) / 2, kTabFontSize,
                       ColourConstants::kTabText);

            // x (close) box: two short lines
            const Color xColour = hoverClose ? ColourConstants::kTabCloseHover : ColourConstants::kTabText;
            const int pad = 4;
            DrawLine(closeBox.x + pad, closeBox.y + pad, closeBox.Right() - pad, closeBox.Bottom() - pad, xColour);
            DrawLine(closeBox.Right() - pad, closeBox.y + pad, closeBox.x + pad, closeBox.Bottom() - pad, xColour);

            if (clicked && hoverClose)
                action.closeTab = i;
            else if (clicked && hoverTab)
                action.selectTab = i;
            else if (rightClicked && hoverTab)
                action.tabMenuTab = i;

            x = tab.Right() + kTabGap;
        }

        // + (new chart)
        const Recti addBounds{ x, bounds.y + 2, kTabAddButtonWidth, bounds.height - 4 };
        action.addButton = addBounds;
        if (DrawButton(addBounds, "+") && inputEnabled)
            action.openAddMenu = true;

        return action;
    }
}

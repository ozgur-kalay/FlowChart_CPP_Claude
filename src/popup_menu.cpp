#include "popup_menu.hpp"

#include "constants/colour_constants.hpp"
#include "constants/ui_constants.hpp"
#include "raylib_convert.hpp"
#include "text/font_cache.hpp"

#include <raylib.h>

#include <algorithm>

void PopupMenu::Open(const Recti& anchor, std::vector<std::string> options, int currentIndex, Direction direction)
{
    using namespace UiConstants;

    m_options = std::move(options);
    m_currentIndex = currentIndex;

    int width = kPopupMinWidth;
    for (const std::string& option : m_options)
        width = std::max(width, UiTextWidth(option.c_str(), kPopupFontSize) + 2 * kPopupPaddingX);

    const int height = static_cast<int>(m_options.size()) * kPopupItemHeight;
    const int y = direction == Direction::Above ? anchor.y - height : anchor.Bottom();
    const int x = std::clamp(anchor.x, 0, std::max(0, GetScreenWidth() - width)); // keep on screen
    m_bounds = { x, y, width, height };
    m_isOpen = true;
}

void PopupMenu::Close()
{
    m_isOpen = false;
}

Recti PopupMenu::OptionBounds(int index) const
{
    const int h = UiConstants::kPopupItemHeight;
    return { m_bounds.x, m_bounds.y + index * h, m_bounds.width, h };
}

int PopupMenu::Update()
{
    if (!m_isOpen)
        return -1;

    if (IsKeyPressed(KEY_ESCAPE))
    {
        Close();
        return -1;
    }

    const Vec2i mouse = MouseScreenPosition();

    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
    {
        for (int i = 0; i < static_cast<int>(m_options.size()); ++i)
        {
            if (OptionBounds(i).Contains(mouse))
            {
                if (IsSeparator(i))
                    return -1; // clicking a separator does nothing
                Close();
                return i;
            }
        }
        Close(); // clicked outside
    }
    else if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && !m_bounds.Contains(mouse))
    {
        Close(); // right click elsewhere also closes
    }
    return -1;
}

void PopupMenu::Draw() const
{
    using namespace UiConstants;

    if (!m_isOpen)
        return;

    DrawRectangle(m_bounds.x, m_bounds.y, m_bounds.width, m_bounds.height, ColourConstants::kPopupBackground);

    const Vec2i mouse = MouseScreenPosition();
    for (int i = 0; i < static_cast<int>(m_options.size()); ++i)
    {
        const Recti r = OptionBounds(i);
        if (IsSeparator(i))
        {
            DrawRectangle(r.x + 6, r.y + r.height / 2, r.width - 12, 1, ColourConstants::kPopupOutline);
            continue;
        }

        if (r.Contains(mouse))
            DrawRectangle(r.x, r.y, r.width, r.height, ColourConstants::kPopupHover);
        else if (i == m_currentIndex)
            DrawRectangle(r.x, r.y, r.width, r.height, ColourConstants::kPopupCurrent);

        UiText(m_options[static_cast<size_t>(i)].c_str(), r.x + kPopupPaddingX,
                 r.y + (r.height - kPopupFontSize) / 2, kPopupFontSize, ColourConstants::kPopupText);
    }

    DrawRectangleLinesEx(ToRectangle(m_bounds), 1.0f, ColourConstants::kPopupOutline);
}

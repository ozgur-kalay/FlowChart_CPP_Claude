#include "panel_dock.hpp"

#include "constants/colour_constants.hpp"
#include "constants/ui_constants.hpp"
#include "raylib_convert.hpp"
#include "text/font_cache.hpp"

#include <raylib.h>

#include <algorithm>

using namespace UiConstants;

void PanelDock::Add(Panel* panel)
{
    m_panels.push_back(panel);
}

Recti PanelDock::BoundsIn(const Recti& middle) const
{
    if (!m_visible || m_panels.empty())
        return { middle.Right(), middle.y, 0, middle.height };
    const int maxW = std::max(kPanelMinWidth, GetScreenWidth() * kPanelMaxPercent / 100);
    const int w = std::clamp(m_width > 0 ? m_width : kPanelDefaultWidth, kPanelMinWidth, maxW);
    return { middle.Right() - w, middle.y, w, middle.height };
}

Recti PanelDock::HeaderRect(const Recti& b) const { return { b.x, b.y, b.width, kPanelHeaderHeight }; }
Recti PanelDock::CloseRect(const Recti& b) const
{
    return { b.Right() - kPanelHeaderHeight, b.y, kPanelHeaderHeight, kPanelHeaderHeight };
}
Recti PanelDock::ContentRect(const Recti& b) const
{
    return { b.x + kPanelGripWidth, b.y + kPanelHeaderHeight, b.width - kPanelGripWidth, b.height - kPanelHeaderHeight };
}
Recti PanelDock::GripRect(const Recti& b) const { return { b.x, b.y, kPanelGripWidth, b.height }; }

Recti PanelDock::TabRect(const Recti& b, int index) const
{
    // Tabs side by side after the grip (one panel: its title fills the header).
    int x = b.x + kPanelGripWidth + kPanelPad;
    for (int i = 0; i < static_cast<int>(m_panels.size()); ++i)
    {
        const int w = FontCache::GetInstance().MeasureWidth(m_panels[static_cast<size_t>(i)]->Title(), kPanelFontSize) +
                      2 * kPanelPad;
        if (i == index)
            return { x - kPanelPad, b.y, w, kPanelHeaderHeight };
        x += w;
    }
    return {};
}

bool PanelDock::WantsInput(const Recti& bounds)
{
    if (bounds.width <= 0)
        return false;
    const Vec2i mouse = MouseScreenPosition();
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !bounds.Contains(mouse))
        for (Panel* p : m_panels)
            p->DropKeyboardFocus();
    if (m_resizing || bounds.Contains(mouse))
        return true;
    for (Panel* p : m_panels)
        if (p->HasKeyboardFocus())
            return true;
    return false;
}

void PanelDock::Update(const Recti& bounds)
{
    if (bounds.width <= 0)
        return;
    const Vec2i mouse = MouseScreenPosition();

    // Resize from the inner edge.
    if (m_resizing)
    {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT))
            m_width = m_resizeStartWidth + (m_resizeStartX - mouse.x);
        else
            m_resizing = false;
        return;
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        if (GripRect(bounds).Contains(mouse))
        {
            m_resizing = true;
            m_resizeStartX = mouse.x;
            m_resizeStartWidth = bounds.width;
            return;
        }
        if (CloseRect(bounds).Contains(mouse))
        {
            m_visible = false;
            for (Panel* p : m_panels)
                p->DropKeyboardFocus();
            return;
        }
        if (m_panels.size() > 1)
            for (int i = 0; i < static_cast<int>(m_panels.size()); ++i)
                if (TabRect(bounds, i).Contains(mouse))
                {
                    m_active = i;
                    return;
                }
    }
    if (!m_panels.empty())
        m_panels[static_cast<size_t>(m_active)]->Update(ContentRect(bounds), true);
}

void PanelDock::Draw(const Recti& bounds) const
{
    if (bounds.width <= 0 || m_panels.empty())
        return;
    using namespace ColourConstants;
    FontCache& fonts = FontCache::GetInstance();
    const Vec2i mouse = MouseScreenPosition();

    DrawRectangle(bounds.x, bounds.y, bounds.width, bounds.height, kMenuBackground);
    // Grip: a 1 px border, stronger while hovered / dragged (the cursor shows it too).
    const Recti grip = GripRect(bounds);
    const bool gripHot = m_resizing || grip.Contains(mouse);
    DrawRectangle(grip.x, grip.y, grip.width, grip.height, gripHot ? kMenuSeparator : kMenuBarBackground);
    DrawRectangle(grip.x, grip.y, 1, grip.height, gripHot ? kMenuAccentText : kMenuBorder);

    // Header: title (or tabs) and the close button.
    const Recti header = HeaderRect(bounds);
    DrawRectangle(header.x + kPanelGripWidth, header.y, header.width - kPanelGripWidth, header.height, kMenuBarBackground);
    DrawRectangle(header.x + kPanelGripWidth, header.Bottom() - 1, header.width - kPanelGripWidth, 1, kMenuBarBottomLine);
    const int ty = header.y + (header.height - kPanelFontSize) / 2 - 1;
    for (int i = 0; i < static_cast<int>(m_panels.size()); ++i)
    {
        const Recti tab = TabRect(bounds, i);
        const bool active = i == m_active;
        if (m_panels.size() > 1 && active)
            DrawRectangle(tab.x, tab.Bottom() - 2, tab.width, 2, kMenuAccentText);
        fonts.DrawLine(m_panels[static_cast<size_t>(i)]->Title(), { tab.x + kPanelPad, ty }, kPanelFontSize,
                       active ? kMenuText : kMenuShortcutText, active ? FontFace::Bold : FontFace::Regular);
    }
    const Recti close = CloseRect(bounds);
    if (close.Contains(mouse) && !m_resizing)
        DrawRectangle(close.x + 4, close.y + 4, close.width - 8, close.height - 8, kMenuSeparator);
    const int cx = close.x + close.width / 2, cy = close.y + close.height / 2, k = 4;
    DrawLineEx(ToVector2({ cx - k, cy - k }), ToVector2({ cx + k, cy + k }), 1.5f, kMenuShortcutText);
    DrawLineEx(ToVector2({ cx - k, cy + k }), ToVector2({ cx + k, cy - k }), 1.5f, kMenuShortcutText);

    m_panels[static_cast<size_t>(m_active)]->Draw(ContentRect(bounds));
}

int PanelDock::WantedCursor(const Recti& bounds) const
{
    if (bounds.width > 0 && (m_resizing || GripRect(bounds).Contains(MouseScreenPosition())))
        return MOUSE_CURSOR_RESIZE_EW;
    return MOUSE_CURSOR_DEFAULT;
}

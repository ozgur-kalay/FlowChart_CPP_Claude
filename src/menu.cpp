#include "menu.hpp"

#include "constants/colour_constants.hpp"
#include "constants/ui_constants.hpp"
#include "raylib_convert.hpp"
#include "text/font_cache.hpp"

#include <raylib.h>

#include <algorithm>

using namespace UiConstants;

namespace
{
    int TextWidth(const std::string& text)
    {
        return FontCache::GetInstance().MeasureWidth(text, kMenuFontSize);
    }

    void DrawLabel(const std::string& text, int x, int rowY, int rowHeight, Color colour)
    {
        FontCache::GetInstance().DrawLine(text, { x, rowY + (rowHeight - kMenuFontSize) / 2 - 1 }, kMenuFontSize, colour);
    }

    // Small check mark and submenu arrow, drawn with lines (crisp at 1 px).
    void DrawCheck(int cx, int cy, Color c)
    {
        DrawLineEx(ToVector2({ cx - 4, cy }), ToVector2({ cx - 1, cy + 3 }), 1.5f, c);
        DrawLineEx(ToVector2({ cx - 1, cy + 3 }), ToVector2({ cx + 5, cy - 4 }), 1.5f, c);
    }

    void DrawArrow(int cx, int cy, Color c)
    {
        DrawLineEx(ToVector2({ cx - 2, cy - 4 }), ToVector2({ cx + 2, cy }), 1.5f, c);
        DrawLineEx(ToVector2({ cx + 2, cy }), ToVector2({ cx - 2, cy + 4 }), 1.5f, c);
    }
}

// ---------------------------------------------------------------------------------------------
// MenuPanels
// ---------------------------------------------------------------------------------------------

MenuPanels::Panel MenuPanels::Layout(const Vec2i& at, std::vector<MenuItem> items, int flipRightEdge)
{
    Panel panel;
    int labelW = 0, shortcutW = 0;
    bool anySub = false, anyIcon = false;
    int height = 2 * kMenuPadY;
    for (const MenuItem& item : items)
    {
        if (item.separator)
        {
            height += kMenuSeparatorHeight;
            continue;
        }
        labelW = std::max(labelW, TextWidth(item.label));
        if (!item.shortcut.empty())
            shortcutW = std::max(shortcutW, TextWidth(item.shortcut));
        anySub = anySub || !item.submenu.empty();
        anyIcon = anyIcon || static_cast<bool>(item.icon);
        height += kMenuItemHeight;
    }
    int width = kMenuCheckColumn + (anyIcon ? kMenuIconColumn : 0) + labelW + (shortcutW > 0 ? kMenuShortcutGap + shortcutW : 0) +
                (anySub ? kMenuArrowColumn : 0) + kMenuPadRight;
    width = std::max(width, kMenuMinWidth);

    // Keep on screen: open to the left of `flipRightEdge` if it would run off the right edge.
    Vec2i pos = at;
    const int screenW = GetScreenWidth(), screenH = GetScreenHeight();
    if (pos.x + width > screenW)
        pos.x = flipRightEdge >= 0 ? flipRightEdge - width : screenW - width;
    pos.x = std::max(0, pos.x);
    if (pos.y + height > screenH)
        pos.y = std::max(0, screenH - height);

    panel.bounds = { pos.x, pos.y, width, height };
    int y = pos.y + kMenuPadY;
    for (const MenuItem& item : items)
    {
        const int h = item.separator ? kMenuSeparatorHeight : kMenuItemHeight;
        panel.rows.push_back({ pos.x, y, width, h });
        y += h;
    }
    panel.items = std::move(items);
    return panel;
}

int MenuPanels::HitRow(const Panel& panel, const Vec2i& p)
{
    for (size_t i = 0; i < panel.rows.size(); ++i)
        if (!panel.items[i].separator && panel.rows[i].Contains(p))
            return static_cast<int>(i);
    return -1;
}

void MenuPanels::Open(const Vec2i& topLeft, std::vector<MenuItem> items)
{
    m_open = true;
    m_at = topLeft;
    m_main = Layout(topLeft, std::move(items), -1);
    m_sub.reset();
    m_subParent = -1;
}

void MenuPanels::SetItems(std::vector<MenuItem> items)
{
    if (!m_open)
        return;
    const int hover = m_main.hover;
    m_main = Layout(m_at, std::move(items), -1);
    m_main.hover = hover;
    if (m_sub && m_subParent >= 0 && m_subParent < static_cast<int>(m_main.items.size()))
    {
        const int subHover = m_sub->hover;
        const Recti row = m_main.rows[static_cast<size_t>(m_subParent)];
        m_sub = Layout({ m_main.bounds.Right() - kMenuSubmenuOverlap, row.y - kMenuPadY },
                       m_main.items[static_cast<size_t>(m_subParent)].submenu, m_main.bounds.x + kMenuSubmenuOverlap);
        m_sub->hover = subHover;
    }
}

void MenuPanels::Close()
{
    m_open = false;
    m_sub.reset();
    m_subParent = -1;
}

bool MenuPanels::Contains(const Vec2i& p) const
{
    return m_open && (m_main.bounds.Contains(p) || (m_sub && m_sub->bounds.Contains(p)));
}

int MenuPanels::Update(bool& clickedOutside)
{
    clickedOutside = false;
    if (!m_open)
        return 0;
    if (IsKeyPressed(KEY_ESCAPE))
    {
        Close();
        return 0;
    }

    const Vec2i mouse = MouseScreenPosition();
    const bool inSub = m_sub && m_sub->bounds.Contains(mouse);

    // Hover: the main panel opens / closes the submenu; the submenu stays while the mouse is in it.
    if (!inSub)
    {
        m_main.hover = HitRow(m_main, mouse);
        if (m_main.hover >= 0)
        {
            const MenuItem& item = m_main.items[static_cast<size_t>(m_main.hover)];
            if (!item.submenu.empty() && item.enabled)
            {
                if (m_subParent != m_main.hover)
                {
                    const Recti row = m_main.rows[static_cast<size_t>(m_main.hover)];
                    m_sub = Layout({ m_main.bounds.Right() - kMenuSubmenuOverlap, row.y - kMenuPadY }, item.submenu,
                                   m_main.bounds.x + kMenuSubmenuOverlap);
                    m_subParent = m_main.hover;
                }
            }
            else
            {
                m_sub.reset();
                m_subParent = -1;
            }
        }
    }
    if (m_sub)
        m_sub->hover = inSub ? HitRow(*m_sub, mouse) : -1;

    // Choose on release (press-drag-release works too); a press outside closes.
    if ((IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) && !Contains(mouse))
    {
        clickedOutside = true;
        Close();
        return 0;
    }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
    {
        const Panel* panel = inSub ? &*m_sub : (m_main.bounds.Contains(mouse) ? &m_main : nullptr);
        if (panel && panel->hover >= 0)
        {
            const MenuItem& item = panel->items[static_cast<size_t>(panel->hover)];
            if (item.enabled && item.submenu.empty() && item.action > 0)
            {
                const int action = item.action;
                Close();
                return action;
            }
        }
    }
    return 0;
}

void MenuPanels::DrawPanel(const Panel& panel)
{
    const Recti& b = panel.bounds;
    DrawRectangle(b.x, b.y, b.width, b.height, ColourConstants::kMenuBackground);
    DrawRectangleLinesEx(ToRectangle(b), 1.0f, ColourConstants::kMenuBorder);

    bool anyIcon = false;
    for (const MenuItem& item : panel.items)
        anyIcon = anyIcon || static_cast<bool>(item.icon);
    const int labelX = kMenuCheckColumn + (anyIcon ? kMenuIconColumn : 0);

    for (size_t i = 0; i < panel.items.size(); ++i)
    {
        const MenuItem& item = panel.items[i];
        const Recti& r = panel.rows[i];
        if (item.separator)
        {
            DrawRectangle(r.x + 1, r.y + r.height / 2, r.width - 2, 1, ColourConstants::kMenuSeparator);
            continue;
        }
        const bool hot = static_cast<int>(i) == panel.hover && item.enabled;
        if (hot)
            DrawRectangle(r.x + kMenuItemInsetX, r.y, r.width - 2 * kMenuItemInsetX, r.height,
                          ColourConstants::kMenuAccentFill);
        const Color text = !item.enabled ? ColourConstants::kMenuDisabledText
                           : hot         ? ColourConstants::kMenuAccentText
                                         : ColourConstants::kMenuText;
        const int midY = r.y + r.height / 2;
        if (item.checked)
            DrawCheck(r.x + kMenuCheckColumn / 2, midY, text);
        if (item.icon)
            item.icon(r.x + kMenuCheckColumn + kMenuIconColumn / 2 - 2, midY, text);
        DrawLabel(item.label, r.x + labelX, r.y, r.height, text);
        if (!item.shortcut.empty())
        {
            const int x = r.Right() - kMenuPadRight - TextWidth(item.shortcut);
            DrawLabel(item.shortcut, x, r.y, r.height,
                      item.enabled ? ColourConstants::kMenuShortcutText : ColourConstants::kMenuDisabledText);
        }
        if (!item.submenu.empty())
            DrawArrow(r.Right() - kMenuPadRight, midY, text);
    }
}

void MenuPanels::Draw() const
{
    if (!m_open)
        return;
    DrawPanel(m_main);
    if (m_sub)
        DrawPanel(*m_sub);
}

// ---------------------------------------------------------------------------------------------
// MenuBar
// ---------------------------------------------------------------------------------------------

Recti MenuBar::BoundsFor(int screenWidth)
{
    return { 0, 0, screenWidth, kMenuBarHeight };
}

std::vector<Recti> MenuBar::TitleRects(const Recti& bounds, const std::vector<MenuDef>& menus) const
{
    std::vector<Recti> rects;
    int x = bounds.x + kMenuBarTitlePadX / 2;
    for (const MenuDef& m : menus)
    {
        const int w = TextWidth(m.title) + 2 * kMenuBarTitlePadX;
        rects.push_back({ x, bounds.y, w, bounds.height });
        x += w;
    }
    return rects;
}

void MenuBar::Close()
{
    m_openMenu = -1;
    m_panels.Close();
}

int MenuBar::Update(const Recti& bounds, const std::vector<MenuDef>& menus, bool inputEnabled)
{
    const std::vector<Recti> titles = TitleRects(bounds, menus);
    const Vec2i mouse = MouseScreenPosition();
    auto titleAt = [&](const Vec2i& p) {
        for (size_t i = 0; i < titles.size(); ++i)
            if (titles[i].Contains(p))
                return static_cast<int>(i);
        return -1;
    };
    auto openMenu = [&](int index) {
        m_openMenu = index;
        m_panels.Open({ titles[static_cast<size_t>(index)].x, bounds.Bottom() },
                      menus[static_cast<size_t>(index)].items);
    };

    if (m_openMenu < 0)
    {
        if (inputEnabled && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            if (const int t = titleAt(mouse); t >= 0)
                openMenu(t);
        return 0;
    }

    // Open: hovering another title switches menus; clicking the open title closes it.
    const int t = titleAt(mouse);
    if (t >= 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        if (t == m_openMenu)
            Close();
        else
            openMenu(t);
        return 0;
    }
    if (t >= 0 && t != m_openMenu)
        openMenu(t);

    m_panels.SetItems(menus[static_cast<size_t>(m_openMenu)].items);
    bool outside = false;
    const int action = m_panels.Update(outside);
    if (!m_panels.IsOpen())
        m_openMenu = -1;
    return action;
}

void MenuBar::Draw(const Recti& bounds, const std::vector<MenuDef>& menus) const
{
    DrawRectangle(bounds.x, bounds.y, bounds.width, bounds.height, ColourConstants::kMenuBarBackground);
    DrawRectangle(bounds.x, bounds.Bottom() - 1, bounds.width, 1, ColourConstants::kMenuBarBottomLine);

    const std::vector<Recti> titles = TitleRects(bounds, menus);
    const Vec2i mouse = MouseScreenPosition();
    for (size_t i = 0; i < menus.size(); ++i)
    {
        const Recti& r = titles[i];
        const bool open = static_cast<int>(i) == m_openMenu;
        if (open || (m_openMenu < 0 && r.Contains(mouse)))
            DrawRectangle(r.x, r.y + kMenuBarTitleInsetY, r.width, r.height - 2 * kMenuBarTitleInsetY,
                          open ? ColourConstants::kMenuAccentFill : ColourConstants::kMenuSeparator);
        DrawLabel(menus[i].title, r.x + kMenuBarTitlePadX, r.y, r.height,
                  open ? ColourConstants::kMenuAccentText : ColourConstants::kMenuText);
    }
    m_panels.Draw();
}

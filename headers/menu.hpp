#pragma once

#include "math_types.hpp"

#include <raylib.h>

#include <functional>
#include <optional>
#include <string>
#include <vector>

// Menus (Phase 11a): the top menu bar's dropdowns and the right-click menus share MenuPanels.
// Items are rebuilt by the owner every frame (so enabled / checked states are always current).

struct MenuItem
{
    std::string label;
    std::string shortcut;          // shown right-aligned, grey (text only: the owner handles the keys)
    int action = 0;                // returned when chosen (> 0)
    bool enabled = true;           // greyed out when false
    bool checked = false;          // check mark in the left column
    bool separator = false;
    std::vector<MenuItem> submenu; // opens to the side
    std::function<void(int cx, int cy, Color colour)> icon; // optional small drawn icon before the label

    static MenuItem Separator()
    {
        MenuItem item;
        item.separator = true;
        return item;
    }
};

// A dropdown panel with at most one open submenu.
class MenuPanels
{
public:
    void Open(const Vec2i& topLeft, std::vector<MenuItem> items);
    void SetItems(std::vector<MenuItem> items); // refresh while open (same structure)
    void Close();
    bool IsOpen() const { return m_open; }
    bool Contains(const Vec2i& screen) const;

    // Returns the chosen action (> 0) or 0. Sets `clickedOutside` when a press happened outside the panels.
    // Esc closes.
    int Update(bool& clickedOutside);
    void Draw() const;

private:
    struct Panel
    {
        Recti bounds{};
        std::vector<MenuItem> items;
        std::vector<Recti> rows; // item rects (screen)
        int hover = -1;
    };
    static Panel Layout(const Vec2i& at, std::vector<MenuItem> items, int flipRightEdge);
    static void DrawPanel(const Panel& panel);
    static int HitRow(const Panel& panel, const Vec2i& p);

    bool m_open = false;
    Vec2i m_at{};
    Panel m_main;
    std::optional<Panel> m_sub;
    int m_subParent = -1;
};

struct MenuDef
{
    std::string title;
    std::vector<MenuItem> items;
};

// Fixed menu bar at the top of the window.
class MenuBar
{
public:
    static Recti BoundsFor(int screenWidth);

    // Returns the chosen action (> 0) or 0. `menus` are rebuilt by the owner every frame.
    int Update(const Recti& bounds, const std::vector<MenuDef>& menus, bool inputEnabled);
    void Draw(const Recti& bounds, const std::vector<MenuDef>& menus) const;
    bool IsOpen() const { return m_openMenu >= 0; }
    void Close();

private:
    std::vector<Recti> TitleRects(const Recti& bounds, const std::vector<MenuDef>& menus) const;

    int m_openMenu = -1;
    MenuPanels m_panels;
};

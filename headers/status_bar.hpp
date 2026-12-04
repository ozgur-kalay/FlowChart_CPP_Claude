#pragma once

#include "math_types.hpp"

#include <raylib.h>

#include <optional>
#include <string>
#include <vector>

// How one status bar item looks (see StatusBar).
struct StatusItemStyle
{
    int width = 0;                  // text area width; 0 = fit the text
    bool right = false;             // anchored at the right end
    bool menu = false;              // opens a menu: small up-arrow after the text
    bool primary = false;           // darker text (the selection / context slot)
    std::optional<Color> dot;       // small status dot before the text (e.g. snap on / off)
    std::optional<Color> colour;    // text colour override (e.g. saved / save error)
    bool check = false;             // check mark before the text ("Saved")
};

// Bottom status bar (restyled 11d-4). The owner adds items every frame:
//   left items run left to right in FIXED-width slots (nothing shifts as their text changes; long text is cut
//   with "..."), right items run right to left from the right edge; the system message sits just left of them.
// Items given an id are clickable (hover highlight); `menu` items show a small up-arrow (they open a menu).
class StatusBar
{
public:
    static constexpr int kNoId = -1;

    using ItemStyle = StatusItemStyle;

    void Clear();
    void AddItem(std::string text, int id = kNoId, ItemStyle style = {});

    static Recti BoundsFor(int screenWidth, int screenHeight);
    int HitTest(const Recti& bounds, const Vec2i& point) const;
    std::optional<Recti> ItemBounds(const Recti& bounds, int id) const;

    // System message (e.g. "Saved"), left of the right-hand items; empty = none. Set every frame by the owner.
    void SetMessage(std::string text) { m_message = std::move(text); }

    void Draw(const Recti& bounds) const;

private:
    struct Item
    {
        std::string text;
        int id = kNoId;
        ItemStyle style;
    };

    int ContentWidth(const Item& item) const; // text area + dot / check / arrow
    std::vector<Recti> LayoutItems(const Recti& bounds) const;

    std::vector<Item> m_items;
    std::string m_message;
};

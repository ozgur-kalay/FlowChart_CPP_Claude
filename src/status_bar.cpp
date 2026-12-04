#include "status_bar.hpp"

#include "constants/colour_constants.hpp"
#include "constants/ui_constants.hpp"
#include "raylib_convert.hpp"
#include "text/font_cache.hpp"

#include <algorithm>

using namespace UiConstants;

namespace
{
    int TextW(const std::string& s) { return FontCache::GetInstance().MeasureWidth(s, kStatusBarFontSize); }

    std::string Fit(const std::string& s, int maxWidth)
    {
        if (TextW(s) <= maxWidth)
            return s;
        std::string out = s;
        while (!out.empty() && TextW(out + "...") > maxWidth)
            out.pop_back();
        return out + "...";
    }

    constexpr int kDotW = 12;   // dot + gap
    constexpr int kCheckW = 14; // check mark + gap
    constexpr int kArrowW = 12; // gap + up-arrow
}

void StatusBar::Clear()
{
    m_items.clear();
}

void StatusBar::AddItem(std::string text, int id, ItemStyle style)
{
    m_items.push_back({ std::move(text), id, style });
}

Recti StatusBar::BoundsFor(int screenWidth, int screenHeight)
{
    return { 0, screenHeight - kStatusBarHeight, screenWidth, kStatusBarHeight };
}

int StatusBar::ContentWidth(const Item& item) const
{
    const int text = item.style.width > 0 ? item.style.width : TextW(item.text);
    return text + (item.style.dot ? kDotW : 0) + (item.style.check ? kCheckW : 0) + (item.style.menu ? kArrowW : 0);
}

std::vector<Recti> StatusBar::LayoutItems(const Recti& bounds) const
{
    // Each slot = content + padding on both sides; separators sit on the slot edges.
    std::vector<Recti> rects(m_items.size());
    int left = bounds.x, right = bounds.Right();
    for (size_t i = 0; i < m_items.size(); ++i)
    {
        const int w = ContentWidth(m_items[i]) + 2 * kStatusBarPaddingX;
        if (m_items[i].style.right)
        {
            right -= w;
            rects[i] = { right, bounds.y + 1, w, bounds.height - 1 };
        }
        else
        {
            rects[i] = { left, bounds.y + 1, w, bounds.height - 1 };
            left += w;
        }
    }
    return rects;
}

int StatusBar::HitTest(const Recti& bounds, const Vec2i& point) const
{
    const std::vector<Recti> rects = LayoutItems(bounds);
    for (size_t i = 0; i < m_items.size(); ++i)
        if (m_items[i].id != kNoId && rects[i].Contains(point))
            return m_items[i].id;
    return kNoId;
}

std::optional<Recti> StatusBar::ItemBounds(const Recti& bounds, int id) const
{
    const std::vector<Recti> rects = LayoutItems(bounds);
    for (size_t i = 0; i < m_items.size(); ++i)
        if (m_items[i].id == id)
            return rects[i];
    return std::nullopt;
}

void StatusBar::Draw(const Recti& bounds) const
{
    using namespace ColourConstants;
    FontCache& fonts = FontCache::GetInstance();
    DrawRectangle(bounds.x, bounds.y, bounds.width, bounds.height, kMenuBarBackground);
    DrawRectangle(bounds.x, bounds.y, bounds.width, 1, kMenuBarBottomLine);

    const std::vector<Recti> rects = LayoutItems(bounds);
    const Vec2i mouse = MouseScreenPosition();
    const int textY = bounds.y + (bounds.height - kStatusBarFontSize) / 2 - 1;
    const int cy = bounds.y + bounds.height / 2;
    int rightStart = bounds.Right();

    for (size_t i = 0; i < m_items.size(); ++i)
    {
        const Item& item = m_items[i];
        const Recti& r = rects[i];
        if (item.style.right)
            rightStart = std::min(rightStart, r.x);
        if (item.id != kNoId && r.Contains(mouse))
            DrawRectangle(r.x, r.y, r.width, r.height, kMenuSeparator);
        // Separator on the inner edge of each slot.
        const int sepX = item.style.right ? r.x : r.Right() - 1;
        DrawRectangle(sepX, bounds.y + 5, 1, bounds.height - 10, kMenuBorder);

        int x = r.x + kStatusBarPaddingX;
        if (item.style.dot)
        {
            DrawCircle(x + 3, cy, 3.5f, *item.style.dot);
            x += kDotW;
        }
        const Color c = item.style.colour ? *item.style.colour : item.style.primary ? kMenuText : kMenuShortcutText;
        if (item.style.check)
        {
            DrawLineEx(ToVector2({ x, cy }), ToVector2({ x + 3, cy + 3 }), 1.6f, c);
            DrawLineEx(ToVector2({ x + 3, cy + 3 }), ToVector2({ x + 9, cy - 4 }), 1.6f, c);
            x += kCheckW;
        }
        const int textW = item.style.width > 0 ? item.style.width : TextW(item.text);
        fonts.DrawLine(Fit(item.text, textW), { x, textY }, kStatusBarFontSize, c);
        if (item.style.menu) // small up-arrow: opens a menu (above the bar)
        {
            const int ax = x + std::min(textW, TextW(item.text)) + 8;
            DrawTriangle(ToVector2({ ax - 3, cy + 2 }), ToVector2({ ax + 3, cy + 2 }), ToVector2({ ax, cy - 2 }),
                         kMenuShortcutText);
        }
    }

    if (!m_message.empty()) // system message, just left of the right-hand items
    {
        const int w = TextW(m_message);
        fonts.DrawLine(m_message, { rightStart - kStatusBarPaddingX - w, textY }, kStatusBarFontSize, kStatusBarMessage);
    }
}

#include "help_window.hpp"

#include "confirm_dialog.hpp"
#include "constants/colour_constants.hpp"
#include "constants/ui_constants.hpp"
#include "raylib_convert.hpp"
#include "shortcuts.hpp"
#include "text/font_cache.hpp"

#include <raylib.h>

#include <algorithm>
#include <string>
#include <vector>

using namespace UiConstants;
namespace cc = ColourConstants;

namespace
{
    const char* const kTabNames[] = { "Keyboard shortcuts", "How to use" };

    // How to use: short sections, a few lines each.
    struct GuideSection
    {
        const char* title;
        const char* text;
    };
    const GuideSection kGuide[] = {
        { "Projects and charts",
          "A project is a folder of charts, and it can live anywhere. On the start screen: New project asks for "
          "a name and a location; Import project adds one you already have; Scan folder adds every project in a "
          "folder. Right-click a project to remove it from the list (the files stay) or delete it (Recycle Bin). "
          "Each chart is a tab: right-click a tab to rename or delete it. Deleted charts go to the project's Bin "
          "(Chart > Bin) and can be restored. Everything saves by itself." },
        { "Objects",
          "Pick a tool on the toolbar (Node, Junction, Question, Group, Text, Note) and click the canvas, or "
          "right-click the canvas > Add here. Drag an object to move it, drag its handles to resize it. Lock an "
          "object (Ctrl+L) to stop it moving by accident." },
        { "Connectors",
          "Move the mouse to an object's edge: the pivot dots show, and the one you'd get is drawn bigger. Drag "
          "from there to another object (or empty space) to draw a connector. Drag a connector's end to move it, "
          "or its middle to bend it. Right-click a connector to add a label. The first two lines leaving a "
          "Question are labelled YES and NO for you." },
        { "Groups",
          "Draw a group with the Group tool around objects, or select objects and press Ctrl+G. A group moves "
          "with everything inside it. Drag an object into a group to add it, or right-click > Remove from group. "
          "Ungroup keeps the contents; deleting a group asks what to do with them." },
        { "Stacking order",
          "Objects and connectors stack in the order they were made: newer ones sit on top. A group's contents "
          "stay with their group, so a group in front covers another group completely. A connector always sits "
          "above the two objects it joins. Use Arrange (or Ctrl+] and Ctrl+[) to bring things forward or send "
          "them back." },
        { "Text and styling",
          "Double-click an object (or select it and press Enter) to type. The style toolbar sets fill, outline, "
          "line width, font, size, bold / italic / underline and alignment, for the selected objects or for the "
          "selected text while typing. A word can have its own font and size." },
        { "Copy and paste",
          "Ctrl+C / Ctrl+X / Ctrl+V copy, cut and paste the selection with all its styling. Ctrl+V lands one grid "
          "step from the original; right-click > Paste here lands at the mouse and joins the group there. "
          "Ctrl+D duplicates. Copies paste into any chart, in any project, until the app closes." },
        { "Settings",
          "File > Settings (Ctrl+,) holds this project's options: grid, snap, default colours, fonts and line "
          "widths. Changes preview straight away; Save keeps them. Each item has its own reset arrow, and you can "
          "import the settings of another project." },
    };

    void Text(const std::string& s, int x, int y, Color c, int size = kHelpFontSize, FontFace face = FontFace::Regular)
    {
        FontCache::GetInstance().DrawLine(s, { x, y }, size, c, face);
    }

    int TextW(const std::string& s, int size = kHelpFontSize, FontFace face = FontFace::Regular)
    {
        return FontCache::GetInstance().MeasureWidth(s, size, face);
    }

    std::vector<std::string> Wrap(const std::string& s, int width)
    {
        std::vector<std::string> lines;
        std::string line;
        size_t i = 0;
        while (i <= s.size())
        {
            size_t j = s.find(' ', i);
            if (j == std::string::npos)
                j = s.size();
            const std::string word = s.substr(i, j - i);
            const std::string candidate = line.empty() ? word : line + " " + word;
            if (!line.empty() && TextW(candidate) > width)
            {
                lines.push_back(line);
                line = word;
            }
            else
                line = candidate;
            i = j + 1;
        }
        if (!line.empty())
            lines.push_back(line);
        return lines;
    }

    // Keys drawn as small boxes; "Ctrl+B  I  U" = three boxes (two spaces separate them).
    int DrawKeys(const std::string& keys, int right, int y)
    {
        std::vector<std::string> parts;
        size_t start = 0;
        while (start < keys.size())
        {
            size_t end = keys.find("  ", start);
            if (end == std::string::npos)
                end = keys.size();
            parts.push_back(keys.substr(start, end - start));
            start = end + 2;
        }
        int x = right;
        for (auto it = parts.rbegin(); it != parts.rend(); ++it)
        {
            const int w = TextW(*it, kHelpKeySize) + 2 * kHelpKeyPadX;
            x -= w;
            const Recti box{ x, y + 2, w, kHelpRowH - 4 };
            DrawRectangle(box.x, box.y, box.width, box.height, cc::kMenuBarBackground);
            DrawRectangleLines(box.x, box.y, box.width, box.height, cc::kMenuBorder);
            Text(*it, x + kHelpKeyPadX, y + (kHelpRowH - kHelpKeySize) / 2, cc::kMenuText, kHelpKeySize);
            x -= 4;
        }
        return x;
    }
}

void HelpWindow::Open(Tab tab)
{
    m_open = true;
    m_tab = tab;
    m_scroll = 0;
    m_dragging = false;
}

Recti HelpWindow::Box() const
{
    const int w = std::min(kHelpWidth, GetScreenWidth() - 2 * kHelpScreenMargin);
    const int h = std::min(kHelpHeight, GetScreenHeight() - 2 * kHelpScreenMargin);
    int x = (GetScreenWidth() - w) / 2, y = (GetScreenHeight() - h) / 2;
    if (m_moved)
    {
        x = m_pos.x;
        y = m_pos.y;
    }
    x = std::clamp(x, 0, std::max(0, GetScreenWidth() - w));
    y = std::clamp(y, 0, std::max(0, GetScreenHeight() - h));
    return { x, y, w, h };
}

Recti HelpWindow::HeaderRect() const
{
    const Recti b = Box();
    return { b.x, b.y, b.width, kHelpHeaderH };
}

Recti HelpWindow::CloseRect() const
{
    const Recti b = Box();
    return { b.Right() - kHelpPad - kHelpCloseSize, b.y + (kHelpHeaderH - kHelpCloseSize) / 2, kHelpCloseSize,
             kHelpCloseSize };
}

Recti HelpWindow::TabRect(int index) const
{
    const Recti b = Box();
    int x = b.x + kHelpPad;
    for (int i = 0; i < index; ++i)
        x += TextW(kTabNames[i]) + 2 * kHelpPad;
    return { x, b.y + kHelpHeaderH, TextW(kTabNames[index]) + 2 * kHelpPad, kHelpTabH };
}

Recti HelpWindow::BodyRect() const
{
    const Recti b = Box();
    const int top = b.y + kHelpHeaderH + kHelpTabH + 1;
    return { b.x, top, b.width, b.Bottom() - top };
}

int HelpWindow::ContentHeight() const
{
    if (m_tab == Tab::Shortcuts)
    {
        const int n = static_cast<int>(std::size(Shortcuts::kTable));
        int tallest = 0;
        for (int col = 0; col < 2; ++col)
        {
            int h = kHelpPad / 2;
            const char* group = "";
            for (int i = col == 0 ? 0 : Shortcuts::kSecondColumnStart; i < (col == 0 ? Shortcuts::kSecondColumnStart : n); ++i)
            {
                if (std::string(Shortcuts::kTable[i].group) != group)
                {
                    group = Shortcuts::kTable[i].group;
                    h += 6 + kHelpRowH;
                }
                h += kHelpRowH;
            }
            tallest = std::max(tallest, h + kHelpPad);
        }
        return tallest;
    }
    const int width = BodyRect().width - 2 * kHelpPad;
    int h = kHelpPad;
    // (How to use)
    for (const GuideSection& s : kGuide)
        h += kHelpGroupSize + 8 + static_cast<int>(Wrap(s.text, width).size()) * kHelpRowH + kHelpPad;
    return h;
}

void HelpWindow::Update()
{
    if (!m_open)
        return;
    const Vec2i mouse = MouseScreenPosition();

    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_F1))
    {
        m_open = false;
        return;
    }

    if (m_dragging)
    {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT))
        {
            m_pos = { mouse.x - m_dragOffset.x, mouse.y - m_dragOffset.y };
            m_moved = true;
        }
        else
            m_dragging = false;
        return;
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        if (CloseRect().Contains(mouse))
        {
            m_open = false;
            return;
        }
        for (int i = 0; i < 2; ++i)
            if (TabRect(i).Contains(mouse))
            {
                m_tab = static_cast<Tab>(i);
                m_scroll = 0;
                return;
            }
        if (HeaderRect().Contains(mouse))
        {
            const Recti b = Box();
            m_dragging = true;
            m_dragOffset = { mouse.x - b.x, mouse.y - b.y };
        }
    }

    if (const float wheel = GetMouseWheelMove(); wheel != 0.0f && BodyRect().Contains(mouse)) // sign only
    {
        const int maxScroll = std::max(0, ContentHeight() - BodyRect().height);
        m_scroll = std::clamp(m_scroll + (wheel > 0.0f ? -kHelpWheelPx : kHelpWheelPx), 0, maxScroll);
    }
}

void HelpWindow::Draw() const
{
    if (!m_open)
        return;
    const Recti b = Box();
    const Vec2i mouse = MouseScreenPosition();
    DrawModalBox(b);

    // Header
    if (m_dragging || (HeaderRect().Contains(mouse) && !CloseRect().Contains(mouse)))
        DrawRectangle(b.x + 1, b.y + 1, b.width - 2, kHelpHeaderH - 1, cc::kMenuBarBackground);
    Text("Help", b.x + kHelpPad, b.y + (kHelpHeaderH - kHelpTitleSize) / 2 - 1, cc::kMenuText, kHelpTitleSize,
         FontFace::Bold);
    const Recti close = CloseRect();
    if (close.Contains(mouse))
        DrawRectangle(close.x, close.y, close.width, close.height, cc::kMenuSeparator);
    const int m = 7;
    DrawLine(close.x + m, close.y + m, close.Right() - m, close.Bottom() - m, cc::kMenuText);
    DrawLine(close.Right() - m, close.y + m, close.x + m, close.Bottom() - m, cc::kMenuText);

    // Tabs
    for (int i = 0; i < 2; ++i)
    {
        const Recti t = TabRect(i);
        const bool active = static_cast<int>(m_tab) == i;
        Text(kTabNames[i], t.x + kHelpPad, t.y + (t.height - kHelpFontSize) / 2 - 1,
             active ? cc::kMenuAccentText : cc::kMenuShortcutText);
        if (active)
            DrawRectangle(t.x, t.Bottom() - 2, t.width, 2, cc::kMenuAccentText);
    }
    const Recti body = BodyRect();
    DrawRectangle(b.x, body.y - 1, b.width, 1, cc::kMenuSeparator);

    BeginScissorMode(body.x, body.y, body.width, body.height - 1);
    if (m_tab == Tab::Shortcuts)
    {
        const int colW = (body.width - 3 * kHelpPad) / 2;
        const int n = static_cast<int>(std::size(Shortcuts::kTable));
        for (int col = 0; col < 2; ++col)
        {
            const int x = body.x + kHelpPad + col * (colW + kHelpPad);
            int y = body.y + kHelpPad / 2 - m_scroll;
            const int from = col == 0 ? 0 : Shortcuts::kSecondColumnStart;
            const int to = col == 0 ? Shortcuts::kSecondColumnStart : n;
            const char* group = "";
            for (int i = from; i < to; ++i)
            {
                const Shortcuts::Entry& e = Shortcuts::kTable[i];
                if (std::string(e.group) != group)
                {
                    group = e.group;
                    y += 6;
                    Text(group, x, y + (kHelpRowH - kHelpGroupSize) / 2, cc::kMenuShortcutText, kHelpGroupSize,
                         FontFace::Bold);
                    y += kHelpRowH;
                }
                const int keysLeft = DrawKeys(e.keys, x + colW, y);
                std::string action = e.action;
                while (action.size() > 3 && TextW(action) > keysLeft - x - 8)
                    action = action.substr(0, action.size() - 4) + "...";
                Text(action, x, y + (kHelpRowH - kHelpFontSize) / 2, cc::kMenuText);
                DrawLine(x, y + kHelpRowH - 1, x + colW, y + kHelpRowH - 1, cc::kMenuSeparator);
                y += kHelpRowH;
            }
        }
    }
    else
    {
        const int x = body.x + kHelpPad;
        const int width = body.width - 2 * kHelpPad;
        int y = body.y + kHelpPad - m_scroll;
        for (const GuideSection& s : kGuide)
        {
            Text(s.title, x, y, cc::kMenuText, kHelpGroupSize, FontFace::Bold);
            y += kHelpGroupSize + 8;
            for (const std::string& line : Wrap(s.text, width))
            {
                Text(line, x, y + (kHelpRowH - kHelpFontSize) / 2, cc::kMenuText);
                y += kHelpRowH;
            }
            y += kHelpPad;
        }
    }
    // Scroll bar (either tab) when the content is taller than the window.
    if (const int maxScroll = std::max(0, ContentHeight() - body.height); maxScroll > 0)
    {
        const int trackH = body.height - 8;
        const int thumbH = std::max(30, trackH * body.height / ContentHeight());
        const int thumbY = body.y + 4 + (trackH - thumbH) * std::min(m_scroll, maxScroll) / maxScroll;
        DrawRectangle(body.Right() - 6, thumbY, 3, thumbH, cc::kMenuBorder);
    }
    EndScissorMode();
}

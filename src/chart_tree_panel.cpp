#include "chart_tree_panel.hpp"

#include "canvas/connector_geometry.hpp"
#include "constants/colour_constants.hpp"
#include "constants/text_constants.hpp"
#include "constants/ui_constants.hpp"
#include "document/workspace.hpp"
#include "raylib_convert.hpp"
#include "text/font_cache.hpp"

#include <raylib.h>

#include <algorithm>
#include <cctype>
#include <map>

using namespace UiConstants;

namespace
{
    std::string Lower(std::string s)
    {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }

    // First line of a text, trimmed and cut.
    std::string FirstLine(const std::string& text)
    {
        std::string line = text.substr(0, text.find('\n'));
        const auto first = line.find_first_not_of(' ');
        if (first == std::string::npos)
            return {};
        line = line.substr(first);
        while (!line.empty() && line.back() == ' ')
            line.pop_back();
        if (static_cast<int>(line.size()) > kTreeMaxNameChars)
            line = line.substr(0, static_cast<size_t>(kTreeMaxNameChars));
        return line;
    }

    // Row key: object ids positive, connector ids negative (one id space per chart, but kept apart anyway).
    int KeyOf(const ChartTreePanel::Row& r) { return r.kind == ChartTreePanel::Row::Kind::Connector ? -r.id : r.id; }

    std::string Fit(const std::string& s, int maxWidth)
    {
        FontCache& fonts = FontCache::GetInstance();
        if (fonts.MeasureWidth(s, kPanelFontSize) <= maxWidth)
            return s;
        std::string out = s;
        while (!out.empty() && fonts.MeasureWidth(out + "...", kPanelFontSize) > maxWidth)
            out.pop_back();
        return out + "...";
    }

    // Small drawn icons per object type (no icon font needed).
    void DrawIcon(const ChartTreePanel::Row& row, int x, int cy, Color c)
    {
        constexpr int s = kTreeIconSize;
        const int y = cy - s / 2;
        if (row.kind == ChartTreePanel::Row::Kind::Connector)
        {
            DrawLineEx(ToVector2({ x + 1, cy }), ToVector2({ x + s - 4, cy }), 1.5f, c);
            DrawTriangle(ToVector2({ x + s - 5, cy - 4 }), ToVector2({ x + s - 5, cy + 4 }), ToVector2({ x + s, cy }), c);
            return;
        }
        switch (row.shape)
        {
        case ObjectKind::Node:
            DrawRectangleLines(x, y + 2, s, s - 4, c);
            break;
        case ObjectKind::Junction:
            DrawCircleLines(x + s / 2, cy, static_cast<float>(s) / 2.0f - 1.0f, c);
            break;
        case ObjectKind::Question:
            DrawCircleLines(x + s / 2, cy, static_cast<float>(s) / 2.0f - 1.0f, c);
            FontCache::GetInstance().DrawLine("?", { x + s / 2 - 3, cy - 6 }, 11, c, FontFace::Bold);
            break;
        case ObjectKind::Group:
            DrawRectangleLines(x, y, s, s, c);
            DrawRectangle(x, y, s, 4, c);
            break;
        case ObjectKind::Text:
            FontCache::GetInstance().DrawLine("T", { x + 2, y - 1 }, s + 2, c, FontFace::Bold);
            break;
        case ObjectKind::Note:
            DrawRectangleLines(x, y, s, s, c);
            DrawTriangle(ToVector2({ x + s - 5, y + s }), ToVector2({ x + s, y + s }), ToVector2({ x + s, y + s - 5 }), c);
            break;
        }
    }

    void DrawLock(int x, int cy, Color c)
    {
        DrawRectangle(x, cy - 1, 9, 7, c);
        DrawRectangleLines(x + 2, cy - 5, 5, 6, c);
    }
}

// ---------------------------------------------------------------------------------------------
// Rows
// ---------------------------------------------------------------------------------------------

const char* ChartTreePanel::TypeName(ObjectKind shape)
{
    switch (shape)
    {
    case ObjectKind::Node: return "Node";
    case ObjectKind::Junction: return "Junction";
    case ObjectKind::Question: return "Question";
    case ObjectKind::Group: return "Group";
    case ObjectKind::Text: return "Text";
    case ObjectKind::Note: return "Note";
    }
    return "Object";
}

std::string ChartTreePanel::NodeName(const Node& node)
{
    const std::string line = FirstLine(IsGroup(node.shape) ? node.title.text : node.body.text);
    return line.empty() ? std::string("(empty ") + TypeName(node.shape) + ")" : line;
}

std::string ChartTreePanel::ConnectorName(const Document& doc, int connectorId)
{
    const Connector* c = doc.FindConnector(connectorId);
    if (!c)
        return {};
    const auto endName = [&](const ConnectorEnd& e) -> std::string {
        if (e.Attached())
            if (const Node* n = doc.FindNode(e.nodeId))
                return NodeName(*n);
        return "(free)";
    };
    std::string name = endName(c->start) + " -> " + endName(c->end); // the font is ASCII only: no arrow glyph
    if (!c->labels.empty())
        if (const std::string label = FirstLine(c->labels.front().text); !label.empty())
            name += " (" + label + ")";
    return name;
}

std::vector<ChartTreePanel::Row> ChartTreePanel::BuildRows(const Document& doc) const
{
    std::vector<Row> rows;
    const std::string filter = Lower(m_filter);
    const auto matches = [&](const std::string& name) { return filter.empty() || Lower(name).find(filter) != std::string::npos; };

    // Children per parent, in creation order (ids grow as objects are made).
    std::map<int, std::vector<const Node*>> children;
    for (const Node& n : doc.Nodes())
        children[doc.FindNode(n.parent) ? n.parent : 0].push_back(&n);
    for (auto& [parent, list] : children)
        std::sort(list.begin(), list.end(), [](const Node* a, const Node* b) { return a->id < b->id; });

    const auto makeRow = [&](const Node& n, int depth) {
        Row r{ Row::Kind::Object, n.id, depth, NodeName(n), n.shape, n.locked };
        const auto it = children.find(n.id);
        r.hasChildren = IsGroup(n.shape) && it != children.end() && !it->second.empty();
        r.collapsed = r.hasChildren && m_collapsed.count(n.id) > 0;
        return r;
    };

    if (filter.empty())
    {
        // Depth-first: a group, then (unless folded) its contents.
        const auto add = [&](auto&& self, int parent, int depth) -> void {
            const auto it = children.find(parent);
            if (it == children.end())
                return;
            for (const Node* n : it->second)
            {
                rows.push_back(makeRow(*n, depth));
                if (IsGroup(n->shape) && !m_collapsed.count(n->id))
                    self(self, n->id, depth + 1);
            }
        };
        add(add, 0, 0);
    }
    else
    {
        // Filtering: a flat list of the matching objects, in creation order.
        std::vector<const Node*> all;
        for (const Node& n : doc.Nodes())
            all.push_back(&n);
        std::sort(all.begin(), all.end(), [](const Node* a, const Node* b) { return a->id < b->id; });
        for (const Node* n : all)
            if (matches(NodeName(*n)))
            {
                Row r = makeRow(*n, 0);
                r.hasChildren = false; // no folding in the flat list
                rows.push_back(r);
            }
    }

    std::vector<const Connector*> connectors;
    for (const Connector& c : doc.Connectors())
        if (matches(ConnectorName(doc, c.id)))
            connectors.push_back(&c);
    std::sort(connectors.begin(), connectors.end(), [](const Connector* a, const Connector* b) { return a->id < b->id; });
    if (!connectors.empty())
    {
        rows.push_back({ Row::Kind::Heading, 0, 0, "Connectors" });
        for (const Connector* c : connectors)
            rows.push_back({ Row::Kind::Connector, c->id, 0, ConnectorName(doc, c->id) });
    }
    return rows;
}

// ---------------------------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------------------------

Recti ChartTreePanel::FilterRect(const Recti& content) const
{
    return { content.x + kPanelPad, content.y + kPanelPad, content.width - 2 * kPanelPad, kTreeFilterHeight };
}

Recti ChartTreePanel::ListRect(const Recti& content) const
{
    const int top = FilterRect(content).Bottom() + kPanelPad;
    return { content.x, top, content.width, FooterRect(content).y - top };
}

Recti ChartTreePanel::FooterRect(const Recti& content) const
{
    return { content.x, content.Bottom() - kTreeFooterHeight, content.width, kTreeFooterHeight };
}

// ---------------------------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------------------------

void ChartTreePanel::Click(Document& doc, const std::vector<Row>& rows, int index, bool doubleClick)
{
    const Row& row = rows[static_cast<size_t>(index)];
    const bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
    const bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    const auto selectRow = [&](const Row& r) {
        if (r.kind == Row::Kind::Connector)
            doc.SelectConnector(r.id);
        else if (r.kind == Row::Kind::Object)
            doc.Select(r.id);
    };

    if (shift && !doubleClick && m_anchor != 0)
    {
        // Range: every row between the anchor and this one.
        int from = -1;
        for (int i = 0; i < static_cast<int>(rows.size()); ++i)
            if (rows[static_cast<size_t>(i)].kind != Row::Kind::Heading && KeyOf(rows[static_cast<size_t>(i)]) == m_anchor)
                from = i;
        if (from >= 0)
        {
            doc.ClearSelection();
            for (int i = std::min(from, index); i <= std::max(from, index); ++i)
                selectRow(rows[static_cast<size_t>(i)]);
            return;
        }
    }
    if (ctrl && !doubleClick)
    {
        if (row.kind == Row::Kind::Connector)
            doc.IsConnectorSelected(row.id) ? doc.DeselectConnector(row.id) : doc.SelectConnector(row.id);
        else
            doc.IsSelected(row.id) ? doc.Deselect(row.id) : doc.Select(row.id);
    }
    else
    {
        doc.ClearSelection();
        selectRow(row);
    }
    m_anchor = KeyOf(row);

    if (doubleClick)
    {
        // Centre the view on it, keeping the zoom.
        Recti world{};
        if (row.kind == Row::Kind::Object)
        {
            if (const Node* n = doc.FindNode(row.id))
                world = n->rect;
        }
        else if (const Connector* c = doc.FindConnector(row.id))
        {
            const std::vector<Vec2i> path = ConnectorGeometry::Path(doc, *c);
            if (!path.empty())
            {
                int x0 = path[0].x, y0 = path[0].y, x1 = x0, y1 = y0;
                for (const Vec2i& p : path)
                {
                    x0 = std::min(x0, p.x), y0 = std::min(y0, p.y);
                    x1 = std::max(x1, p.x), y1 = std::max(y1, p.y);
                }
                world = { x0, y0, x1 - x0, y1 - y0 };
            }
        }
        CanvasCamera& camera = doc.Camera();
        camera.SetState({ world.x + world.width / 2, world.y + world.height / 2 }, camera.ZoomPercent());
    }
    // The canvas selection changed because of us: don't jump the list.
    m_seenSelection = doc.Selection();
    m_seenConnectors = doc.SelectedConnectors();
}

void ChartTreePanel::FollowCanvasSelection(const Document& doc, const Recti& list)
{
    if (doc.Uid() != m_seenChart) // another chart: start at the top
    {
        m_seenChart = doc.Uid();
        m_scroll = 0;
        m_anchor = 0;
        m_seenSelection = doc.Selection();
        m_seenConnectors = doc.SelectedConnectors();
        return;
    }
    if (doc.Selection() == m_seenSelection && doc.SelectedConnectors() == m_seenConnectors)
        return;
    m_seenSelection = doc.Selection();
    m_seenConnectors = doc.SelectedConnectors();

    // Show the first selected object: open the groups around it, then scroll it into view.
    int key = 0;
    if (!doc.Selection().empty())
    {
        key = doc.Selection().front();
        for (const Node* n = doc.FindNode(key); n && n->parent; n = doc.FindNode(n->parent))
            m_collapsed.erase(n->parent);
    }
    else if (!doc.SelectedConnectors().empty())
        key = -doc.SelectedConnectors().front();
    if (key == 0)
        return;
    const std::vector<Row> rows = BuildRows(doc);
    for (int i = 0; i < static_cast<int>(rows.size()); ++i)
        if (rows[static_cast<size_t>(i)].kind != Row::Kind::Heading && KeyOf(rows[static_cast<size_t>(i)]) == key)
        {
            const int top = i * kTreeRowHeight;
            if (top < m_scroll)
                m_scroll = top;
            if (top + kTreeRowHeight > m_scroll + list.height)
                m_scroll = top + kTreeRowHeight - list.height;
            break;
        }
}

void ChartTreePanel::Update(const Recti& content, bool inputEnabled)
{
    ++m_frame;
    Document* doc = Workspace::GetInstance().ActiveDocument();
    if (!doc)
        return;
    const Recti filter = FilterRect(content), list = ListRect(content);
    FollowCanvasSelection(*doc, list);
    const std::vector<Row> rows = BuildRows(*doc);
    const int total = static_cast<int>(rows.size()) * kTreeRowHeight;
    const int maxScroll = std::max(0, total - list.height);
    m_scroll = std::clamp(m_scroll, 0, maxScroll);
    if (!inputEnabled)
        return;

    // ---- Filter box ----
    if (m_filterFocus)
    {
        bool changed = false;
        for (int c = GetCharPressed(); c > 0; c = GetCharPressed())
            if (c >= 32 && c <= 126 && static_cast<int>(m_filter.size()) < kTreeMaxFilter)
            {
                m_filter.push_back(static_cast<char>(c));
                changed = true;
            }
        if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !m_filter.empty())
        {
            m_filter.pop_back();
            changed = true;
        }
        if (IsKeyPressed(KEY_ESCAPE)) // clear, then leave the box
        {
            if (m_filter.empty())
                m_filterFocus = false;
            m_filter.clear();
            changed = true;
        }
        if (changed)
        {
            m_scroll = 0;
            m_frame = 0;
        }
    }

    // ---- Mouse ----
    const Vec2i mouse = MouseScreenPosition();
    if (list.Contains(mouse))
        if (const float wheel = GetMouseWheelMove(); wheel != 0.0f)
            m_scroll = std::clamp(m_scroll - static_cast<int>(wheel) * kTreeWheelRows * kTreeRowHeight, 0, maxScroll);

    const Recti track{ list.Right() - kTreeScrollbarW, list.y, kTreeScrollbarW, list.height };
    const int thumbH = total > 0 ? std::max(kTreeRowHeight, list.height * list.height / std::max(total, 1)) : list.height;
    const int thumbY = maxScroll > 0 ? track.y + (track.height - thumbH) * m_scroll / maxScroll : track.y;
    if (m_dragThumb)
    {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && track.height > thumbH)
            m_scroll = std::clamp((mouse.y - m_dragOffset - track.y) * maxScroll / (track.height - thumbH), 0, maxScroll);
        else
            m_dragThumb = false;
        return;
    }
    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        return;

    m_filterFocus = filter.Contains(mouse);
    if (m_filterFocus)
    {
        m_frame = 0;
        return;
    }
    if (maxScroll > 0 && track.Contains(mouse))
    {
        m_dragThumb = true;
        m_dragOffset = (mouse.y >= thumbY && mouse.y < thumbY + thumbH) ? mouse.y - thumbY : thumbH / 2;
        return;
    }
    if (!list.Contains(mouse))
        return;
    const int index = (mouse.y - list.y + m_scroll) / kTreeRowHeight;
    if (index < 0 || index >= static_cast<int>(rows.size()))
    {
        doc->ClearSelection(); // empty space below the rows
        return;
    }
    const Row& row = rows[static_cast<size_t>(index)];
    if (row.kind == Row::Kind::Heading)
        return;

    // The fold arrow of a group.
    const int arrowX = list.x + kPanelPad + row.depth * kTreeIndent;
    if (row.hasChildren && mouse.x < arrowX + kTreeIndent)
    {
        if (row.collapsed)
            m_collapsed.erase(row.id);
        else
            m_collapsed.insert(row.id);
        return;
    }

    const int key = KeyOf(row);
    const bool doubleClick = key == m_lastClickKey && m_frame - m_lastClickFrame <= TextConstants::kDoubleClickFrames;
    m_lastClickKey = key;
    m_lastClickFrame = doubleClick ? -1000 : m_frame;
    Click(*doc, rows, index, doubleClick);
}

// ---------------------------------------------------------------------------------------------
// Draw
// ---------------------------------------------------------------------------------------------

void ChartTreePanel::Draw(const Recti& content) const
{
    using namespace ColourConstants;
    FontCache& fonts = FontCache::GetInstance();
    const Document* doc = Workspace::GetInstance().ActiveDocument();
    const Recti filter = FilterRect(content), list = ListRect(content);

    // Filter box.
    DrawRectangle(filter.x, filter.y, filter.width, filter.height, kTextInputBackground);
    DrawRectangleLinesEx(ToRectangle(filter), 1.0f, m_filterFocus ? kMenuAccentText : kMenuBorder);
    const int ty = filter.y + (filter.height - kPanelFontSize) / 2 - 1;
    if (m_filter.empty() && !m_filterFocus)
        fonts.DrawLine("Filter", { filter.x + kPanelPad, ty }, kPanelFontSize, kMenuDisabledText);
    else
        fonts.DrawLine(m_filter, { filter.x + kPanelPad, ty }, kPanelFontSize, kMenuText);
    if (m_filterFocus && (m_frame / TextConstants::kCaretBlinkFrames) % 2 == 0)
        DrawRectangle(filter.x + kPanelPad + fonts.MeasureWidth(m_filter, kPanelFontSize), ty, 1, kPanelFontSize, kMenuText);

    if (!doc)
        return;
    const std::vector<Row> rows = BuildRows(*doc);
    const int total = static_cast<int>(rows.size()) * kTreeRowHeight;
    const bool scrollbar = total > list.height;
    const int rowW = list.width - (scrollbar ? kTreeScrollbarW : 0);
    const Vec2i mouse = MouseScreenPosition();

    if (rows.empty())
        fonts.DrawLine(m_filter.empty() ? "This chart is empty" : "Nothing matches", { list.x + kPanelPad, list.y + 6 },
                       kPanelFontSize, kMenuShortcutText);

    BeginScissorMode(list.x, list.y, list.width, list.height);
    for (int i = 0; i < static_cast<int>(rows.size()); ++i)
    {
        const int y = list.y + i * kTreeRowHeight - m_scroll;
        if (y + kTreeRowHeight < list.y || y > list.Bottom())
            continue;
        const Row& row = rows[static_cast<size_t>(i)];
        const int cy = y + kTreeRowHeight / 2;
        const int ty2 = cy - kPanelFontSize / 2 - 1;
        if (row.kind == Row::Kind::Heading)
        {
            DrawRectangle(list.x + kPanelPad, y + 2, rowW - 2 * kPanelPad, 1, kMenuSeparator);
            fonts.DrawLine(row.name, { list.x + kPanelPad, ty2 + 2 }, kPanelFontSize - 1, kMenuShortcutText, FontFace::Bold);
            continue;
        }
        const bool selected = row.kind == Row::Kind::Connector ? doc->IsConnectorSelected(row.id) : doc->IsSelected(row.id);
        const bool hover = !m_dragThumb && list.Contains(mouse) && mouse.y >= y && mouse.y < y + kTreeRowHeight &&
                           mouse.x < list.x + rowW;
        if (selected)
            DrawRectangle(list.x, y, rowW, kTreeRowHeight, kMenuAccentFill);
        else if (hover)
            DrawRectangle(list.x, y, rowW, kTreeRowHeight, kMenuBarBackground);
        const Color text = selected ? kMenuAccentText : kMenuText;
        const bool empty = row.kind == Row::Kind::Object && row.name.rfind("(empty ", 0) == 0;

        int x = list.x + kPanelPad + row.depth * kTreeIndent;
        if (row.hasChildren) // fold arrow
        {
            const int ax = x + 4;
            if (row.collapsed)
                DrawTriangle(ToVector2({ ax, cy - 4 }), ToVector2({ ax, cy + 4 }), ToVector2({ ax + 5, cy }), kMenuShortcutText);
            else
                DrawTriangle(ToVector2({ ax - 1, cy - 2 }), ToVector2({ ax + 4, cy + 3 }), ToVector2({ ax + 9, cy - 2 }), kMenuShortcutText);
        }
        x += kTreeIndent;
        DrawIcon(row, x, cy, selected ? kMenuAccentText : kMenuShortcutText);
        x += kTreeIconSize + 6;
        const int lockW = row.locked ? 16 : 0;
        fonts.DrawLine(Fit(row.name, list.x + rowW - kPanelPad - lockW - x), { x, ty2 }, kPanelFontSize,
                       empty ? kMenuDisabledText : text);
        if (row.locked)
            DrawLock(list.x + rowW - kPanelPad - 10, cy, kMenuShortcutText);
    }
    EndScissorMode();

    // Footer: totals (and how many rows match while filtering).
    {
        const Recti foot = FooterRect(content);
        DrawRectangle(foot.x, foot.y, foot.width, 1, kMenuSeparator);
        const int objects = static_cast<int>(doc->Nodes().size()), links = static_cast<int>(doc->Connectors().size());
        std::string text = std::to_string(objects) + (objects == 1 ? " object, " : " objects, ") + std::to_string(links) +
                           (links == 1 ? " connector" : " connectors");
        if (!m_filter.empty())
        {
            int shown = 0;
            for (const Row& r : rows)
                shown += r.kind == Row::Kind::Heading ? 0 : 1;
            text = std::to_string(shown) + " of " + std::to_string(objects + links) + " shown";
        }
        fonts.DrawLine(Fit(text, foot.width - 2 * kPanelPad), { foot.x + kPanelPad, foot.y + (foot.height - kPanelFontSize) / 2 },
                       kPanelFontSize, kMenuShortcutText);
    }

    if (scrollbar)
    {
        const int maxScroll = total - list.height;
        const Recti track{ list.Right() - kTreeScrollbarW, list.y, kTreeScrollbarW, list.height };
        const int thumbH = std::max(kTreeRowHeight, list.height * list.height / total);
        const int thumbY = track.y + (track.height - thumbH) * m_scroll / std::max(maxScroll, 1);
        DrawRectangle(track.x, track.y, track.width, track.height, kMenuSeparator);
        DrawRectangle(track.x + 2, thumbY + 2, track.width - 4, thumbH - 4, kMenuShortcutText);
    }
}

#include "canvas/node_editor.hpp"

#include "canvas/canvas_camera.hpp"
#include "canvas/clipboard.hpp"
#include "canvas/connector_geometry.hpp"
#include "constants/connector_constants.hpp"
#include "canvas/grid.hpp"
#include "canvas/style.hpp"
#include "settings.hpp"
#include "constants/canvas_constants.hpp"
#include "constants/colour_constants.hpp"
#include "constants/node_constants.hpp"
#include "document/command.hpp"
#include "document/document.hpp"
#include "document/hierarchy.hpp"
#include "document/workspace.hpp"
#include "raylib_convert.hpp"
#include "text/font_cache.hpp"
#include "text/text_layout.hpp"

#include <raylib.h>

#include <algorithm>
#include <climits>
#include <cstdlib>

using namespace NodeConstants;

namespace
{
    bool CtrlDown()  { return IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL); }
    bool ShiftDown() { return IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT); }

    Recti ScreenRect(const CanvasCamera& camera, const Recti& world)
    {
        const Vec2i topLeft = camera.WorldToScreen(world.Position());
        const Vec2i bottomRight = camera.WorldToScreen({ world.Right(), world.Bottom() });
        return { topLeft.x, topLeft.y, bottomRight.x - topLeft.x, bottomRight.y - topLeft.y };
    }

    Recti BoxFromPoints(const Vec2i& a, const Vec2i& b)
    {
        const int x0 = std::min(a.x, b.x), y0 = std::min(a.y, b.y);
        return { x0, y0, std::abs(a.x - b.x), std::abs(a.y - b.y) };
    }

    Recti Union(const Recti& a, const Recti& b)
    {
        const int x0 = std::min(a.Left(), b.Left()), y0 = std::min(a.Top(), b.Top());
        const int x1 = std::max(a.Right(), b.Right()), y1 = std::max(a.Bottom(), b.Bottom());
        return { x0, y0, x1 - x0, y1 - y0 };
    }

    bool MovedPastThreshold(const Vec2i& from, const Vec2i& to)
    {
        return std::abs(to.x - from.x) > kDragThreshold || std::abs(to.y - from.y) > kDragThreshold;
    }

    int GuidePullWorld(const CanvasCamera& camera)
    {
        return std::max(1, kGuidePullPx * 100 / camera.ZoomPercent());
    }

    // The single selected, unlocked node (resize handles only show for that), or nullptr.
    const Node* SingleResizableNode(const Document& doc)
    {
        if (doc.Selection().size() != 1)
            return nullptr;
        const int index = doc.FindNodeIndex(doc.Selection().front());
        if (index < 0)
            return nullptr;
        const Node& node = doc.Nodes()[static_cast<size_t>(index)];
        return (node.locked || node.shape == ObjectKind::Text) ? nullptr : &node; // Text sizes itself
    }

    // Real shape test: circles use the circle, rectangles their box.
    bool NodeContains(const Node& node, const Vec2i& p)
    {
        if (!node.rect.Contains(p))
            return false;
        if (!IsRound(node.shape))
            return true;
        // (dx/r)^2 + (dy/r)^2 <= 1, in doubled integer units so the centre can be half a pixel
        const long long d = node.rect.width;
        const long long dx = 2LL * (p.x - node.rect.x) - d;
        const long long dy = 2LL * (p.y - node.rect.y) - d;
        return dx * dx + dy * dy <= d * d;
    }

    Alignment::Moving MovingForHandle(int handle)
    {
        Alignment::Moving m;
        m.left = handle == 0 || handle == 6 || handle == 7;
        m.right = handle == 2 || handle == 3 || handle == 4;
        m.top = handle == 0 || handle == 1 || handle == 2;
        m.bottom = handle == 4 || handle == 5 || handle == 6;
        return m;
    }

    // Dashed rectangle outline (screen px), e.g. around Text objects.
    void DrawDashedRect(const Recti& r, Color colour)
    {
        constexpr int kDash = 4, kGap = 3;
        for (int x = r.x; x < r.Right(); x += kDash + kGap)
        {
            const int w = std::min(kDash, r.Right() - x);
            DrawRectangle(x, r.y, w, 1, colour);
            DrawRectangle(x, r.Bottom() - 1, w, 1, colour);
        }
        for (int y = r.y; y < r.Bottom(); y += kDash + kGap)
        {
            const int h = std::min(kDash, r.Bottom() - y);
            DrawRectangle(r.x, y, 1, h, colour);
            DrawRectangle(r.Right() - 1, y, 1, h, colour);
        }
    }

    void DrawLockMark(const Recti& nodeScreen)
    {
        // small padlock in the top-right corner: body + shackle
        const int s = kLockMarkSize;
        const int x = nodeScreen.Right() - s - 4;
        const int y = nodeScreen.y + 4;
        DrawRectangleLines(x + s / 4, y, s / 2, s / 2, ColourConstants::kLockMark);
        DrawRectangle(x, y + s / 3, s, s - s / 3, ColourConstants::kLockMark);
    }
}

// ------------------------------------------------------------------------------------------------
// Hit testing
// ------------------------------------------------------------------------------------------------

Recti NodeEditor::HandleScreenRect(const Recti& r, int handle)
{
    const int left = r.x - kHandleOffset, right = r.Right() + kHandleOffset;
    const int top = r.y - kHandleOffset, bottom = r.Bottom() + kHandleOffset;
    const int midX = r.x + r.width / 2, midY = r.y + r.height / 2;

    Vec2i c{};
    switch (handle)
    {
    case 0: c = { left, top }; break;
    case 1: c = { midX, top }; break;
    case 2: c = { right, top }; break;
    case 3: c = { right, midY }; break;
    case 4: c = { right, bottom }; break;
    case 5: c = { midX, bottom }; break;
    case 6: c = { left, bottom }; break;
    default: c = { left, midY }; break;
    }
    return { c.x - kHandleSize / 2, c.y - kHandleSize / 2, kHandleSize, kHandleSize };
}

int NodeEditor::HitHandle(const Document& doc, const CanvasCamera& camera, const Vec2i& mouseScreen) const
{
    const Node* node = SingleResizableNode(doc);
    if (!node)
        return -1;
    const Recti sr = ScreenRect(camera, node->rect);
    for (int h = 0; h < 8; ++h)
        if (HandleScreenRect(sr, h).Expanded(2).Contains(mouseScreen)) // a little easier to grab
            return h;
    return -1;
}

int NodeEditor::HitDivider(const Document& doc, const CanvasCamera& camera, const Vec2i& mouseScreen) const
{
    const std::vector<int> order = Hierarchy::DrawOrder(doc);
    for (auto oi = order.rbegin(); oi != order.rend(); ++oi) // topmost first
    {
        const Node* it = &doc.Nodes()[static_cast<size_t>(*oi)];
        if (it->locked || !IsGroup(it->shape)) // only groups have a title bar line to drag
        {
            if (!it->locked && NodeContains(*it, camera.ScreenToWorld(mouseScreen)))
                return -1; // a node on top covers lower group title bars
            continue;
        }
        const Recti sr = ScreenRect(camera, it->rect);
        const int dividerScreenY = camera.WorldToScreen({ 0, TextLayout::DividerY(*it) }).y;
        if (mouseScreen.x >= sr.x && mouseScreen.x < sr.Right() &&
            std::abs(mouseScreen.y - dividerScreenY) <= TextConstants::kDividerGrabPx)
            return it->id;
        if (sr.Contains(mouseScreen))
            return -1; // a node on top covers lower dividers
    }
    return -1;
}

// ---- Connectors: hit testing ----

int NodeEditor::PivotObjectAt(const Document& doc, const CanvasCamera& camera, const Vec2i& mouseScreen,
                              int skipFor) const
{
    // Topmost object whose (slightly larger) bounds contain the mouse. `skipFor`: an object at the other end;
    // objects it may not connect to (parent/child) are skipped.
    const int margin = std::max(1, ConnectorConstants::kPivotHoverMargin * 100 / camera.ZoomPercent());
    const Vec2i world = camera.ScreenToWorld(mouseScreen);
    const std::vector<int> order = Hierarchy::DrawOrder(doc);
    for (auto it = order.rbegin(); it != order.rend(); ++it)
    {
        const Node& n = doc.Nodes()[static_cast<size_t>(*it)];
        if (n.shape == ObjectKind::Note && n.rect.Contains(world))
            return -1; // an opaque Note on top hides the pivots of what is under it
        if (IsAnnotation(n.shape) || !n.rect.Expanded(margin).Contains(world))
            continue; // Text / Note: no pivots (an object underneath still shows its own)
        if (skipFor >= 0 && !ConnectorGeometry::CanConnect(doc, skipFor, n.id))
            continue;
        return n.id;
    }
    return -1;
}

namespace
{
    // Where a pivot's dot is drawn (screen): kPivotOffset outside the edge, straight out from its side
    // (corners: diagonally out).
    Vec2i PivotScreen(const CanvasCamera& camera, const ConnectorGeometry::Pivot& p)
    {
        Vec2i s = camera.WorldToScreen(p.pos);
        constexpr int o = ConnectorConstants::kPivotOffset;
        switch (p.side)
        {
        case Side::Top: s.y -= o; break;
        case Side::Bottom: s.y += o; break;
        case Side::Left: s.x -= o; break;
        case Side::Right: s.x += o; break;
        }
        if (p.corner)
            s.x += p.permille == 0 ? -o : o;
        return s;
    }

    // The pivot picked by the mouse (screen) on `node`: inside the pivot band, the nearest pivot; a corner /
    // edge-centre pivot within kPivotMainPriority wins over nearer small ones. Round shapes: main dots only.
    bool PickPivot(const Node& node, const CanvasCamera& camera, const Vec2i& m, ConnectorGeometry::Pivot& out)
    {
        using namespace ConnectorConstants;
        const std::vector<ConnectorGeometry::Pivot> pivots = ConnectorGeometry::Pivots(node);
        if (pivots.empty())
            return false;
        const bool round = IsRound(node.shape);
        if (!round)
        {
            const Vec2i tl = camera.WorldToScreen(node.rect.Position());
            const Vec2i br = camera.WorldToScreen({ node.rect.Right(), node.rect.Bottom() });
            const Recti sr{ tl.x, tl.y, br.x - tl.x, br.y - tl.y };
            if (!sr.Expanded(kPivotBandOutside).Contains(m))
                return false;
            const Recti inner{ sr.x + kPivotBandInside, sr.y + kPivotBandInside, sr.width - 2 * kPivotBandInside,
                               sr.height - 2 * kPivotBandInside };
            if (inner.width > 0 && inner.height > 0 && inner.Contains(m))
                return false; // well inside: the object itself (drag / select)
        }
        auto dist = [&](const ConnectorGeometry::Pivot& p)
        {
            const Vec2i s = PivotScreen(camera, p);
            return std::max(std::abs(s.x - m.x), std::abs(s.y - m.y));
        };
        const ConnectorGeometry::Pivot* pick = nullptr;
        int best = kPivotMainPriority + 1;
        for (const ConnectorGeometry::Pivot& p : pivots)
            if (p.main && dist(p) < best)
            {
                best = dist(p);
                pick = &p;
            }
        if (!pick && !round)
        {
            best = INT_MAX;
            for (const ConnectorGeometry::Pivot& p : pivots)
                if (dist(p) < best)
                {
                    best = dist(p);
                    pick = &p;
                }
        }
        if (!pick)
            return false;
        out = *pick;
        return true;
    }
}

bool NodeEditor::HitPivot(const Document& doc, const CanvasCamera& camera, const Vec2i& mouseScreen, int& outNode,
                          ConnectorEnd& outEnd) const
{
    const int id = PivotObjectAt(doc, camera, mouseScreen, -1);
    const Node* node = doc.FindNode(id);
    if (!node)
        return false;
    ConnectorGeometry::Pivot p{};
    if (!PickPivot(*node, camera, mouseScreen, p))
        return false;
    outNode = id;
    outEnd = ConnectorGeometry::EndFromPivot(id, p);
    return true;
}

int NodeEditor::HitConnector(const Document& doc, const CanvasCamera& camera, const Vec2i& mouseWorld) const
{
    const int tolerance = std::max(1, ConnectorConstants::kHitTolerancePx * 100 / camera.ZoomPercent());
    const auto& connectors = doc.Connectors();
    for (auto it = connectors.rbegin(); it != connectors.rend(); ++it) // topmost (last drawn) first
        if (ConnectorGeometry::PathHit(ConnectorGeometry::Path(doc, *it), mouseWorld, ConnectorGeometry::Thickness(*it),
                                       tolerance))
            return it->id;
    return -1;
}

int NodeEditor::HitSegment(const Document& doc, const CanvasCamera& camera, const Vec2i& mouseWorld, int& outSegment,
                           bool& outHorizontal) const
{
    const int tolerance = std::max(1, ConnectorConstants::kHitTolerancePx * 100 / camera.ZoomPercent());
    const auto& connectors = doc.Connectors();
    for (auto it = connectors.rbegin(); it != connectors.rend(); ++it) // topmost (last drawn) first
    {
        const std::vector<Vec2i> path = ConnectorGeometry::Path(doc, *it);
        for (size_t i = 0; i + 1 < path.size(); ++i)
            if (ConnectorGeometry::PathHit({ path[i], path[i + 1] }, mouseWorld, ConnectorGeometry::Thickness(*it),
                                           tolerance))
            {
                outSegment = static_cast<int>(i);
                outHorizontal = path[i].y == path[i + 1].y;
                return it->id;
            }
    }
    return -1;
}

int NodeEditor::HitLabel(const Document& doc, const CanvasCamera& camera, const Vec2i& mouseScreen, int& outIndex) const
{
    const auto& connectors = doc.Connectors();
    for (auto it = connectors.rbegin(); it != connectors.rend(); ++it) // topmost first
        for (int i = static_cast<int>(it->labels.size()) - 1; i >= 0; --i)
        {
            const Recti box = ConnectorGeometry::LabelRect(doc, *it, i);
            const Vec2i a = camera.WorldToScreen(box.Position());
            const Vec2i b = camera.WorldToScreen({ box.Right(), box.Bottom() });
            if (Recti{ a.x, a.y, b.x - a.x, b.y - a.y }.Contains(mouseScreen))
            {
                outIndex = i;
                return it->id;
            }
        }
    return -1;
}

int NodeEditor::HitConnectorEnd(const Document& doc, const CanvasCamera& camera, const Vec2i& mouseScreen,
                                bool& isStart) const
{
    const int r = ConnectorConstants::kEndHandleSize;
    for (int id : doc.SelectedConnectors())
    {
        const Connector* c = doc.FindConnector(id);
        if (!c)
            continue;
        for (const bool start : { false, true })
        {
            const Vec2i s = camera.WorldToScreen(ConnectorGeometry::EndPoint(doc, *c, start));
            if (std::abs(s.x - mouseScreen.x) <= r && std::abs(s.y - mouseScreen.y) <= r)
            {
                isStart = start;
                return id;
            }
        }
    }
    return -1;
}

std::optional<NodeEditor::EditRequest> NodeEditor::TakeEditRequest()
{
    std::optional<EditRequest> request = m_editRequest;
    m_editRequest.reset();
    return request;
}

int NodeEditor::HitNode(const Document& doc, const Vec2i& world) const
{
    const std::vector<int> order = Hierarchy::DrawOrder(doc);
    for (auto it = order.rbegin(); it != order.rend(); ++it) // topmost first
    {
        const Node& n = doc.Nodes()[static_cast<size_t>(*it)];
        if (NodeContains(n, world))
            return n.id;
    }
    return -1;
}

// ------------------------------------------------------------------------------------------------
// Update
// ------------------------------------------------------------------------------------------------

std::optional<NodeEditor::NestRequest> NodeEditor::TakeNestRequest()
{
    std::optional<NestRequest> request = m_nestRequest;
    m_nestRequest.reset();
    return request;
}

void NodeEditor::ResolveNest(Document& doc, bool add)
{
    if (!m_nestPending)
        return;
    m_nestPending = false;
    if (doc.Uid() != m_nestChartUid)
        return; // the chart changed meanwhile

    ChartObjects after = m_nestMoved;
    int level = m_nestTarget; // Add: inside the group
    if (!add) // Don't add: beside it, at the group's own level
        for (const Node& n : after.nodes)
            if (n.id == m_nestTarget)
                level = n.parent;
    // The dragged objects go on top of their new level (end of the list), in their order.
    std::vector<Node> moved, rest;
    for (Node& n : after.nodes)
    {
        if (Hierarchy::Contains(m_nestIds, n.id))
        {
            n.parent = level;
            moved.push_back(n);
        }
        else
            rest.push_back(n);
    }
    rest.insert(rest.end(), moved.begin(), moved.end());
    after.nodes = std::move(rest);
    if (add)
        Hierarchy::FitAroundChildren(after, m_nestTarget, m_nestIds);

    doc.Restore(after);
    Workspace& ws = Workspace::GetInstance();
    ws.PushDone(std::make_unique<SnapshotCommand>(doc.Uid(), m_nestBefore, after));
    ws.SaveActiveDocument();
}

std::optional<Vec2i> NodeEditor::TakeNodePopupRequest()
{
    std::optional<Vec2i> request = m_popupRequest;
    m_popupRequest.reset();
    return request;
}

namespace
{
    enum class QuestionSlot { None, Yes, No };

    // The slot a new connector starting at `nodeId` would take: YES if free, else NO if free, else none.
    // A slot is free when its connector is gone or no longer starts at the node.
    QuestionSlot FreeQuestionSlot(const std::vector<Node>& nodes, const std::vector<Connector>& connectors, int nodeId)
    {
        for (const Node& n : nodes)
        {
            if (n.id != nodeId || n.shape != ObjectKind::Question)
                continue;
            const auto holds = [&](int connectorId) {
                if (connectorId == 0)
                    return false;
                for (const Connector& other : connectors)
                    if (other.id == connectorId)
                        return other.start.Attached() && other.start.nodeId == n.id;
                return false;
            };
            if (!holds(n.yesConnector))
                return QuestionSlot::Yes;
            if (!holds(n.noConnector))
                return QuestionSlot::No;
            return QuestionSlot::None;
        }
        return QuestionSlot::None;
    }

    ConnectorLabel QuestionLabel(QuestionSlot slot)
    {
        ConnectorLabel label;
        label.text = slot == QuestionSlot::Yes ? ConnectorConstants::kYesLabel : ConnectorConstants::kNoLabel;
        label.fontSize = Settings::Current().labelSize; // YES / NO use the project's label size
        label.permille = ConnectorConstants::kQuestionLabelPermille;
        return label;
    }

    // A new connector starting on a Question node takes its free slot and gets that default label.
    void AssignQuestionLabel(ChartObjects& chart, Connector& c)
    {
        if (!c.start.Attached())
            return;
        const QuestionSlot slot = FreeQuestionSlot(chart.nodes, chart.connectors, c.start.nodeId);
        if (slot == QuestionSlot::None)
            return;
        for (Node& n : chart.nodes)
            if (n.id == c.start.nodeId)
                (slot == QuestionSlot::Yes ? n.yesConnector : n.noConnector) = c.id;
        c.labels.push_back(QuestionLabel(slot));
    }
}

namespace
{
    // New objects take the project's settings (11d-3). Values equal to the built-in defaults stay unset, so
    // charts only store what differs (and existing objects never change when settings change).
    void ApplyNewObjectDefaults(Node& node)
    {
        const ProjectSettings& s = Settings::Current();
        const ProjectSettings d = ProjectSettings::Defaults();
        const auto same = [](Color a, Color b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; };
        const bool plainShape = node.shape == ObjectKind::Node || IsRound(node.shape);
        if (plainShape && !same(s.nodeFill, d.nodeFill))
            node.style.fill = s.nodeFill;
        if (plainShape && !same(s.nodeOutline, d.nodeOutline))
            node.style.outline = s.nodeOutline;
        if (Style::HasShape(node) && s.outlineWidth != d.outlineWidth) // groups stay heavier by the same step
            node.style.outlineWidth =
                s.outlineWidth + (IsGroup(node.shape) ? NodeConstants::kGroupOutlineWidth - NodeConstants::kOutlineWidth : 0);
        if (!same(s.textColour, d.textColour))
            node.style.text = s.textColour;
        for (TextSection* section : { &node.title, &node.body })
        {
            section->fontFamily = s.font;
            section->fontSize = s.textSize;
        }
    }

    void ApplyNewConnectorDefaults(Connector& c)
    {
        const ProjectSettings& s = Settings::Current();
        c.colour = s.lineColour;
        if (s.lineThickness != ProjectSettings::Defaults().lineThickness)
            c.thickness = s.lineThickness;
    }
}

void NodeEditor::CommitDraftConnector(Document& doc, const std::optional<Node>& newNode)
{
    m_connDraft.id = doc.TakeNextId();
    ChartObjects after = m_connBefore;
    if (newNode)
        after.nodes.push_back(*newNode);
    m_connDraft.labels.clear(); // drop the YES/NO preview: assigned for real below
    AssignQuestionLabel(after, m_connDraft);
    after.connectors.push_back(m_connDraft);
    Workspace::GetInstance().Execute(std::make_unique<SnapshotCommand>(doc.Uid(), m_connBefore, std::move(after)));
    if (newNode)
    {
        doc.SetSelection({ newNode->id });
        doc.SetConnectorSelection({});
    }
    else
    {
        doc.SetSelection({});
        doc.SetConnectorSelection({ m_connDraft.id });
    }
}

void NodeEditor::ResolveNodePopup(Document& doc, std::optional<ObjectKind> shape)
{
    if (!m_popupPending)
        return;
    m_popupPending = false;
    if (doc.Uid() != m_popupChartUid)
        return; // the chart changed meanwhile: drop the draft

    if (!shape)
    {
        CommitDraftConnector(doc, std::nullopt); // dismissed: keep the connector with its free end
        return;
    }

    // Facing side: the one pointing back along the connector's last piece. Its centre goes on the release point.
    const std::vector<Vec2i> path = ConnectorGeometry::Path(doc, m_connDraft);
    const Vec2i endPoint = ConnectorGeometry::EndPoint(doc, m_connDraft, false);
    Vec2i dir{ 1, 0 };
    if (path.size() >= 2)
    {
        const Vec2i& p = path[path.size() - 2];
        const Vec2i& q = path.back();
        dir = { (q.x > p.x) - (q.x < p.x), (q.y > p.y) - (q.y < p.y) };
    }
    const Side facing = dir.x > 0 ? Side::Left : dir.x < 0 ? Side::Right : dir.y > 0 ? Side::Top : Side::Bottom;

    Node node;
    node.id = doc.TakeNextId();
    node.shape = *shape;
    ApplyNewObjectDefaults(node);
    const ProjectSettings& settings = Settings::Current();
    const int w = IsRound(*shape) ? settings.roundSize : settings.nodeWidth;
    const int h = IsRound(*shape) ? settings.roundSize : settings.nodeHeight;
    switch (facing)
    {
    case Side::Left:   node.rect = { endPoint.x, endPoint.y - h / 2, w, h }; break;
    case Side::Right:  node.rect = { endPoint.x - w, endPoint.y - h / 2, w, h }; break;
    case Side::Top:    node.rect = { endPoint.x - w / 2, endPoint.y, w, h }; break;
    case Side::Bottom: node.rect = { endPoint.x - w / 2, endPoint.y - h, w, h }; break;
    }
    node.parent = Hierarchy::DeepestGroupAt(doc, endPoint, {}); // released on a group's board: joins it

    ConnectorEnd end;
    end.nodeId = node.id;
    end.side = facing;
    end.permille = 500;
    m_connDraft.end = end;
    CommitDraftConnector(doc, node);
}

bool NodeEditor::CreateNodeFromPivot(Document& doc)
{
    const ConnectorEnd& start = m_connDraft.start;
    const Node* source = doc.FindNode(start.nodeId);
    if (!source || IsGroup(source->shape) || source->locked)
        return false; // groups are created deliberately, never by a pivot click

    // Only the 4 side-centre pivots create a node.
    const Vec2i pivot = ConnectorGeometry::EndPoint(doc, start);
    bool centre = false;
    for (const ConnectorGeometry::Pivot& p : ConnectorGeometry::Pivots(*source))
        if (p.pos == pivot && p.side == start.side && p.main && p.permille != 0 && p.permille != 1000)
            centre = true;
    if (!centre)
        return false;

    Node node;
    node.id = doc.TakeNextId();
    node.shape = source->shape;
    ApplyNewObjectDefaults(node);
    const ProjectSettings& settings = Settings::Current();
    const bool round = IsRound(node.shape);
    const int w = round ? settings.roundSize : settings.nodeWidth;
    const int h = round ? settings.roundSize : settings.nodeHeight;
    const int gapX = w; // the gap is the new node's default size in that direction
    const int gapY = h;
    Side facing = Side::Left;
    switch (start.side) // centred on the pivot's straight line: the connector is straight
    {
    case Side::Right:  node.rect = { pivot.x + gapX, pivot.y - h / 2, w, h };     facing = Side::Left;   break;
    case Side::Left:   node.rect = { pivot.x - gapX - w, pivot.y - h / 2, w, h }; facing = Side::Right;  break;
    case Side::Bottom: node.rect = { pivot.x - w / 2, pivot.y + gapY, w, h };     facing = Side::Top;    break;
    case Side::Top:    node.rect = { pivot.x - w / 2, pivot.y - gapY - h, w, h }; facing = Side::Bottom; break;
    }

    // Joins the source's group only if it lands inside it; otherwise no group.
    if (const Node* group = doc.FindNode(source->parent))
    {
        const Recti& g = group->rect;
        const Recti& r = node.rect;
        if (r.Left() >= g.Left() && r.Right() <= g.Right() && r.Top() >= g.Top() && r.Bottom() <= g.Bottom())
            node.parent = group->id;
    }

    ConnectorEnd end;
    end.nodeId = node.id;
    end.side = facing;
    end.permille = 500;
    m_connDraft.end = end;
    CommitDraftConnector(doc, node);
    return true;
}

void NodeEditor::Cancel()
{
    m_state = State::Idle;
    m_originals.clear();
    m_guides.clear();
    m_pressedNode = -1;
}

void NodeEditor::Update(Document& doc, const CanvasCamera& camera, const GridSettings& grid, CanvasTool& tool,
                        bool inputAllowed)
{
    doc.PruneSelection(); // undo may have removed selected nodes
    ++m_frame;
    m_snapEnabled = grid.snapEnabled;
    m_cellSize = grid.cellSize;

    const Vec2i mouseScreen = MouseScreenPosition();
    const Vec2i mouseWorld = camera.ScreenToWorld(mouseScreen);
    const bool mouseInCanvas = camera.Viewport().Contains(mouseScreen);

    m_hoverNode = (inputAllowed && m_state == State::Idle && mouseInCanvas) ? HitNode(doc, mouseWorld) : -1;
    m_hoverConnector = (inputAllowed && m_state == State::Idle && mouseInCanvas) ? HitConnector(doc, camera, mouseWorld) : -1;
    if (m_hoverConnector >= 0) // whichever is drawn on top
    {
        if (ConnectorOnTop(doc, m_hoverConnector, mouseWorld))
            m_hoverNode = -1;
        else
            m_hoverConnector = -1;
    }
    if (m_state == State::Idle)
    {
        m_pivotNode = (inputAllowed && mouseInCanvas && tool == CanvasTool::Select)
                          ? PivotObjectAt(doc, camera, mouseScreen, -1) : -1;
        m_hoverPivot = false; // the pivot a press would pick (drawn bigger)
        ConnectorGeometry::Pivot p{};
        if (const Node* n = doc.FindNode(m_pivotNode); n && HitHandle(doc, camera, mouseScreen) < 0 &&
                                                       PickPivot(*n, camera, mouseScreen, p))
        {
            m_hoverPivot = true;
            m_hoverPivotPos = p.pos;
        }
    }

    // Cursor: resize arrows over a divider (or while dragging one).
    m_wantedCursor = MOUSE_CURSOR_DEFAULT;
    if (m_state == State::DividerDragging ||
        (inputAllowed && m_state == State::Idle && mouseInCanvas && HitDivider(doc, camera, mouseScreen) >= 0))
        m_wantedCursor = MOUSE_CURSOR_RESIZE_NS;
    {
        int segment = -1;
        bool horizontal = m_segHorizontal;
        if (m_state == State::SegmentDragging ||
            (inputAllowed && m_state == State::Idle && mouseInCanvas && m_hoverConnector >= 0 &&
             HitSegment(doc, camera, mouseWorld, segment, horizontal) >= 0))
            m_wantedCursor = horizontal ? MOUSE_CURSOR_RESIZE_NS : MOUSE_CURSOR_RESIZE_EW;
    }

    if (!inputAllowed)
    {
        if (m_state != State::Idle)
            FinishGesture(doc); // e.g. a dialog opened mid-gesture: keep what was done
        return;
    }

    if (m_state == State::Idle)
    {
        HandleKeys(doc);
        if (IsKeyPressed(KEY_ESCAPE))
        {
            if (tool != CanvasTool::Select)
                tool = CanvasTool::Select;
            else
            {
                doc.ClearSelection();
                m_selLabelConn = m_selLabelIndex = -1;
            }
        }
    }

    // Ctrl held while building keeps the tool (build several in a row). Releasing Ctrl goes back to Select,
    // but only once something was built with Ctrl held (decided 2026-11-26).
    if (m_stickyTool && (tool != *m_stickyTool || tool == CanvasTool::Select))
        m_stickyTool.reset(); // the user picked another tool meanwhile
    if (m_stickyTool && !CtrlDown() && m_state == State::Idle)
    {
        tool = CanvasTool::Select;
        m_stickyTool.reset();
    }
    const auto afterBuild = [&] {
        if (CtrlDown())
            m_stickyTool = tool;
        else
            tool = CanvasTool::Select;
    };

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && mouseInCanvas && m_state == State::Idle)
    {
        if (tool == CanvasTool::Group)
        {
            m_pressScreen = mouseScreen;
            m_pressWorld = mouseWorld;
            m_boxCurrentWorld = mouseWorld;
            m_state = State::GroupDrawing;
            afterBuild();
        }
        else if (tool != CanvasTool::Select)
        {
            const ObjectKind shape = tool == CanvasTool::Junction   ? ObjectKind::Junction
                                    : tool == CanvasTool::Question ? ObjectKind::Question
                                    : tool == CanvasTool::Text     ? ObjectKind::Text
                                    : tool == CanvasTool::Note     ? ObjectKind::Note
                                                                   : ObjectKind::Node;
            const int id = CreateNodeAt(doc, grid, mouseWorld, shape);
            afterBuild();
            if (IsAnnotation(shape) && id > 0) // Text / Note: type straight away
            {
                doc.SetSelection({ id });
                m_editRequest = EditRequest{ id, TextSectionId::Body, mouseScreen };
            }
            return;
        }
        else
        {
            BeginPress(doc, camera, mouseScreen);
        }
    }

    switch (m_state)
    {
    case State::Pressed:
        if (m_pressedNode >= 0 && MovedPastThreshold(m_pressScreen, mouseScreen))
        {
            // Start dragging all selected, unlocked nodes (the pressed node must be unlocked).
            const Node* pressed = doc.FindNode(m_pressedNode);
            if (pressed && !pressed->locked)
            {
                // Selected unlocked objects + everything inside selected groups.
                std::vector<int> ids;
                for (int id : doc.Selection())
                    if (const Node* n = doc.FindNode(id); n && !n->locked && !Hierarchy::Contains(ids, id))
                    {
                        ids.push_back(id);
                        for (int d : Hierarchy::Descendants(doc, id))
                            if (!Hierarchy::Contains(ids, d))
                                ids.push_back(d);
                    }

                m_originals.clear();
                m_topMoved.clear();
                for (int id : ids)
                {
                    const Node* n = doc.FindNode(id);
                    m_originals.push_back({ id, n->rect, *n });
                    if (!Hierarchy::Contains(ids, n->parent))
                        m_topMoved.push_back(id);
                }

                // Strong snap only when everything dragged shares one parent and starts inside its board.
                m_dragParent = -1;
                for (int id : m_topMoved)
                {
                    const int p = doc.FindNode(id)->parent;
                    m_dragParent = (m_dragParent == -1 || m_dragParent == p) ? p : 0;
                }
                m_dragParent = std::max(m_dragParent, 0);
                m_dragStartedInside = false;
                if (const Node* parent = doc.FindNode(m_dragParent))
                {
                    const Recti inner = Hierarchy::InnerRect(*parent);
                    const Recti b = Hierarchy::Bounds(doc, m_topMoved);
                    m_dragStartedInside = b.Left() >= inner.Left() && b.Right() <= inner.Right() &&
                                          b.Top() >= inner.Top() && b.Bottom() <= inner.Bottom();
                }
                m_dropTarget = 0;
                m_state = State::Dragging;
            }
        }
        break;
    case State::Dragging:
        UpdateDrag(doc, camera, grid, mouseWorld);
        break;
    case State::Resizing:
        UpdateResize(doc, camera, grid, mouseWorld);
        break;
    case State::BoxSelecting:
    case State::GroupDrawing:
        m_boxCurrentWorld = mouseWorld;
        break;
    case State::DividerDragging:
        UpdateDivider(doc, grid, mouseWorld);
        break;
    case State::LabelDragging:
        if (MovedPastThreshold(m_pressScreen, mouseScreen))
            if (const Connector* c = doc.FindConnector(m_connEditId);
                c && m_selLabelIndex >= 0 && m_selLabelIndex < static_cast<int>(c->labels.size()))
            {
                Connector edited = *c;
                edited.labels[static_cast<size_t>(m_selLabelIndex)].permille =
                    ConnectorGeometry::PermilleAt(ConnectorGeometry::Path(doc, edited), mouseWorld);
                doc.ReplaceConnector(edited);
            }
        break;

    case State::SegmentDragging:
        if (MovedPastThreshold(m_pressScreen, mouseScreen))
        {
            int coordinate = m_segHorizontal ? mouseWorld.y : mouseWorld.x;
            if (grid.snapEnabled)
                coordinate = SnapValue(coordinate, grid.cellSize);
            m_connDraft.manualPath = ConnectorGeometry::MoveSegment(
                m_segPath, m_segIndex, coordinate, Settings::Current().stubCells * Settings::GridSize());
        }
        break;

    case State::ConnectorCreating:
    case State::ConnectorEndDragging:
        UpdateConnectorDrag(doc, camera, mouseScreen, grid.snapEnabled ? ApplySnap(mouseWorld, grid) : mouseWorld);
        break;
    case State::Idle:
        break;
    }

    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && m_state != State::Idle)
        FinishGesture(doc);
}

void NodeEditor::BeginPress(Document& doc, const CanvasCamera& camera, const Vec2i& mouseScreen)
{
    m_pressScreen = mouseScreen;
    m_pressWorld = camera.ScreenToWorld(mouseScreen);
    m_boxCurrentWorld = m_pressWorld;
    m_guides.clear();
    m_selLabelConn = -1; // a press anywhere else deselects the label (set again below if one is hit)
    m_selLabelIndex = -1;

    if (const int handle = HitHandle(doc, camera, mouseScreen); handle >= 0)
    {
        const Node* node = SingleResizableNode(doc);
        m_originals = { { node->id, node->rect, *node } };
        m_resizeHandle = handle;
        m_state = State::Resizing;
        return;
    }

    // Double-click on an unlocked node: edit the title or body under the mouse.
    // Ends of a selected connector: drag to move / re-attach / detach.
    {
        bool isStart = false;
        if (const int cid = HitConnectorEnd(doc, camera, mouseScreen, isStart); cid >= 0)
        {
            m_connBefore = doc.Snapshot();
            m_connDraft = *doc.FindConnector(cid);
            m_connOriginal = m_connDraft;
            m_connEditId = cid;
            m_connEditStart = isStart;
            m_connOtherNode = isStart ? m_connDraft.end.nodeId : m_connDraft.start.nodeId;
            m_state = State::ConnectorEndDragging;
            return;
        }
    }

    // Connector labels (on top of the lines): click selects, drag slides along the path, double-click edits.
    {
        int index = -1;
        if (const int cid = HitLabel(doc, camera, mouseScreen, index); cid >= 0 && ConnectorOnTop(doc, cid, m_pressWorld))
        {
            const bool doubleClick = cid == m_lastLabelClickConn && index == m_lastLabelClickIndex &&
                                     m_frame - m_lastLabelClickFrame <= TextConstants::kDoubleClickFrames &&
                                     std::abs(mouseScreen.x - m_lastLabelClickScreen.x) <= TextConstants::kDoubleClickMaxMove &&
                                     std::abs(mouseScreen.y - m_lastLabelClickScreen.y) <= TextConstants::kDoubleClickMaxMove;
            m_lastLabelClickConn = doubleClick ? -1 : cid;
            m_lastLabelClickScreen = mouseScreen;
            m_lastLabelClickIndex = index;
            m_lastLabelClickFrame = m_frame;
            doc.SetSelection({});
            doc.SetConnectorSelection({});
            m_selLabelConn = cid;
            m_selLabelIndex = index;
            if (doubleClick)
            {
                EditRequest request{ -1, TextSectionId::Body, mouseScreen };
                request.connectorId = cid;
                request.labelIndex = index;
                request.before = doc.Snapshot();
                m_editRequest = request;
                m_state = State::Idle;
                return;
            }
            m_connBefore = doc.Snapshot();
            m_connOriginal = *doc.FindConnector(cid);
            m_connEditId = cid;
            m_state = State::LabelDragging;
            return;
        }
    }

    const int id = HitNode(doc, m_pressWorld);
    const bool doubleClick = id >= 0 && id == m_lastClickNode &&
                             m_frame - m_lastClickFrame <= TextConstants::kDoubleClickFrames &&
                             std::abs(mouseScreen.x - m_lastClickScreen.x) <= TextConstants::kDoubleClickMaxMove &&
                             std::abs(mouseScreen.y - m_lastClickScreen.y) <= TextConstants::kDoubleClickMaxMove;
    m_lastClickNode = id;
    m_lastClickFrame = m_frame;
    m_lastClickScreen = mouseScreen;
    if (doubleClick)
    {
        m_lastClickNode = -1; // a third click is not another double-click
        if (const Node* node = doc.FindNode(id);
            node && !node->locked && !(IsGroup(node->shape) && m_pressWorld.y >= TextLayout::DividerY(*node)))
        {
            const TextSectionId section = IsGroup(node->shape) ? TextSectionId::Title // group: its title bar
                                                               : TextSectionId::Body; // nodes: one text area
            doc.SetSelection({ id });
            m_editRequest = EditRequest{ id, section, mouseScreen };
        }
        m_state = State::Idle;
        return;
    }

    // A pivot: drag out a new connector (not through a Note lying on top).
    if (!NoteAt(doc, m_pressWorld))
    {
        int pivotNode = -1;
        ConnectorEnd startEnd;
        if (HitPivot(doc, camera, mouseScreen, pivotNode, startEnd))
        {
            m_connBefore = doc.Snapshot();
            m_connDraft = Connector{};
            ApplyNewConnectorDefaults(m_connDraft);
            m_connDraft.start = startEnd;
            m_connDraft.end = ConnectorGeometry::FreeEnd(m_pressWorld);
            ConnectorGeometry::SetFreeEnd(doc, m_connDraft, false, m_pressWorld, false);
            m_connOriginal = m_connDraft;
            m_connEditId = -1;
            m_connEditStart = false;
            m_connOtherNode = pivotNode;
            m_snapped = false;
            m_state = State::ConnectorCreating;
            return;
        }
    }

    // A connector line (unless an object is drawn over it here): select it.
    if (const int cid = HitConnector(doc, camera, m_pressWorld); cid >= 0 && ConnectorOnTop(doc, cid, m_pressWorld))
    {
        // Double-click on the line: a new label there, typed into straight away.
        const bool lineDoubleClick = cid == m_lineClickConn &&
                                     m_frame - m_lineClickFrame <= TextConstants::kDoubleClickFrames &&
                                     std::abs(mouseScreen.x - m_lineClickScreen.x) <= TextConstants::kDoubleClickMaxMove &&
                                     std::abs(mouseScreen.y - m_lineClickScreen.y) <= TextConstants::kDoubleClickMaxMove;
        m_lineClickConn = lineDoubleClick ? -1 : cid;
        m_lineClickFrame = m_frame;
        m_lineClickScreen = mouseScreen;
        if (lineDoubleClick)
        {
            CreateLabelAndEdit(doc, cid, m_pressWorld, mouseScreen);
            return;
        }

        if (ShiftDown())
            doc.SelectConnector(cid);
        else if (CtrlDown())
            doc.IsConnectorSelected(cid) ? doc.DeselectConnector(cid) : doc.SelectConnector(cid);
        else
        {
            doc.SetSelection({});
            doc.SetConnectorSelection({ cid });
        }
        m_pressedNode = -1;
        m_state = State::Pressed; // Shift/Ctrl: a selection click only

        // Plain press: the segment under the mouse can be dragged across (from anywhere along it).
        int segment = -1;
        bool horizontal = false;
        if (!ShiftDown() && !CtrlDown() && HitSegment(doc, camera, m_pressWorld, segment, horizontal) == cid)
        {
            m_connBefore = doc.Snapshot();
            m_connDraft = *doc.FindConnector(cid);
            m_connOriginal = m_connDraft;
            m_connEditId = cid;
            m_segPath = ConnectorGeometry::Path(doc, m_connDraft);
            m_segIndex = segment;
            m_segHorizontal = horizontal;
            m_state = State::SegmentDragging;
        }
        return;
    }

    // Divider between title and body.
    if (const int dividerNode = HitDivider(doc, camera, mouseScreen); dividerNode >= 0)
    {
        m_dividerBefore = *doc.FindNode(dividerNode);
        m_dividerChart = doc.Snapshot();
        m_pressedNode = dividerNode;
        doc.SetSelection({ dividerNode });
        m_state = State::DividerDragging;
        return;
    }

    // Empty canvas, or the board of a LOCKED group: box selection (how to box-select inside a group).
    const Node* hit = doc.FindNode(id);
    if (id < 0 || (hit && IsGroup(hit->shape) && hit->locked && m_pressWorld.y >= TextLayout::DividerY(*hit)))
    {
        m_pressedNode = -1;
        m_state = State::BoxSelecting;
        return;
    }

    m_pressWasSelected = doc.IsSelected(id);
    m_pressedNode = id;
    if (ShiftDown())
    {
        doc.Select(id);
    }
    else if (CtrlDown())
    {
        if (m_pressWasSelected)
        {
            doc.Deselect(id);
            m_pressedNode = -1; // toggled off: no drag
        }
        else
        {
            doc.Select(id);
        }
    }
    else if (!m_pressWasSelected)
    {
        doc.SetSelection({ id });
    }
    m_state = State::Pressed;
}

void NodeEditor::UpdateDrag(Document& doc, const CanvasCamera& camera, const GridSettings& grid,
                            const Vec2i& mouseWorld)
{
    if (m_originals.empty())
        return;

    Vec2i delta = mouseWorld - m_pressWorld;

    // Snap: the pressed node's top-left lands on the grid; everything else keeps its offset.
    const auto anchorIt = std::find_if(m_originals.begin(), m_originals.end(),
                                       [&](const Original& o) { return o.id == m_pressedNode; });
    const Recti anchor = anchorIt != m_originals.end() ? anchorIt->rect : m_originals.front().rect;
    if (grid.snapEnabled)
        delta = ApplySnap(anchor.Position() + delta, grid) - anchor.Position();

    // Bounding box of everything being moved.
    Recti box = m_originals.front().rect;
    for (const Original& o : m_originals)
        box = Union(box, o.rect);
    box.x += delta.x;
    box.y += delta.y;

    // Alignment guides against all nodes that are not moving.
    std::vector<Recti> others;
    for (const Node& n : doc.Nodes())
        if (std::none_of(m_originals.begin(), m_originals.end(), [&](const Original& o) { return o.id == n.id; }))
            others.push_back(n.rect);

    Alignment::Moving moving;
    moving.whole = true;
    const Recti aligned = Alignment::Align(box, moving, others, GuidePullWorld(camera));
    delta.x += aligned.x - box.x;
    delta.y += aligned.y - box.y;

    // Which group would the dragged objects join? The one under the CENTRE of what is dragged (not the mouse:
    // a big object grabbed near its edge can be fully outside while the mouse is still over the group).
    // Never one of the dragged objects themselves. (Changed 2026-11-26.)
    std::vector<int> movingIds;
    for (const Original& o : m_originals)
        movingIds.push_back(o.id);
    m_dropTarget = Hierarchy::DeepestGroupAt(doc, aligned.Center(), movingIds);

    ApplyStrongSnap(doc, delta);

    for (const Original& o : m_originals)
        doc.SetNodeRect(o.id, { o.rect.x + delta.x, o.rect.y + delta.y, o.rect.width, o.rect.height });

    m_guides = Alignment::FindGuides(aligned, others);
}

void NodeEditor::ApplyStrongSnap(const Document& doc, Vec2i& delta)
{
    // Children stop at their group's inner edge; pulling ~kGroupBreakout further lets them out.
    // Not when heading into another group (that is a re-parent) or when they started outside.
    m_heldByStrongSnap = false;
    const Node* parent = doc.FindNode(m_dragParent);
    if (!parent || !m_dragStartedInside || (m_dropTarget != 0 && m_dropTarget != m_dragParent))
        return;

    Recti start{};
    {
        bool first = true;
        for (const Original& o : m_originals)
            if (Hierarchy::Contains(m_topMoved, o.id))
            {
                const Recti& r = o.rect;
                if (first) { start = r; first = false; continue; }
                const int x0 = std::min(start.Left(), r.Left()), y0 = std::min(start.Top(), r.Top());
                const int x1 = std::max(start.Right(), r.Right()), y1 = std::max(start.Bottom(), r.Bottom());
                start = { x0, y0, x1 - x0, y1 - y0 };
            }
    }
    const Recti box{ start.x + delta.x, start.y + delta.y, start.width, start.height };
    const Recti inner = Hierarchy::InnerRect(*parent);

    auto clampAxis = [this](int lo, int hi, int innerLo, int innerHi, int& d) {
        if (hi - lo > innerHi - innerLo)
            return; // bigger than the board: nothing sensible to clamp to
        if (lo < innerLo && innerLo - lo <= kGroupBreakout)
        {
            d += innerLo - lo;
            m_heldByStrongSnap = true;
        }
        else if (hi > innerHi && hi - innerHi <= kGroupBreakout)
        {
            d -= hi - innerHi;
            m_heldByStrongSnap = true;
        }
    };
    clampAxis(box.Left(), box.Right(), inner.Left(), inner.Right(), delta.x);
    clampAxis(box.Top(), box.Bottom(), inner.Top(), inner.Bottom(), delta.y);
}

void NodeEditor::UpdateResize(Document& doc, const CanvasCamera& camera, const GridSettings& grid,
                              const Vec2i& mouseWorld)
{
    if (m_originals.empty())
        return;

    const Original& orig = m_originals.front();
    const Alignment::Moving moving = MovingForHandle(m_resizeHandle);
    const Vec2i delta = mouseWorld - m_pressWorld;

    int left = orig.rect.Left(), right = orig.rect.Right();
    int top = orig.rect.Top(), bottom = orig.rect.Bottom();
    if (moving.left)   left += delta.x;
    if (moving.right)  right += delta.x;
    if (moving.top)    top += delta.y;
    if (moving.bottom) bottom += delta.y;

    if (grid.snapEnabled) // only the moving edges snap
    {
        if (moving.left)   left = SnapValue(left, grid.cellSize);
        if (moving.right)  right = SnapValue(right, grid.cellSize);
        if (moving.top)    top = SnapValue(top, grid.cellSize);
        if (moving.bottom) bottom = SnapValue(bottom, grid.cellSize);
    }

    std::vector<Recti> others;
    for (const Node& n : doc.Nodes())
        if (n.id != orig.id)
            others.push_back(n.rect);

    Recti r = Alignment::Align({ left, top, right - left, bottom - top }, moving, others, GuidePullWorld(camera));

    // Minimum size: keep the fixed edge where it is.
    const Node* resized = doc.FindNode(orig.id);
    const int minWidth = (resized && IsGroup(resized->shape)) ? kMinGroupWidth : kMinWidth;
    if (r.width < minWidth)
    {
        if (moving.left)
            r.x = r.Right() - minWidth;
        r.width = minWidth;
    }

    // Groups: the board must keep the children that are inside it (+ margin + title bar).
    if (resized && IsGroup(resized->shape))
    {
        std::vector<int> inside;
        for (int child : Hierarchy::Children(doc, resized->id))
        {
            const Recti& c = doc.FindNode(child)->rect;
            if (c.Left() >= orig.rect.Left() && c.Right() <= orig.rect.Right() && c.Top() >= orig.rect.Top() &&
                c.Bottom() <= orig.rect.Bottom())
                inside.push_back(child);
        }
        if (!inside.empty())
        {
            const Recti b = Hierarchy::Bounds(doc, inside);
            const int title = TextLayout::TitleHeight(*resized);
            const int minLeft = b.Left() - kGroupMargin, minTop = b.Top() - kGroupMargin - title;
            const int minRight = b.Right() + kGroupMargin, minBottom = b.Bottom() + kGroupMargin;
            if (moving.left && r.Left() > minLeft)     { r.width = r.Right() - minLeft; r.x = minLeft; }
            if (moving.right && r.Right() < minRight)  { r.width = minRight - r.x; }
            if (moving.top && r.Top() > minTop)        { r.height = r.Bottom() - minTop; r.y = minTop; }
            if (moving.bottom && r.Bottom() < minBottom) { r.height = minBottom - r.y; }
        }
    }
    // Circles stay round: one size for both sides, anchored on the opposite corner/edge.
    if (const Node* node = doc.FindNode(orig.id); node && IsRound(node->shape))
    {
        const bool corner = (moving.left || moving.right) && (moving.top || moving.bottom);
        int size = corner ? std::max(r.width, r.height) : ((moving.left || moving.right) ? r.width : r.height);
        size = TextLayout::RequiredDiameter(*node, std::max(size, kMinRoundSize));

        const Recti o = orig.rect;
        Recti c{ 0, 0, size, size };
        c.x = moving.left ? o.Right() - size : (moving.right ? o.x : o.x + (o.width - size) / 2);
        c.y = moving.top ? o.Bottom() - size : (moving.bottom ? o.y : o.y + (o.height - size) / 2);
        doc.SetNodeRect(orig.id, c);
        m_guides = Alignment::FindGuides(c, others);
        return;
    }

    // Never smaller than the text needs at this width (narrower = more lines = taller).
    if (const Node* node = doc.FindNode(orig.id))
    {
        const int required = TextLayout::RequiredHeight(*node, r.width);
        if (r.height < required)
        {
            if (moving.top)
                r.y = r.Bottom() - required;
            r.height = required;
        }
    }

    doc.SetNodeRect(orig.id, r);
    m_guides = Alignment::FindGuides(r, others);
}

void NodeEditor::UpdateDivider(Document& doc, const GridSettings& grid, const Vec2i& mouseWorld)
{
    Node node = m_dividerBefore;
    int dividerY = mouseWorld.y;
    if (grid.snapEnabled)
        dividerY = SnapValue(dividerY, grid.cellSize);

    // Title can't be smaller than its text; the node grows if the body would no longer fit.
    node.titleHeight = std::max(dividerY - node.rect.y, TextLayout::SectionMinHeight(node.title, node.rect.width));
    TextLayout::FitHeight(node);
    if (!IsGroup(node.shape))
    {
        doc.ReplaceNode(node);
        return;
    }
    // A group: its contents stay below the divider (worked out from where they were when the drag began, so
    // they come back up when the divider does).
    ChartObjects chart = m_dividerChart;
    for (Node& n : chart.nodes)
        if (n.id == node.id)
            n = node;
    Hierarchy::KeepContentsInBody(chart, node.id);
    doc.Restore(chart);
}

void NodeEditor::UpdateConnectorDrag(const Document& doc, const CanvasCamera& camera, const Vec2i& mouseScreen,
                                     const Vec2i& mouseWorld)
{
    // Which object would the end attach to? (respecting the parent/child rule for the other end)
    m_snapNode = PivotObjectAt(doc, camera, mouseScreen, m_connOtherNode);
    m_snapped = false;
    std::optional<ConnectorEnd> attach;

    if (const Node* target = doc.FindNode(m_snapNode))
    {
        if (ConnectorGeometry::Pivot p{}; PickPivot(*target, camera, mouseScreen, p))
        {
            attach = ConnectorGeometry::EndFromPivot(m_snapNode, p);
            m_snapPoint = p.pos;
            m_snapped = true;
        }
    }

    // Start again from the connector as it was at the press (a free other end keeps its place).
    const bool editStart = m_state == State::ConnectorEndDragging && m_connEditStart;
    m_connDraft = m_connOriginal;
    if (attach)
        ConnectorGeometry::AttachEnd(doc, m_connDraft, editStart, *attach);
    else
        ConnectorGeometry::SetFreeEnd(doc, m_connDraft, editStart, mouseWorld, true);

    // New connector out of a Question node: preview its YES/NO label once the line is long enough
    // for the box to clear the Question node.
    if (m_state == State::ConnectorCreating && m_connDraft.start.Attached())
        if (const QuestionSlot slot = FreeQuestionSlot(doc.Nodes(), doc.Connectors(), m_connDraft.start.nodeId);
            slot != QuestionSlot::None)
        {
            m_connDraft.labels.push_back(QuestionLabel(slot));
            const Node* question = doc.FindNode(m_connDraft.start.nodeId);
            if (question && ConnectorGeometry::LabelRect(doc, m_connDraft, 0).Touches(question->rect))
                m_connDraft.labels.clear();
        }
}

std::optional<NodeEditor::DeleteGroupsRequest> NodeEditor::TakeDeleteGroupsRequest()
{
    std::optional<DeleteGroupsRequest> request = m_deleteGroupsRequest;
    m_deleteGroupsRequest.reset();
    return request;
}

void NodeEditor::ResolveDeleteGroups(Document& doc, bool keepContents)
{
    DeleteSelection(doc, keepContents);
}

void NodeEditor::DeleteSelection(Document& doc, bool keepGroupContents)
{
    // Objects: selected + unlocked; a group takes everything inside it (unless its contents are kept).
    std::vector<int> doomed;
    for (int id : doc.Selection())
        if (const Node* n = doc.FindNode(id); n && !n->locked)
        {
            if (!Hierarchy::Contains(doomed, id))
                doomed.push_back(id);
            if (keepGroupContents)
                continue;
            for (int d : Hierarchy::Descendants(doc, id))
                if (!Hierarchy::Contains(doomed, d))
                    doomed.push_back(d);
        }
    if (doomed.empty() && doc.SelectedConnectors().empty())
        return;

    ChartObjects before = doc.Snapshot();
    ChartObjects after;
    for (const Node& n : before.nodes)
        if (!Hierarchy::Contains(doomed, n.id))
        {
            Node kept = n;
            // Kept contents: an object whose group is deleted joins whichever group is behind it (deepest group
            // under its centre that survives; never itself or anything inside it), or none.
            if (Hierarchy::Contains(doomed, n.parent))
            {
                std::vector<int> exclude = doomed;
                exclude.push_back(n.id);
                for (int d : Hierarchy::Descendants(doc, n.id))
                    exclude.push_back(d);
                kept.parent = Hierarchy::DeepestGroupAt(doc, n.rect.Center(), exclude);
            }
            after.nodes.push_back(kept);
        }

    // Connector rules (decided 2026-11-23/24):
    //  - selected connectors are deleted
    //  - a connector whose START is on a deleted GROUP (or inside it) is deleted (ownership = start)
    //  - otherwise ends on deleted objects become FREE at their current spot
    std::vector<int> deletedGroupsAndInside;
    for (int id : doc.Selection())
        if (const Node* n = doc.FindNode(id); n && !n->locked && IsGroup(n->shape))
        {
            deletedGroupsAndInside.push_back(id);
            if (keepGroupContents)
                continue; // the contents stay: their connectors stay too
            for (int d : Hierarchy::Descendants(doc, id))
                deletedGroupsAndInside.push_back(d);
        }

    for (Connector c : before.connectors)
    {
        if (doc.IsConnectorSelected(c.id))
            continue;
        if (c.start.Attached() && Hierarchy::Contains(deletedGroupsAndInside, c.start.nodeId))
            continue;
        // Free ends stay where they are; an arm whose node is deleted stays put too.
        const Vec2i startWorld = ConnectorGeometry::EndPoint(doc, c, true);
        const Vec2i endWorld = ConnectorGeometry::EndPoint(doc, c, false);
        const bool startGone = c.start.Attached() && Hierarchy::Contains(doomed, c.start.nodeId);
        const bool endGone = c.end.Attached() && Hierarchy::Contains(doomed, c.end.nodeId);
        if (startGone)
            ConnectorGeometry::SetFreeEnd(doc, c, true, startWorld, false);
        if (endGone)
            ConnectorGeometry::SetFreeEnd(doc, c, false, endWorld, false);
        after.connectors.push_back(c);
    }

    Workspace::GetInstance().Execute(std::make_unique<SnapshotCommand>(doc.Uid(), std::move(before), std::move(after)));
}

void NodeEditor::FinishGesture(Document& doc)
{
    Workspace& ws = Workspace::GetInstance();

    switch (m_state)
    {
    case State::Pressed:
        // Plain click on an already-selected node (no drag): narrow the selection to it.
        if (m_pressedNode >= 0 && m_pressWasSelected && !ShiftDown() && !CtrlDown())
            doc.SetSelection({ m_pressedNode });
        break;

    case State::Dragging:
    case State::Resizing:
    {
        // Membership follows the drop (decided 2026-11-25): the group under the mouse, or none on empty canvas.
        // Dragged out = out. While the strong snap still holds them inside their group, they stay in it.
        if (m_state == State::Dragging)
        {
            const int newParent = m_heldByStrongSnap ? m_dragParent : m_dropTarget;
            // A group dropped on a group it isn't already inside: ask first (moving outwards never asks).
            bool askNest = false;
            if (!m_heldByStrongSnap && newParent != 0)
                for (int id : m_topMoved)
                    if (const Node* n = doc.FindNode(id); n && IsGroup(n->shape) && n->parent != newParent &&
                                                          !Hierarchy::IsDescendant(doc, n->parent, newParent))
                        askNest = true;
            if (askNest)
            {
                m_nestPending = true;
                m_nestChartUid = doc.Uid();
                m_nestTarget = newParent;
                m_nestIds = m_topMoved;
                m_nestMoved = doc.Snapshot();
                m_nestBefore = m_nestMoved;
                for (const Original& o : m_originals)
                    for (Node& n : m_nestBefore.nodes)
                        if (n.id == o.id)
                            n = o.node;
                const Node* target = doc.FindNode(newParent);
                std::string title = target ? target->title.text : std::string{};
                if (const size_t nl = title.find('\n'); nl != std::string::npos)
                    title.resize(nl);
                if (title.size() > static_cast<size_t>(NodeConstants::kNestTitleMaxChars))
                {
                    size_t cut = static_cast<size_t>(NodeConstants::kNestTitleMaxChars);
                    while (cut > 0 && (static_cast<unsigned char>(title[cut]) & 0xC0) == 0x80)
                        --cut; // not in the middle of a UTF-8 character
                    title = title.substr(0, cut) + "...";
                }
                m_nestRequest = NestRequest{ MouseScreenPosition(), title.empty() ? std::string("Group") : title,
                                             static_cast<int>(m_topMoved.size()) };
                break; // the drag is recorded when the choice is made (one undo step)
            }
            for (int id : m_topMoved)
                if (Node* n = doc.FindNode(id); n && n->parent != newParent)
                    n->parent = newParent;
        }

        // Already applied live while dragging: record ONE undo step for the whole gesture.
        std::vector<ReplaceNodesCommand::Entry> entries;
        for (const Original& o : m_originals)
            if (const Node* n = doc.FindNode(o.id); n && (!(n->rect == o.node.rect) || n->parent != o.node.parent))
                entries.push_back({ o.node, *n });
        if (!entries.empty())
        {
            ws.PushDone(std::make_unique<ReplaceNodesCommand>(doc.Uid(), std::move(entries)));
            ws.SaveActiveDocument();
        }
        break;
    }

    case State::GroupDrawing:
        FinishGroupDrawing(doc);
        break;

    case State::ConnectorCreating:
    {
        // A click (no drag) on a side-centre pivot: a new node of the same type, connected.
        if (!MovedPastThreshold(m_pressScreen, MouseScreenPosition()))
        {
            CreateNodeFromPivot(doc);
            break;
        }
        // Released on empty canvas (or a group's empty board): ask which node to create there.
        if (!m_connDraft.end.Attached())
        {
            const Vec2i endWorld = ConnectorGeometry::EndPoint(doc, m_connDraft, false);
            const int under = HitNode(doc, endWorld);
            const Node* hit = under >= 0 ? doc.FindNode(under) : nullptr;
            if (!hit || IsGroup(hit->shape) || IsAnnotation(hit->shape)) // Text / Note don't block
            {
                m_popupPending = true;
                m_popupChartUid = doc.Uid();
                m_popupRequest = MouseScreenPosition();
                break; // the draft keeps drawing until the popup is resolved
            }
        }
        CommitDraftConnector(doc, std::nullopt);
        break;
    }

    case State::LabelDragging:
        if (const Connector* c = doc.FindConnector(m_connEditId);
            c && m_selLabelIndex >= 0 && m_selLabelIndex < static_cast<int>(c->labels.size()) &&
            m_selLabelIndex < static_cast<int>(m_connOriginal.labels.size()) &&
            c->labels[static_cast<size_t>(m_selLabelIndex)].permille !=
                m_connOriginal.labels[static_cast<size_t>(m_selLabelIndex)].permille)
            ws.PushDone(std::make_unique<SnapshotCommand>(doc.Uid(), m_connBefore, doc.Snapshot()));
        break;

    case State::SegmentDragging:
    {
        if (m_connDraft.manualPath == m_connOriginal.manualPath || m_connDraft.manualPath.empty())
            break;
        ChartObjects after = m_connBefore;
        for (Connector& c : after.connectors)
            if (c.id == m_connEditId)
                c = m_connDraft;
        ws.Execute(std::make_unique<SnapshotCommand>(doc.Uid(), m_connBefore, std::move(after)));
        break;
    }

    case State::ConnectorEndDragging:
    {
        ChartObjects after = m_connBefore;
        bool changed = false;
        for (Connector& c : after.connectors)
            if (c.id == m_connEditId)
            {
                const ConnectorEnd& before = m_connEditStart ? c.start : c.end;
                const ConnectorEnd& now = m_connEditStart ? m_connDraft.start : m_connDraft.end;
                changed = before.nodeId != now.nodeId || before.side != now.side || before.permille != now.permille ||
                          (!now.Attached() && (!(before.point == now.point) || before.arm != now.arm));
                c = m_connDraft;
                if (changed)
                    c.manualPath.clear(); // an end moved: back to automatic routing
            }
        if (changed)
            ws.Execute(std::make_unique<SnapshotCommand>(doc.Uid(), m_connBefore, std::move(after)));
        break;
    }

    case State::DividerDragging:
        if (const Node* now = doc.FindNode(m_dividerBefore.id);
            now && (now->titleHeight != m_dividerBefore.titleHeight || !(now->rect == m_dividerBefore.rect)))
        {
            if (IsGroup(now->shape)) // its contents may have moved too: one step for all of it
                ws.PushDone(std::make_unique<SnapshotCommand>(doc.Uid(), m_dividerChart, doc.Snapshot()));
            else
                ws.PushDone(std::make_unique<ReplaceNodesCommand>(
                    doc.Uid(), std::vector<ReplaceNodesCommand::Entry>{ { m_dividerBefore, *now } }));
            ws.SaveActiveDocument();
        }
        break;

    case State::BoxSelecting:
    {
        const Recti box = BoxFromPoints(m_pressWorld, m_boxCurrentWorld);
        if (!MovedPastThreshold(m_pressScreen, MouseScreenPosition()))
        {
            doc.ClearSelection(); // plain click on empty canvas
            break;
        }
        std::vector<int> ids; // touch is enough; locked nodes are not picked
        for (const Node& n : doc.Nodes())
            if (!n.locked && n.rect.Touches(box))
                ids.push_back(n.id);
        doc.SetSelection(std::move(ids));
        std::vector<int> connectors; // connectors too
        for (const Connector& c : doc.Connectors())
            if (ConnectorGeometry::PathTouches(ConnectorGeometry::Path(doc, c), box, ConnectorGeometry::Thickness(c)))
                connectors.push_back(c.id);
        doc.SetConnectorSelection(std::move(connectors));
        break;
    }

    case State::Idle:
        break;
    }

    m_state = State::Idle;
    m_originals.clear();
    m_guides.clear();
    m_pressedNode = -1;
    m_dropTarget = 0;
    m_heldByStrongSnap = false;
    m_topMoved.clear();
    m_connEditId = -1;
    m_snapped = false;
    m_snapNode = -1;
}

bool NodeEditor::ConnectorOnTop(const Document& doc, int cid, const Vec2i& world) const
{
    const int nodeId = HitNode(doc, world);
    if (nodeId < 0)
        return true;
    int connectorPos = -1, nodePos = -1, pos = 0;
    for (const Hierarchy::StackItem& item : Hierarchy::StackOrder(doc))
    {
        if (item.connector && doc.Connectors()[static_cast<size_t>(item.index)].id == cid)
            connectorPos = pos;
        else if (!item.connector && doc.Nodes()[static_cast<size_t>(item.index)].id == nodeId)
            nodePos = pos;
        ++pos;
    }
    return connectorPos > nodePos;
}

bool NodeEditor::NoteAt(const Document& doc, const Vec2i& world) const
{
    const Node* top = doc.FindNode(HitNode(doc, world));
    return top && top->shape == ObjectKind::Note;
}

int NodeEditor::CreateNodeAt(Document& doc, const GridSettings& grid, const Vec2i& world, ObjectKind shape)
{
    Node node;
    node.id = doc.TakeNextId();
    node.shape = shape;
    ApplyNewObjectDefaults(node);
    const ProjectSettings& settings = Settings::Current();
    int w = IsRound(shape) ? settings.roundSize : settings.nodeWidth;
    int h = IsRound(shape) ? settings.roundSize : settings.nodeHeight;
    if (shape == ObjectKind::Note)
    {
        w = settings.noteWidth;
        h = settings.noteHeight;
    }
    else if (shape == ObjectKind::Text) // sized to its (placeholder) text
    {
        const Vec2i size = TextLayout::TextObjectSize(node);
        w = size.x;
        h = size.y;
    }
    node.rect = { world.x - w / 2, world.y - h / 2, w, h };
    const Vec2i snapped = ApplySnap(node.rect.Position(), grid);
    node.rect.x = snapped.x;
    node.rect.y = snapped.y;
    node.parent = Hierarchy::DeepestGroupAt(doc, world, {}); // created inside a group = its child

    Workspace::GetInstance().Execute(
        std::make_unique<CreateNodeCommand>(doc.Uid(), node, static_cast<int>(doc.Nodes().size())));
    return node.id;
}

void NodeEditor::FinishGroupDrawing(Document& doc)
{
    Recti box = BoxFromPoints(m_pressWorld, m_boxCurrentWorld);
    if (!MovedPastThreshold(m_pressScreen, MouseScreenPosition()))
    {
        const ProjectSettings& settings = Settings::Current(); // a click: default size centred on it
        box = { m_pressWorld.x - settings.groupWidth / 2, m_pressWorld.y - settings.groupHeight / 2,
                settings.groupWidth, settings.groupHeight };
    }
    if (m_snapEnabled)
    {
        const int x0 = SnapValue(box.Left(), m_cellSize), y0 = SnapValue(box.Top(), m_cellSize);
        const int x1 = SnapValue(box.Right(), m_cellSize), y1 = SnapValue(box.Bottom(), m_cellSize);
        box = { x0, y0, x1 - x0, y1 - y0 };
    }
    box.width = std::max(box.width, kMinGroupWidth);
    box.height = std::max(box.height, kMinGroupHeight);

    // Parent: the deepest group the new one sits in. Adopt everything it touches on that same level.
    const int parent = Hierarchy::DeepestGroupContaining(doc, box, {});
    std::vector<int> adopt;
    for (const Node& n : doc.Nodes())
        if (n.parent == parent && n.id != parent && n.rect.Touches(box))
            adopt.push_back(n.id);
    CreateGroup(doc, box, parent, adopt);
}

void NodeEditor::CreateGroup(Document& doc, Recti rect, int parent, const std::vector<int>& adopt)
{
    Node group;
    group.id = doc.TakeNextId();
    group.shape = ObjectKind::Group;
    ApplyNewObjectDefaults(group);
    group.title.text = TextConstants::kDefaultGroupTitle;
    group.parent = parent;
    group.titleHeight = kGroupTitleHeight;
    group.rect = rect;

    // Grow so every adopted child sits inside (+ margin + title bar).
    if (!adopt.empty())
    {
        const Recti b = Hierarchy::Bounds(doc, adopt);
        const int title = TextLayout::TitleHeight(group);
        const int x0 = std::min(rect.Left(), b.Left() - kGroupMargin);
        const int y0 = std::min(rect.Top(), b.Top() - kGroupMargin - title);
        const int x1 = std::max(rect.Right(), b.Right() + kGroupMargin);
        const int y1 = std::max(rect.Bottom(), b.Bottom() + kGroupMargin);
        group.rect = { x0, y0, x1 - x0, y1 - y0 };
    }

    std::vector<ReplaceNodesCommand::Entry> parentChanges;
    for (int id : adopt)
        if (const Node* n = doc.FindNode(id))
        {
            Node after = *n;
            after.parent = group.id;
            parentChanges.push_back({ *n, after });
        }

    // Stack spot: right after the frontmost adopted object (nothing visibly jumps); none: on top.
    int insertAt = static_cast<int>(doc.Nodes().size());
    if (!adopt.empty())
    {
        int front = -1;
        for (int i = 0; i < static_cast<int>(doc.Nodes().size()); ++i)
            if (Hierarchy::Contains(adopt, doc.Nodes()[static_cast<size_t>(i)].id))
                front = i;
        if (front >= 0)
            insertAt = front + 1;
    }

    // One undo step: create + adopt.
    std::vector<std::unique_ptr<Command>> parts;
    parts.push_back(std::make_unique<CreateNodeCommand>(doc.Uid(), group, insertAt));
    if (!parentChanges.empty())
        parts.push_back(std::make_unique<ReplaceNodesCommand>(doc.Uid(), std::move(parentChanges)));
    Workspace::GetInstance().Execute(std::make_unique<CompositeCommand>(std::move(parts)));
    doc.SetSelection({ group.id });
}

void NodeEditor::HandleKeys(Document& doc)
{
    // Del / Ctrl+A / Ctrl+G / Ctrl+L (the same actions as the menus).
    if (IsKeyPressed(KEY_DELETE))
        ActionDelete(doc);
    if (CtrlDown() && IsKeyPressed(KEY_A))
        ActionSelectAll(doc);
    if (CtrlDown() && IsKeyPressed(KEY_G))
        ActionGroup(doc);
    if (CtrlDown() && !ShiftDown() && IsKeyPressed(KEY_L))
        ActionToggleLock(doc);
    if (CtrlDown() && !ShiftDown())
    {
        if (IsKeyPressed(KEY_C))
            ActionCopy(doc);
        else if (IsKeyPressed(KEY_X))
            ActionCut(doc);
        else if (IsKeyPressed(KEY_V))
            ActionPaste(doc);
        else if (IsKeyPressed(KEY_D))
            ActionDuplicate(doc);
    }
    if (CtrlDown() && IsKeyPressed(KEY_RIGHT_BRACKET))
        ActionArrange(doc, ShiftDown() ? ArrangeOp::Front : ArrangeOp::Forward);
    if (CtrlDown() && IsKeyPressed(KEY_LEFT_BRACKET))
        ActionArrange(doc, ShiftDown() ? ArrangeOp::Back : ArrangeOp::Backward);
}

// ------------------------------------------------------------------------------------------------
// Actions (menus + shortcuts)
// ------------------------------------------------------------------------------------------------

void NodeEditor::ClearSelection(Document& doc)
{
    doc.ClearSelection();
    m_selLabelConn = m_selLabelIndex = -1;
}

void NodeEditor::DeleteLabel(Document& doc, int connectorId, int index)
{
    const Connector* c = doc.FindConnector(connectorId);
    if (!c || index < 0 || index >= static_cast<int>(c->labels.size()))
        return;
    ChartObjects before = doc.Snapshot();
    ChartObjects after = before;
    for (Connector& a : after.connectors)
        if (a.id == connectorId)
            a.labels.erase(a.labels.begin() + index);
    m_selLabelConn = m_selLabelIndex = -1;
    Workspace::GetInstance().Execute(std::make_unique<SnapshotCommand>(doc.Uid(), std::move(before), std::move(after)));
}

void NodeEditor::ActionDelete(Document& doc)
{
    if (const Connector* c = doc.FindConnector(m_selLabelConn);
        c && m_selLabelIndex >= 0 && m_selLabelIndex < static_cast<int>(c->labels.size()))
    {
        DeleteLabel(doc, m_selLabelConn, m_selLabelIndex);
        return;
    }
    // Groups with children: ask first (Delete all / Keep contents / Cancel).
    DeleteGroupsRequest request;
    for (int id : doc.Selection())
        if (const Node* n = doc.FindNode(id); n && !n->locked && IsGroup(n->shape))
            if (const std::vector<int> inside = Hierarchy::Descendants(doc, id); !inside.empty())
            {
                if (request.groups++ == 0)
                    request.firstName = n->title.text;
                request.children += static_cast<int>(inside.size());
            }
    if (request.groups > 0)
        m_deleteGroupsRequest = request;
    else
        DeleteSelection(doc);
}

void NodeEditor::ActionSelectAll(Document& doc)
{
    std::vector<int> ids;
    for (const Node& n : doc.Nodes())
        ids.push_back(n.id);
    doc.SetSelection(std::move(ids));
    std::vector<int> connectors;
    for (const Connector& c : doc.Connectors())
        connectors.push_back(c.id);
    doc.SetConnectorSelection(std::move(connectors));
    m_selLabelConn = m_selLabelIndex = -1;
}

namespace
{
    // Nearest multiple of the grid.
    int RoundToGrid(int v)
    {
        const int g = std::max(1, Settings::GridSize());
        return (v >= 0 ? (v + g / 2) / g : -((-v + g / 2) / g)) * g;
    }

    // Adds the copies as ONE undo step and selects them.
    void Paste(Document& doc, const Clipboard::Content& content, const Clipboard::Placement& placement)
    {
        std::vector<int> nodes, connectors;
        ChartObjects before = doc.Snapshot();
        ChartObjects after = Clipboard::PasteInto(doc, content, placement, nodes, connectors);
        Workspace::GetInstance().Execute(std::make_unique<SnapshotCommand>(doc.Uid(), std::move(before), std::move(after)));
        doc.SetSelection(std::move(nodes));
        doc.SetConnectorSelection(std::move(connectors));
    }

    // Centre of what was copied (objects; a lone free connector: its free points).
    std::optional<Vec2i> ContentCentre(const Clipboard::Content& c)
    {
        int x0 = INT_MAX, y0 = INT_MAX, x1 = INT_MIN, y1 = INT_MIN;
        const auto add = [&](int x, int y) {
            x0 = std::min(x0, x);
            y0 = std::min(y0, y);
            x1 = std::max(x1, x);
            y1 = std::max(y1, y);
        };
        for (const Node& n : c.nodes)
        {
            add(n.rect.x, n.rect.y);
            add(n.rect.Right(), n.rect.Bottom());
        }
        if (c.nodes.empty())
            for (const Connector& k : c.connectors)
                for (const ConnectorEnd* e : { &k.start, &k.end })
                    if (!e->Attached() && !e->arm)
                        add(e->point.x, e->point.y);
        if (x0 > x1)
            return std::nullopt;
        return Vec2i{ (x0 + x1) / 2, (y0 + y1) / 2 };
    }
}

void NodeEditor::ActionCopy(const Document& doc)
{
    Clipboard::Content content = Clipboard::FromSelection(doc);
    if (content.Empty())
        return;
    Clipboard::Set(std::move(content));
}

void NodeEditor::ActionCut(Document& doc)
{
    if (!CanCopy(doc))
        return;
    ActionCopy(doc);
    DeleteSelection(doc, /*keepGroupContents*/ false); // a cut group takes its contents with it (they were copied)
}

bool NodeEditor::CanPaste() const
{
    return Clipboard::Get() != nullptr;
}

void NodeEditor::ActionPaste(Document& doc)
{
    Clipboard::Content* content = Clipboard::Get();
    if (!content)
        return;
    ++content->pastes; // each Ctrl+V steps one grid cell further: copies don't stack
    const int step = std::max(1, Settings::GridSize()) * content->pastes;
    Clipboard::Placement placement;
    placement.offset = { step, step };
    placement.keepParents = content->chartUid == doc.Uid(); // same chart: stays in the original's group
    Paste(doc, *content, placement);
}

void NodeEditor::ActionPasteAt(Document& doc, const Vec2i& world)
{
    const Clipboard::Content* content = Clipboard::Get();
    if (!content)
        return;
    // The copies' centre lands on the mouse (with Snap on: on the nearest grid point).
    const Vec2i centre = ContentCentre(*content).value_or(world);
    const Vec2i target = m_snapEnabled ? Vec2i{ RoundToGrid(world.x), RoundToGrid(world.y) } : world;
    Clipboard::Placement placement;
    placement.offset = { target.x - centre.x, target.y - centre.y };
    placement.rootParent = Hierarchy::DeepestGroupAt(doc, world, {}); // pasted on a group's board: joins it
    Paste(doc, *content, placement);
}

void NodeEditor::ActionDuplicate(Document& doc)
{
    const Clipboard::Content content = Clipboard::FromSelection(doc);
    if (content.Empty())
        return;
    const int step = std::max(1, Settings::GridSize());
    Clipboard::Placement placement;
    placement.offset = { step, step };
    placement.keepParents = true;
    Paste(doc, content, placement);
}

void NodeEditor::ActionArrange(Document& doc, ArrangeOp op)
{
    if (doc.Selection().empty() && doc.SelectedConnectors().empty())
        return;
    ChartObjects before = doc.Snapshot();
    ChartObjects after = before;
    std::vector<Node>& nodes = after.nodes;

    // Siblings: everything with the same parent (groups and objects alike; a group's contents go with it).
    std::vector<int> done;
    for (int id : doc.Selection())
    {
        const Node* n = doc.FindNode(id);
        if (!n || std::find(done.begin(), done.end(), n->parent) != done.end())
            continue;
        done.push_back(n->parent);

        std::vector<size_t> slots; // positions in the list that hold these siblings (kept)
        for (size_t i = 0; i < nodes.size(); ++i)
            if (nodes[i].parent == n->parent)
                slots.push_back(i);
        std::vector<Node> sib;
        for (size_t s : slots)
            sib.push_back(nodes[s]);
        const auto sel = [&](const Node& x) { return doc.IsSelected(x.id); };

        switch (op)
        {
        case ArrangeOp::Front:
            std::stable_partition(sib.begin(), sib.end(), [&](const Node& x) { return !sel(x); });
            break;
        case ArrangeOp::Back:
            std::stable_partition(sib.begin(), sib.end(), sel);
            break;
        case ArrangeOp::Forward:
            for (int i = static_cast<int>(sib.size()) - 2; i >= 0; --i)
                if (sel(sib[static_cast<size_t>(i)]) && !sel(sib[static_cast<size_t>(i) + 1]))
                    std::swap(sib[static_cast<size_t>(i)], sib[static_cast<size_t>(i) + 1]);
            break;
        case ArrangeOp::Backward:
            for (size_t i = 1; i < sib.size(); ++i)
                if (sel(sib[i]) && !sel(sib[i - 1]))
                    std::swap(sib[i], sib[i - 1]);
            break;
        }
        for (size_t k = 0; k < slots.size(); ++k)
            nodes[slots[k]] = sib[k];
    }

    // Connectors: move their `above` sibling (never below the higher of their own ends).
    std::vector<Connector>& connectors = after.connectors;
    for (Connector& c : connectors)
    {
        if (!doc.IsConnectorSelected(c.id))
            continue;
        const int lowest = Hierarchy::ConnectorLowestAnchor(doc, c);
        if (lowest == 0)
            continue; // no attached end: already on top of its level
        const int level = Hierarchy::ConnectorLevel(doc, c);
        std::vector<int> sib; // siblings at its level, bottom to top
        for (const Node& n : nodes)
            if (n.parent == level)
                sib.push_back(n.id);
        const auto at = [&](int id) { return static_cast<int>(std::find(sib.begin(), sib.end(), id) - sib.begin()); };
        const int lo = at(lowest);
        const int cur = std::max(lo, at(Hierarchy::ConnectorAnchor(doc, c)));
        int target = cur;
        switch (op)
        {
        case ArrangeOp::Front: target = static_cast<int>(sib.size()) - 1; break;
        case ArrangeOp::Back: target = lo; break;
        case ArrangeOp::Forward: target = std::min(cur + 1, static_cast<int>(sib.size()) - 1); break;
        case ArrangeOp::Backward: target = std::max(cur - 1, lo); break;
        }
        if (target >= 0 && target < static_cast<int>(sib.size()))
            c.above = target == lo ? 0 : sib[static_cast<size_t>(target)];
    }
    // Among connectors on the same spot: to front = last, to back = first.
    if (op == ArrangeOp::Front)
        std::stable_partition(connectors.begin(), connectors.end(), [&](const Connector& c) { return !doc.IsConnectorSelected(c.id); });
    else if (op == ArrangeOp::Back)
        std::stable_partition(connectors.begin(), connectors.end(), [&](const Connector& c) { return doc.IsConnectorSelected(c.id); });

    bool changed = false;
    for (size_t i = 0; i < nodes.size(); ++i)
        changed = changed || nodes[i].id != before.nodes[i].id;
    for (size_t i = 0; i < connectors.size(); ++i)
        changed = changed || connectors[i].id != before.connectors[i].id || connectors[i].above != before.connectors[i].above;
    if (changed)
        Workspace::GetInstance().Execute(std::make_unique<SnapshotCommand>(doc.Uid(), std::move(before), std::move(after)));
}

void NodeEditor::ActionGroup(Document& doc)
{
    if (doc.Selection().empty())
        return;
    std::vector<int> top; // ignore objects whose group is also selected
    for (int id : doc.Selection())
    {
        bool ancestorSelected = false;
        for (int other : doc.Selection())
            if (other != id && Hierarchy::IsDescendant(doc, id, other))
                ancestorSelected = true;
        if (!ancestorSelected)
            top.push_back(id);
    }
    const int parent = Hierarchy::CommonParent(doc, top);
    CreateGroup(doc, Hierarchy::Bounds(doc, top), parent, top);
}

void NodeEditor::ActionUngroup(Document& doc)
{
    // Only the selected groups go; their contents stay (and end up selected).
    std::vector<int> groups, contents;
    for (int id : doc.Selection())
        if (const Node* n = doc.FindNode(id); n && IsGroup(n->shape) && !n->locked)
        {
            groups.push_back(id);
            for (const Node& child : doc.Nodes())
                if (child.parent == id)
                    contents.push_back(child.id);
        }
    if (groups.empty())
        return;
    doc.SetSelection(groups);
    doc.SetConnectorSelection({});
    DeleteSelection(doc, /*keepGroupContents*/ true);
    doc.SetSelection(contents);
}

void NodeEditor::ActionRemoveFromGroup(Document& doc)
{
    std::vector<ReplaceNodesCommand::Entry> entries;
    for (int id : doc.Selection())
        if (const Node* n = doc.FindNode(id); n && n->parent != 0 && !n->locked)
        {
            const Node* group = doc.FindNode(n->parent);
            Node after = *n;
            after.parent = group ? group->parent : 0; // up one level
            entries.push_back({ *n, after });
        }
    if (!entries.empty())
        Workspace::GetInstance().Execute(std::make_unique<ReplaceNodesCommand>(doc.Uid(), std::move(entries)));
}

void NodeEditor::ActionFitGroups(Document& doc)
{
    std::vector<ReplaceNodesCommand::Entry> entries;
    for (int id : doc.Selection())
        if (const Node* g = doc.FindNode(id); g && IsGroup(g->shape) && !g->locked)
        {
            Recti fitted{};
            if (Hierarchy::EncapsulateRect(doc, *g, fitted) && !(fitted == g->rect))
            {
                Node after = *g;
                after.rect = fitted;
                entries.push_back({ *g, after });
            }
        }
    if (!entries.empty())
        Workspace::GetInstance().Execute(std::make_unique<ReplaceNodesCommand>(doc.Uid(), std::move(entries)));
}

void NodeEditor::ActionToggleLock(Document& doc)
{
    if (doc.Selection().empty())
        return;
    const bool lock = !SelectionAllLocked(doc);
    std::vector<SetLockedCommand::Entry> entries;
    for (int id : doc.Selection())
        if (const Node* n = doc.FindNode(id); n && n->locked != lock)
            entries.push_back({ id, n->locked, lock });
    if (!entries.empty())
        Workspace::GetInstance().Execute(std::make_unique<SetLockedCommand>(doc.Uid(), std::move(entries)));
}

bool NodeEditor::SelectionAllLocked(const Document& doc) const
{
    bool any = false;
    for (int id : doc.Selection())
        if (const Node* n = doc.FindNode(id))
        {
            if (!n->locked)
                return false;
            any = true;
        }
    return any;
}

std::optional<ObjectKind> NodeEditor::SelectionType(const Document& doc) const
{
    std::optional<ObjectKind> shape;
    for (int id : doc.Selection())
        if (const Node* n = doc.FindNode(id); n && !IsGroup(n->shape) && !IsAnnotation(n->shape))
        {
            if (shape && *shape != n->shape)
                return std::nullopt;
            shape = n->shape;
        }
    return shape;
}

bool NodeEditor::SelectionHas(const Document& doc, bool groups, bool changeable, bool inGroup) const
{
    for (int id : doc.Selection())
        if (const Node* n = doc.FindNode(id); n && !n->locked)
        {
            if (groups && IsGroup(n->shape))
                return true;
            if (changeable && !IsGroup(n->shape) && !IsAnnotation(n->shape))
                return true;
            if (inGroup && n->parent != 0)
                return true;
        }
    return false;
}

void NodeEditor::ActionSetType(Document& doc, ObjectKind shape)
{
    // Node / Junction / Question only. Round ones are square; a Node keeps its box. YES/NO slots drop off
    // Question (its labels stay as normal labels).
    std::vector<ReplaceNodesCommand::Entry> entries;
    for (int id : doc.Selection())
    {
        const Node* n = doc.FindNode(id);
        if (!n || n->locked || IsGroup(n->shape) || IsAnnotation(n->shape) || n->shape == shape)
            continue;
        Node after = *n;
        after.shape = shape;
        if (IsRound(shape) && !IsRound(n->shape))
        {
            const Vec2i centre = n->rect.Center();
            after.title = {};
            const int d = std::max(kMinRoundSize, std::min(n->rect.width, n->rect.height));
            after.rect = { centre.x - d / 2, centre.y - d / 2, d, d };
        }
        if (shape == ObjectKind::Node)
            after.titleHeight = TextConstants::kDefaultTitleHeight;
        if (shape != ObjectKind::Question)
            after.yesConnector = after.noConnector = 0;
        TextLayout::FitHeight(after);
        entries.push_back({ *n, after });
    }
    if (!entries.empty())
        Workspace::GetInstance().Execute(std::make_unique<ReplaceNodesCommand>(doc.Uid(), std::move(entries)));
}

void NodeEditor::CreateLabelAndEdit(Document& doc, int connectorId, const Vec2i& world, const Vec2i& screen)
{
    const Connector* c = doc.FindConnector(connectorId);
    if (!c)
        return;
    const ChartObjects before = doc.Snapshot();
    Connector edited = *c;
    ConnectorLabel label;
    label.fontSize = Settings::Current().labelSize;
    label.permille = ConnectorGeometry::PermilleAt(ConnectorGeometry::Path(doc, edited), world);
    edited.labels.push_back(label);
    doc.ReplaceConnector(edited);
    doc.SetSelection({});
    doc.SetConnectorSelection({});
    m_selLabelConn = connectorId;
    m_selLabelIndex = static_cast<int>(edited.labels.size()) - 1;
    EditRequest request{ -1, TextSectionId::Body, screen };
    request.connectorId = connectorId;
    request.labelIndex = m_selLabelIndex;
    request.newLabel = true;
    request.before = before;
    m_editRequest = request;
    m_state = State::Idle;
}

void NodeEditor::ActionEditLabel(Document& doc, int connectorId, int index, const Vec2i& screen)
{
    const Connector* c = doc.FindConnector(connectorId);
    if (!c || index < 0 || index >= static_cast<int>(c->labels.size()))
        return;
    EditRequest request{ -1, TextSectionId::Body, screen };
    request.connectorId = connectorId;
    request.labelIndex = index;
    request.before = doc.Snapshot();
    m_editRequest = request;
}

void NodeEditor::ActionEditText(Document& doc, int nodeId, const CanvasCamera& camera)
{
    const Node* n = doc.FindNode(nodeId);
    if (!n || n->locked)
        return;
    const TextSectionId section = IsGroup(n->shape) ? TextSectionId::Title : TextSectionId::Body;
    const Recti area = TextLayout::SectionRect(*n, section);
    doc.SetSelection({ nodeId });
    m_editRequest = EditRequest{ nodeId, section, camera.WorldToScreen({ area.Right() - 1, area.Bottom() - 1 }) };
}

void NodeEditor::ActionAddNodeAt(Document& doc, const GridSettings& grid, const Vec2i& world, const Vec2i& screen,
                                 ObjectKind shape)
{
    const int id = CreateNodeAt(doc, grid, world, shape);
    if (id <= 0)
        return;
    doc.SetSelection({ id });
    doc.SetConnectorSelection({});
    if (IsAnnotation(shape)) // Text / Note: type straight away
        m_editRequest = EditRequest{ id, TextSectionId::Body, screen };
}

namespace
{
    bool Equal(const Color& a, const Color& b) { return Style::Same(a, b); }
    bool Equal(int a, int b) { return a == b; }
    bool Equal(bool a, bool b) { return a == b; }
    bool Equal(const std::string& a, const std::string& b) { return a == b; }
    bool SameOpt(const std::optional<Color>& a, const std::optional<Color>& b)
    {
        return a.has_value() == b.has_value() && (!a || Style::Same(*a, *b));
    }

    template <typename T>
    void Collect(std::optional<T>& shared, bool& first, bool& mixed, const T& value)
    {
        if (mixed)
            return;
        if (first)
        {
            shared = value;
            first = false;
        }
        else if (!Equal(*shared, value))
        {
            shared.reset();
            mixed = true;
        }
    }

    struct Collector // one shared value across the selection (or none if mixed)
    {
        bool first = true, mixed = false;
    };
}

NodeEditor::StyleState NodeEditor::QueryStyle(const Document& doc) const
{
    StyleState st;
    Collector fill, outline, width, text, size, header, line, thick, sep, bold, italic, under, strike, hal, val, font;
    // Every character counts (rich text): its own colour / size, or the section's default.
    const auto textOf = [&](const TextSection& section, Color base) {
        st.text = true;
        Collect(st.font, font.first, font.mixed, section.fontFamily);
        std::vector<CharStyle> chars = RichText::Expand(static_cast<int>(section.text.size()), section.runs);
        if (chars.empty())
            chars.push_back({}); // empty text: its defaults
        for (const CharStyle& c : chars)
        {
            Collect(st.textColour, text.first, text.mixed, c.colour ? *c.colour : base);
            Collect(st.textSize, size.first, size.mixed, c.size ? *c.size : section.fontSize);
            Collect(st.bold, bold.first, bold.mixed, c.bold);
            Collect(st.italic, italic.first, italic.mixed, c.italic);
            Collect(st.underline, under.first, under.mixed, c.underline);
            Collect(st.strike, strike.first, strike.mixed, c.strike);
        }
    };
    for (int id : doc.Selection())
    {
        const Node* n = doc.FindNode(id);
        if (!n || n->locked)
            continue;
        if (Style::HasShape(*n))
        {
            st.shapes = true;
            Collect(st.fill, fill.first, fill.mixed, Style::Fill(*n));
            Collect(st.outline, outline.first, outline.mixed, Style::Outline(*n));
            Collect(st.outlineWidth, width.first, width.mixed, Style::OutlineWidth(*n));
        }
        if (IsGroup(n->shape))
        {
            st.groups = true;
            Collect(st.header, header.first, header.mixed, Style::Header(*n));
            Collect(st.separatorWidth, sep.first, sep.mixed, Style::SeparatorWidth(*n));
        }
        const TextSectionId sid = IsGroup(n->shape) ? TextSectionId::Title : TextSectionId::Body;
        textOf(n->Section(sid), Style::Text(*n));
        st.vAlignAllowed = true;
        Collect(st.hAlign, hal.first, hal.mixed, static_cast<int>(TextLayout::HAlignOf(*n, sid)));
        Collect(st.vAlign, val.first, val.mixed, static_cast<int>(TextLayout::VAlignOf(*n, sid)));
    }
    for (const Connector& c : doc.Connectors())
    {
        const bool selected = doc.IsConnectorSelected(c.id);
        if (selected)
        {
            st.lines = true;
            Collect(st.lineColour, line.first, line.mixed, c.colour);
            Collect(st.thickness, thick.first, thick.mixed, ConnectorGeometry::Thickness(c));
        }
        for (int i = 0; i < static_cast<int>(c.labels.size()); ++i)
            if (selected || (c.id == m_selLabelConn && i == m_selLabelIndex))
            {
                const ConnectorLabel& l = c.labels[static_cast<size_t>(i)];
                TextSection section;
                section.text = l.text;
                section.fontSize = l.fontSize;
                section.runs = l.runs;
                textOf(section, Style::LabelText(l));
                Collect(st.hAlign, hal.first, hal.mixed, static_cast<int>(l.hAlign.value_or(HAlign::Centre)));
            }
    }
    return st;
}

bool NodeEditor::SelectionHasCustomHeader(const Document& doc) const
{
    for (int id : doc.Selection())
        if (const Node* n = doc.FindNode(id); n && !n->locked && IsGroup(n->shape) && n->style.header)
            return true;
    return false;
}

namespace
{
    // Whole-text styling (objects / labels selected, not editing): flags go on every character; a colour /
    // size becomes the text's own and the per-character overrides of it are dropped.
    void StyleWholeSection(TextSection& section, NodeEditor::StyleProp prop, int value)
    {
        using P = NodeEditor::StyleProp;
        const int len = static_cast<int>(section.text.size());
        switch (prop)
        {
        case P::Bold:      RichText::Modify(len, section.runs, 0, len, [&](CharStyle& c) { c.bold = value != 0; }); break;
        case P::Italic:    RichText::Modify(len, section.runs, 0, len, [&](CharStyle& c) { c.italic = value != 0; }); break;
        case P::Underline: RichText::Modify(len, section.runs, 0, len, [&](CharStyle& c) { c.underline = value != 0; }); break;
        case P::Strike:    RichText::Modify(len, section.runs, 0, len, [&](CharStyle& c) { c.strike = value != 0; }); break;
        case P::TextColour: RichText::Modify(len, section.runs, 0, len, [](CharStyle& c) { c.colour.reset(); }); break;
        case P::TextSize:
            section.fontSize = value;
            RichText::Modify(len, section.runs, 0, len, [](CharStyle& c) { c.size.reset(); });
            break;
        default:
            break;
        }
    }

    bool IsTextProp(NodeEditor::StyleProp p)
    {
        using P = NodeEditor::StyleProp;
        return p == P::TextColour || p == P::TextSize || p == P::Bold || p == P::Italic || p == P::Underline ||
               p == P::Strike || p == P::HAlign || p == P::Font;
    }
}

void NodeEditor::ApplyFont(Document& doc, const std::string& family)
{
    m_applyFontFamily = family == TextConstants::kDefaultFontFamily ? std::string{} : family;
    ApplyStyle(doc, StyleProp::Font, {}, 0);
}

void NodeEditor::ApplyStyle(Document& doc, StyleProp prop, Color colour, int value, bool resetCustomHeaders)
{
    ChartObjects before = doc.Snapshot();
    ChartObjects after = before;
    bool changed = false;

    for (Node& n : after.nodes)
    {
        if (!doc.IsSelected(n.id) || n.locked)
            continue;
        const Node old = n;
        switch (prop)
        {
        case StyleProp::Fill:
            if (Style::HasShape(n))
            {
                n.style.fill = colour;
                if (resetCustomHeaders)
                    n.style.header.reset(); // header follows the new body again
            }
            break;
        case StyleProp::Outline:
            if (Style::HasShape(n))
                n.style.outline = colour;
            break;
        case StyleProp::OutlineWidth:
            if (Style::HasShape(n))
                n.style.outlineWidth = value;
            break;
        case StyleProp::Header:
            if (IsGroup(n.shape))
                n.style.header = colour;
            break;
        case StyleProp::SeparatorWidth:
            if (IsGroup(n.shape))
                n.style.separatorWidth = value;
            break;
        case StyleProp::TextColour:
            n.style.text = colour;
            StyleWholeSection(IsGroup(n.shape) ? n.title : n.body, prop, value);
            break;
        case StyleProp::HAlign:
        {
            const TextSectionId sid = IsGroup(n.shape) ? TextSectionId::Title : TextSectionId::Body;
            n.Section(sid).hAlign = TextLayout::HAlignForStore(n, sid, static_cast<HAlign>(value));
            break;
        }
        case StyleProp::VAlign:
        {
            const TextSectionId sid = IsGroup(n.shape) ? TextSectionId::Title : TextSectionId::Body;
            n.Section(sid).vAlign = TextLayout::VAlignForStore(n, sid, static_cast<VAlign>(value));
            break;
        }
        case StyleProp::Font:
            (IsGroup(n.shape) ? n.title : n.body).fontFamily = m_applyFontFamily;
            TextLayout::FitHeight(n); // another font can need more room
            break;
        case StyleProp::TextSize:
        case StyleProp::Bold:
        case StyleProp::Italic:
        case StyleProp::Underline:
        case StyleProp::Strike:
            StyleWholeSection(IsGroup(n.shape) ? n.title : n.body, prop, value);
            TextLayout::FitHeight(n); // grows to fit (Text objects resize exactly)
            break;
        case StyleProp::LineColour:
        case StyleProp::Thickness:
            break;
        }
        changed = changed || !SameOpt(old.style.fill, n.style.fill) || !SameOpt(old.style.outline, n.style.outline) ||
                  old.style.outlineWidth != n.style.outlineWidth || old.style.separatorWidth != n.style.separatorWidth || !SameOpt(old.style.header, n.style.header) ||
                  !SameOpt(old.style.text, n.style.text) || !(old.body == n.body) || !(old.title == n.title) ||
                  !(old.rect == n.rect);
    }

    for (Connector& c : after.connectors)
    {
        const bool selected = doc.IsConnectorSelected(c.id);
        if (selected && prop == StyleProp::LineColour && !Style::Same(c.colour, colour))
        {
            c.colour = colour;
            changed = true;
        }
        if (selected && prop == StyleProp::Thickness && c.thickness != value)
        {
            c.thickness = value;
            changed = true;
        }
        if (!IsTextProp(prop))
            continue;
        for (int i = 0; i < static_cast<int>(c.labels.size()); ++i)
        {
            if (!selected && !(c.id == m_selLabelConn && i == m_selLabelIndex))
                continue;
            ConnectorLabel& l = c.labels[static_cast<size_t>(i)];
            TextSection section;
            section.text = l.text;
            section.fontSize = l.fontSize;
            section.runs = l.runs;
            const TextSection oldSection = section;
            const std::optional<Color> oldColour = l.textColour;
            if (prop == StyleProp::TextColour)
                l.textColour = colour;
            if (prop == StyleProp::Font && l.fontFamily != m_applyFontFamily)
            {
                l.fontFamily = m_applyFontFamily;
                changed = true;
            }
            if (prop == StyleProp::HAlign)
            {
                const auto a = static_cast<HAlign>(value);
                const std::optional<HAlign> stored = a == HAlign::Centre ? std::nullopt : std::optional<HAlign>(a);
                changed = changed || stored != l.hAlign;
                l.hAlign = stored;
            }
            StyleWholeSection(section, prop, value);
            l.fontSize = section.fontSize;
            l.runs = section.runs;
            changed = changed || !(section == oldSection) || !SameOpt(oldColour, l.textColour);
        }
    }

    if (changed)
        Workspace::GetInstance().Execute(std::make_unique<SnapshotCommand>(doc.Uid(), std::move(before), std::move(after)));
}

NodeEditor::MenuTarget NodeEditor::PrepareContextMenu(Document& doc, const CanvasCamera& camera,
                                                      const Vec2i& screen)
{
    // What is under the mouse (same as clicks): whatever is drawn on top (labels with their line) > canvas.
    // The target gets selected (unless it already is part of the selection).
    MenuTarget target;
    target.world = camera.ScreenToWorld(screen);
    int index = -1;
    if (const int cid = HitLabel(doc, camera, screen, index); cid >= 0 && ConnectorOnTop(doc, cid, target.world))
    {
        target.kind = MenuTarget::Kind::Label;
        target.id = cid;
        target.labelIndex = index;
        doc.SetSelection({});
        doc.SetConnectorSelection({});
        m_selLabelConn = cid;
        m_selLabelIndex = index;
        return target;
    }
    m_selLabelConn = m_selLabelIndex = -1;
    if (const int cid = HitConnector(doc, camera, target.world); cid >= 0 && ConnectorOnTop(doc, cid, target.world))
    {
        target.kind = MenuTarget::Kind::Connector;
        target.id = cid;
        if (!doc.IsConnectorSelected(cid))
        {
            doc.SetSelection({});
            doc.SetConnectorSelection({ cid });
        }
        return target;
    }
    if (const int id = HitNode(doc, target.world); id >= 0)
    {
        target.kind = MenuTarget::Kind::Object;
        target.id = id;
        if (!doc.IsSelected(id))
        {
            doc.SetSelection({ id });
            doc.SetConnectorSelection({});
        }
        return target;
    }
    target.kind = MenuTarget::Kind::Canvas;
    return target;
}

// ------------------------------------------------------------------------------------------------
// Draw (screen space so outlines stay crisp at any zoom)
// ------------------------------------------------------------------------------------------------

namespace
{
    void DrawConnector(const Document& doc, const CanvasCamera& camera, const Connector& c, Color colour);
}

void NodeEditor::Draw(const Document& doc, const CanvasCamera& camera) const
{
    const Recti view = camera.Viewport();
    BeginScissorMode(view.x, view.y, view.width, view.height); // keep drawing inside the canvas

    // One object (groups, nodes, Text, Notes all share this).
    const auto drawNode = [&](const Node& node) {
        const Recti sr = ScreenRect(camera, node.rect);
        if (!sr.Touches(view))
            return;

        // Style (11b): stored override or default. Outline width scales with zoom (like connectors).
        const Color fill = Style::Fill(node);
        const Color plainOutline = Style::Outline(node);
        const int outlinePx = std::max(1, camera.WorldLengthToScreen(Style::OutlineWidth(node)));
        Color outline = plainOutline;
        if (doc.IsSelected(node.id))
            outline = ColourConstants::kNodeSelectedOutline;
        else if (node.locked)
            outline = ColourConstants::kNodeLockedOutline;
        else if (node.id == m_hoverNode)
            outline = ColourConstants::kNodeHoverOutline;

        if (IsRound(node.shape))
        {
            // raylib boundary: centre + radius as floats (half pixels allowed)
            const Vector2 centre{ sr.x + sr.width / 2.0f, sr.y + sr.height / 2.0f };
            const float radius = sr.width / 2.0f;
            DrawCircleV(centre, radius, fill);
            DrawRing(centre, radius - static_cast<float>(outlinePx), radius, 0.0f, 360.0f, kCircleSegments,
                     outline);

            if (node.shape == ObjectKind::Question)
            {
                // "?" badge on the top-right of the circle (45 degrees), so Question nodes stand out.
                const float offset = radius * 0.7071f;
                const Vector2 badge{ centre.x + offset, centre.y - offset };
                DrawCircleV(badge, static_cast<float>(kQuestionBadgeRadius), outline);
                const int fontPx = kQuestionBadgeRadius * 2 - 4;
                const int w = FontCache::GetInstance().MeasureWidth("?", fontPx);
                FontCache::GetInstance().DrawLine("?", { static_cast<int>(badge.x) - w / 2,
                                                         static_cast<int>(badge.y) - fontPx / 2 }, fontPx,
                                                  fill);
            }
        }
        else if (node.shape == ObjectKind::Text)
        {
            // No fill / outline: a dashed outline only while hovered or selected.
            if (doc.IsSelected(node.id) || node.id == m_hoverNode || node.locked)
                DrawDashedRect(sr, doc.IsSelected(node.id) ? ColourConstants::kNodeSelectedOutline
                                                           : ColourConstants::kTextObjectOutline);
        }
        else if (node.shape == ObjectKind::Note)
        {
            const bool plain = !doc.IsSelected(node.id) && !node.locked && node.id != m_hoverNode;
            DrawRectangle(sr.x, sr.y, sr.width, sr.height, fill);
            DrawRectangleLinesEx(ToRectangle(sr), static_cast<float>(outlinePx), plain ? plainOutline : outline);
        }
        else if (IsGroup(node.shape))
        {
            DrawRectangle(sr.x, sr.y, sr.width, sr.height, fill);
            const int titleBottom = camera.WorldToScreen({ 0, TextLayout::DividerY(node) }).y;
            DrawRectangle(sr.x, sr.y, sr.width, titleBottom - sr.y, Style::Header(node)); // header

            // Lighter grid on the board (same world lines as the canvas; main lines counted locally).
            const int boardTop = TextLayout::DividerY(node);
            const Recti board{ node.rect.x, boardTop, node.rect.width, node.rect.Bottom() - boardTop };
            if (m_showGroupGrid) // View > Show group grid
            {
                GridSettings boardGrid = GridSettings::Default();
                boardGrid.cellSize = m_cellSize > 0 ? m_cellSize : boardGrid.cellSize;
                DrawBoardGrid(camera, boardGrid, board, ColourConstants::kGroupGridDot,
                              ColourConstants::kGroupGridMajorDot);
            }
            const bool plain = !doc.IsSelected(node.id) && !node.locked && node.id != m_hoverNode;
            DrawRectangleLinesEx(ToRectangle(sr), static_cast<float>(outlinePx), plain ? plainOutline : outline);

            // Title bar line.
            const int titleY = camera.WorldToScreen({ 0, TextLayout::DividerY(node) }).y;
            const int sepPx = std::max(1, camera.WorldLengthToScreen(Style::SeparatorWidth(node)));
            DrawRectangle(sr.x, titleY - sepPx / 2, sr.width, sepPx, ColourConstants::kNodeDivider);

            // Lights up while something is dragged onto it (drop = join this group).
            if (node.id == m_dropTarget && m_state == State::Dragging)
                DrawRectangleLinesEx(ToRectangle(sr.Expanded(kDropTargetOutline)),
                                     static_cast<float>(kDropTargetOutline), ColourConstants::kDropTarget);
        }
        else
        {
            DrawRectangle(sr.x, sr.y, sr.width, sr.height, fill);
            DrawRectangleLinesEx(ToRectangle(sr), static_cast<float>(outlinePx), outline);
        }

        // Empty Text / Note: a grey placeholder (drawn only, never stored) so it can still be found.
        if (IsAnnotation(node.shape) && node.body.text.empty())
        {
            Node hint = node;
            hint.body.text = node.shape == ObjectKind::Text ? TextConstants::kTextPlaceholder
                                                           : TextConstants::kNotePlaceholder;
            hint.body.runs.clear();
            const TextLayout::ScreenText placed = TextLayout::PlaceOnScreen(hint, TextSectionId::Body, camera);
            TextLayout::DrawPlaced(placed, hint.body, ColourConstants::kEmptyTextHint);
        }

        // Title + body text (centred).
        for (const TextSectionId section : { TextSectionId::Title, TextSectionId::Body })
        {
            const TextSection& text = node.Section(section);
            // Groups show their title; nodes show their body (one text area).
            if (text.text.empty() || (section == TextSectionId::Title) != IsGroup(node.shape))
                continue;
            const TextLayout::ScreenText placed = TextLayout::PlaceOnScreen(node, section, camera);
            TextLayout::DrawPlaced(placed, text, Style::Text(node)); // styled runs; tiny text = grey lines
        }

        if (node.locked)
        {
            if (IsRound(node.shape)) // inside the circle, top centre (DrawLockMark uses the rect's top-right)
                DrawLockMark({ sr.x + sr.width / 2 - kLockMarkSize / 2, sr.y + sr.height / 8 - 4,
                               kLockMarkSize + 4, kLockMarkSize });
            else
                DrawLockMark(sr);
        }
        };

    // One stack: objects and connectors in creation order, groups with their contents.
    for (const Hierarchy::StackItem& item : Hierarchy::StackOrder(doc))
    {
        if (!item.connector)
        {
            drawNode(doc.Nodes()[static_cast<size_t>(item.index)]);
            continue;
        }
        const Connector& c = doc.Connectors()[static_cast<size_t>(item.index)];
        if (c.id == m_connEditId && (m_state == State::ConnectorEndDragging || m_state == State::SegmentDragging))
            continue; // drawn as the live draft (on top)
        Color colour = c.colour;
        if (doc.IsConnectorSelected(c.id))
            colour = ColourConstants::kConnectorSelected;
        else if (c.id == m_hoverConnector)
            colour = ColourConstants::kConnectorHover;
        DrawConnector(doc, camera, c, colour);
        DrawLabels(doc, camera, c);
    }

    DrawConnectorOverlays(doc, camera); // the connector being drawn / dragged, end handles of selected ones

    // Pivots: of the hovered object, or of the object a dragged connector end is over.
    if (m_state == State::ConnectorCreating || m_state == State::ConnectorEndDragging)
        DrawPivots(doc, camera, m_snapNode);
    else if (m_state == State::Idle)
        DrawPivots(doc, camera, m_pivotNode);

    // Resize handles (one selected, unlocked node).
    if (const Node* node = SingleResizableNode(doc))
    {
        const Recti sr = ScreenRect(camera, node->rect);
        for (int h = 0; h < 8; ++h)
        {
            const Recti hr = HandleScreenRect(sr, h);
            DrawRectangle(hr.x, hr.y, hr.width, hr.height, ColourConstants::kHandleFill);
            DrawRectangleLines(hr.x, hr.y, hr.width, hr.height, ColourConstants::kHandleOutline);
        }
    }

    // Alignment guides.
    for (const GuideLine& g : m_guides)
    {
        if (g.vertical)
        {
            const Vec2i a = camera.WorldToScreen({ g.pos, g.from });
            const Vec2i b = camera.WorldToScreen({ g.pos, g.to });
            DrawRectangle(a.x, a.y, 1, b.y - a.y, ColourConstants::kAlignmentGuide);
        }
        else
        {
            const Vec2i a = camera.WorldToScreen({ g.from, g.pos });
            const Vec2i b = camera.WorldToScreen({ g.to, g.pos });
            DrawRectangle(a.x, a.y, b.x - a.x, 1, ColourConstants::kAlignmentGuide);
        }
    }

    // Selection box / new group preview.
    if (m_state == State::BoxSelecting || m_state == State::GroupDrawing)
    {
        const Recti sr = ScreenRect(camera, BoxFromPoints(m_pressWorld, m_boxCurrentWorld));
        DrawRectangle(sr.x, sr.y, sr.width, sr.height, ColourConstants::kSelectionBoxFill);
        DrawRectangleLines(sr.x, sr.y, sr.width, sr.height, ColourConstants::kSelectionBoxOutline);
    }

    EndScissorMode();
}

// ------------------------------------------------------------------------------------------------
// Connector drawing (screen space)
// ------------------------------------------------------------------------------------------------

namespace
{
    // Thick orthogonal segment as a rectangle (crisp, any thickness).
    void DrawSegment(const Vec2i& a, const Vec2i& b, int t, Color colour)
    {
        const int half = t / 2;
        const int x0 = std::min(a.x, b.x), y0 = std::min(a.y, b.y);
        DrawRectangle(x0 - half, y0 - half, std::abs(a.x - b.x) + t, std::abs(a.y - b.y) + t, colour);
    }

    void DrawConnector(const Document& doc, const CanvasCamera& camera, const Connector& c, Color colour)
    {
        using namespace ConnectorConstants;
        const std::vector<Vec2i> path = ConnectorGeometry::Path(doc, c);
        if (path.size() < 2)
            return;

        const int thickWorld = ConnectorGeometry::Thickness(c);
        const int t = std::max(1, camera.WorldLengthToScreen(thickWorld));
        std::vector<Vec2i> pts;
        for (const Vec2i& p : path)
            pts.push_back(camera.WorldToScreen(p));

        // End arrow: shorten the last segment so the line stops at the arrow's base.
        const int arrowLen = std::max(kMinArrowLength, camera.WorldLengthToScreen(thickWorld * kArrowLengthFactor));
        const int arrowHalf = std::max(kMinArrowLength / 2, camera.WorldLengthToScreen(thickWorld * kArrowWidthFactor) / 2);
        const Vec2i tip = pts.back();
        const Vec2i prev = pts[pts.size() - 2];
        const Vec2i dir{ (tip.x > prev.x) - (tip.x < prev.x), (tip.y > prev.y) - (tip.y < prev.y) };
        if (c.endHead == ArrowHead::Arrow)
        {
            const int segLen = std::abs(tip.x - prev.x) + std::abs(tip.y - prev.y);
            const int cut = std::min(arrowLen, segLen);
            pts.back() = { tip.x - dir.x * cut, tip.y - dir.y * cut };
        }

        for (size_t i = 1; i < pts.size(); ++i)
            DrawSegment(pts[i - 1], pts[i], t, colour);

        if (c.endHead == ArrowHead::Arrow && (dir.x != 0 || dir.y != 0))
        {
            const Vec2i base{ tip.x - dir.x * arrowLen, tip.y - dir.y * arrowLen };
            const Vec2i side{ -dir.y * arrowHalf, dir.x * arrowHalf }; // perpendicular
            Vector2 v1 = ToVector2(tip), v2 = ToVector2(base + side), v3 = ToVector2(base - side);
            // raylib wants counter-clockwise vertices (on screen): fix the order if needed.
            const float cross = (v2.x - v1.x) * (v3.y - v1.y) - (v2.y - v1.y) * (v3.x - v1.x);
            if (cross > 0)
                std::swap(v2, v3);
            DrawTriangle(v1, v2, v3, colour);
        }
        if (c.startHead == ArrowHead::Circle)
        {
            const float r = static_cast<float>(std::max(kMinStartDot, camera.WorldLengthToScreen(thickWorld * kStartDotFactor)));
            DrawCircleV(ToVector2(pts.front()), r, colour);
        }
        if (c.endHead == ArrowHead::Circle)
        {
            const float r = static_cast<float>(std::max(kMinStartDot, camera.WorldLengthToScreen(thickWorld * kStartDotFactor)));
            DrawCircleV(ToVector2(tip), r, colour);
        }
    }
}

void NodeEditor::DrawLabels(const Document& doc, const CanvasCamera& camera, const Connector& c) const
{
    for (int i = 0; i < static_cast<int>(c.labels.size()); ++i)
    {
        const Node box = ConnectorGeometry::LabelBox(doc, c, i);
        const Recti visible = ConnectorGeometry::LabelRect(doc, c, i);
        const Vec2i a = camera.WorldToScreen(visible.Position());
        const Vec2i b = camera.WorldToScreen({ visible.Right(), visible.Bottom() });
        const Recti sr{ a.x, a.y, b.x - a.x, b.y - a.y };
        const bool selected = c.id == m_selLabelConn && i == m_selLabelIndex;
        DrawRectangle(sr.x, sr.y, sr.width, sr.height, ColourConstants::kNodeFill);
        DrawRectangleLinesEx(ToRectangle(sr), static_cast<float>(ConnectorConstants::kLabelOutlineWidth * (selected ? 2 : 1)),
                             selected ? ColourConstants::kConnectorSelected : c.colour);

        const TextLayout::ScreenText placed = TextLayout::PlaceOnScreen(box, TextSectionId::Body, camera);
        TextLayout::DrawPlaced(placed, box.body, Style::LabelText(c.labels[static_cast<size_t>(i)]));
    }
}

void NodeEditor::DrawConnectorOverlays(const Document& doc, const CanvasCamera& camera) const
{
    if (m_state == State::ConnectorCreating || m_state == State::ConnectorEndDragging ||
        m_state == State::SegmentDragging || (m_popupPending && doc.Uid() == m_popupChartUid))
    {
        DrawConnector(doc, camera, m_connDraft, ColourConstants::kConnectorSelected);
        DrawLabels(doc, camera, m_connDraft);
    }

    // End handles of selected connectors.
    const int h = ConnectorConstants::kEndHandleSize;
    for (int id : doc.SelectedConnectors())
        if (const Connector* c = doc.FindConnector(id))
            for (const bool start : { true, false })
            {
                const Vec2i s = camera.WorldToScreen(ConnectorGeometry::EndPoint(doc, *c, start));
                DrawRectangle(s.x - h / 2, s.y - h / 2, h, h, ColourConstants::kEndHandleFill);
                DrawRectangleLines(s.x - h / 2, s.y - h / 2, h, h, ColourConstants::kConnectorSelected);
            }
}

void NodeEditor::DrawPivots(const Document& doc, const CanvasCamera& camera, int nodeId) const
{
    const Node* node = doc.FindNode(nodeId);
    if (!node)
        return;
    for (const ConnectorGeometry::Pivot& p : ConnectorGeometry::Pivots(*node))
    {
        const Vec2i s = PivotScreen(camera, p);
        const bool snapped = (m_snapped && p.pos == m_snapPoint && m_snapNode == nodeId &&
                              (m_state == State::ConnectorCreating || m_state == State::ConnectorEndDragging)) ||
                             (m_state == State::Idle && m_hoverPivot && m_pivotNode == nodeId && p.pos == m_hoverPivotPos);
        const float r = static_cast<float>(snapped ? ConnectorConstants::kPivotMainRadius + 2
                                                   : (p.main ? ConnectorConstants::kPivotMainRadius
                                                             : ConnectorConstants::kPivotSubRadius));
        DrawCircleV(ToVector2(s), r, snapped ? ColourConstants::kPivotSnapped : ColourConstants::kPivot);
    }
}

#include "document/hierarchy.hpp"

#include "constants/node_constants.hpp"
#include "document/document.hpp"
#include "text/text_layout.hpp"

#include <algorithm>
#include <climits>
#include <map>

namespace Hierarchy
{
    bool Contains(const std::vector<int>& ids, int id)
    {
        return std::find(ids.begin(), ids.end(), id) != ids.end();
    }

    std::vector<int> Children(const Document& doc, int groupId)
    {
        std::vector<int> ids;
        for (const Node& n : doc.Nodes())
            if (n.parent == groupId && groupId != 0)
                ids.push_back(n.id);
        return ids;
    }

    std::vector<int> Descendants(const Document& doc, int groupId)
    {
        std::vector<int> result = Children(doc, groupId);
        for (size_t i = 0; i < result.size(); ++i) // breadth first; result grows while iterating
            for (int child : Children(doc, result[i]))
                if (!Contains(result, child))
                    result.push_back(child);
        return result;
    }

    bool IsDescendant(const Document& doc, int id, int ancestorId)
    {
        const Node* n = doc.FindNode(id);
        for (int guard = 0; n && n->parent != 0 && guard < 10000; ++guard)
        {
            if (n->parent == ancestorId)
                return true;
            n = doc.FindNode(n->parent);
        }
        return false;
    }

    int Depth(const Document& doc, int id)
    {
        int depth = 0;
        const Node* n = doc.FindNode(id);
        for (int guard = 0; n && n->parent != 0 && guard < 10000; ++guard)
        {
            ++depth;
            n = doc.FindNode(n->parent);
        }
        return depth;
    }

    Recti InnerRect(const Node& group)
    {
        const int m = NodeConstants::kGroupMargin;
        const int title = TextLayout::TitleHeight(group);
        return { group.rect.x + m, group.rect.y + title + m, std::max(0, group.rect.width - 2 * m),
                 std::max(0, group.rect.height - title - 2 * m) };
    }

    Recti Bounds(const Document& doc, const std::vector<int>& ids)
    {
        bool first = true;
        Recti box{};
        for (int id : ids)
        {
            const Node* n = doc.FindNode(id);
            if (!n)
                continue;
            if (first)
            {
                box = n->rect;
                first = false;
                continue;
            }
            const int x0 = std::min(box.Left(), n->rect.Left()), y0 = std::min(box.Top(), n->rect.Top());
            const int x1 = std::max(box.Right(), n->rect.Right()), y1 = std::max(box.Bottom(), n->rect.Bottom());
            box = { x0, y0, x1 - x0, y1 - y0 };
        }
        return box;
    }

    bool EncapsulateRect(const Document& doc, const Node& group, Recti& out)
    {
        const std::vector<int> children = Children(doc, group.id);
        if (children.empty())
            return false;
        const Recti b = Bounds(doc, children);
        const int m = NodeConstants::kGroupMargin;
        const int title = TextLayout::TitleHeight(group);
        out = { b.x - m, b.y - m - title, b.width + 2 * m, b.height + 2 * m + title };
        out.width = std::max(out.width, NodeConstants::kMinGroupWidth);
        out.height = std::max(out.height, NodeConstants::kMinGroupHeight);
        return true;
    }

    int DeepestGroupAt(const Document& doc, const Vec2i& point, const std::vector<int>& exclude)
    {
        int best = 0, bestDepth = -1;
        for (const Node& n : doc.Nodes())
        {
            if (!IsGroup(n.shape) || Contains(exclude, n.id) || !n.rect.Contains(point))
                continue;
            const int depth = Depth(doc, n.id);
            if (depth >= bestDepth) // ties: later in the list (drawn on top)
            {
                best = n.id;
                bestDepth = depth;
            }
        }
        return best;
    }

    int DeepestGroupContaining(const Document& doc, const Recti& r, const std::vector<int>& exclude)
    {
        int best = 0, bestDepth = -1;
        for (const Node& n : doc.Nodes())
        {
            if (!IsGroup(n.shape) || Contains(exclude, n.id))
                continue;
            const bool inside = r.Left() >= n.rect.Left() && r.Right() <= n.rect.Right() &&
                                r.Top() >= n.rect.Top() && r.Bottom() <= n.rect.Bottom();
            if (!inside)
                continue;
            const int depth = Depth(doc, n.id);
            if (depth >= bestDepth)
            {
                best = n.id;
                bestDepth = depth;
            }
        }
        return best;
    }

    int CommonParent(const Document& doc, const std::vector<int>& ids)
    {
        if (ids.empty())
            return 0;
        // Ancestor chain of the first object, nearest first.
        std::vector<int> chain;
        const Node* n = doc.FindNode(ids.front());
        for (int p = n ? n->parent : 0; p != 0;)
        {
            chain.push_back(p);
            const Node* g = doc.FindNode(p);
            p = g ? g->parent : 0;
        }
        for (int candidate : chain)
        {
            bool all = true;
            for (int id : ids)
                if (id == candidate || !IsDescendant(doc, id, candidate))
                    all = false;
            if (all)
                return candidate;
        }
        return 0;
    }

    std::vector<int> DrawOrder(const Document& doc)
    {
        const auto& nodes = doc.Nodes();
        const int count = static_cast<int>(nodes.size());
        std::map<int, int> indexOf; // id -> list index
        for (int i = 0; i < count; ++i)
            indexOf[nodes[static_cast<size_t>(i)].id] = i;
        std::map<int, std::vector<int>> children; // parent list index -> child indices, list order
        std::vector<int> roots;
        for (int i = 0; i < count; ++i)
        {
            const auto p = indexOf.find(nodes[static_cast<size_t>(i)].parent);
            if (nodes[static_cast<size_t>(i)].parent == 0 || p == indexOf.end() || p->second == i)
                roots.push_back(i); // top level (or a broken parent link)
            else
                children[p->second].push_back(i);
        }

        std::vector<int> order;
        std::vector<bool> placed(static_cast<size_t>(count), false);
        const auto emit = [&](const auto& self, int i) -> void {
            if (placed[static_cast<size_t>(i)])
                return;
            placed[static_cast<size_t>(i)] = true;
            order.push_back(i);
            if (const auto c = children.find(i); c != children.end())
                for (int child : c->second)
                    self(self, child);
        };
        for (int r : roots)
            emit(emit, r);
        for (int i = 0; i < count; ++i) // anything left (a parent loop): still drawn
            emit(emit, i);
        return order;
    }

    namespace
    {
        // The ancestor of `nodeId` (or itself) whose parent is `level` (0 if none).
        int AncestorAtLevel(const Document& doc, int nodeId, int level)
        {
            for (const Node* n = doc.FindNode(nodeId); n;)
            {
                if (n->parent == level)
                    return n->id;
                n = n->parent ? doc.FindNode(n->parent) : nullptr;
            }
            return 0;
        }

        int ListIndex(const Document& doc, int id)
        {
            const auto& nodes = doc.Nodes();
            for (size_t i = 0; i < nodes.size(); ++i)
                if (nodes[i].id == id)
                    return static_cast<int>(i);
            return -1;
        }
    }

    int ConnectorLevel(const Document& doc, const Connector& c)
    {
        std::vector<int> ends;
        for (const ConnectorEnd* e : { &c.start, &c.end })
            if (e->Attached() && doc.FindNode(e->nodeId) && !Contains(ends, e->nodeId))
                ends.push_back(e->nodeId);
        if (ends.empty())
            return 0;
        if (ends.size() == 1)
            return doc.FindNode(ends[0])->parent;
        // A group and something inside it: the group's own level.
        if (IsDescendant(doc, ends[0], ends[1]))
            return doc.FindNode(ends[1])->parent;
        if (IsDescendant(doc, ends[1], ends[0]))
            return doc.FindNode(ends[0])->parent;
        return CommonParent(doc, ends);
    }

    int ConnectorLowestAnchor(const Document& doc, const Connector& c)
    {
        const int level = ConnectorLevel(doc, c);
        int best = 0, bestIndex = -1;
        for (const ConnectorEnd* e : { &c.start, &c.end })
            if (e->Attached())
                if (const int a = AncestorAtLevel(doc, e->nodeId, level); a != 0)
                    if (const int idx = ListIndex(doc, a); idx > bestIndex)
                    {
                        best = a;
                        bestIndex = idx;
                    }
        return best;
    }

    int ConnectorAnchor(const Document& doc, const Connector& c)
    {
        const int lowest = ConnectorLowestAnchor(doc, c);
        if (lowest == 0)
            return 0;
        if (c.above != 0)
            if (const Node* a = doc.FindNode(c.above); a && a->parent == ConnectorLevel(doc, c) &&
                                                       ListIndex(doc, c.above) > ListIndex(doc, lowest))
                return c.above;
        return lowest;
    }

    std::vector<StackItem> StackOrder(const Document& doc)
    {
        std::map<int, std::vector<int>> anchored; // node id -> connectors drawn right after it (and its contents)
        std::map<int, std::vector<int>> levelTop; // level -> connectors with no attached end
        const auto& connectors = doc.Connectors();
        for (int i = 0; i < static_cast<int>(connectors.size()); ++i)
        {
            const Connector& c = connectors[static_cast<size_t>(i)];
            if (const int anchor = ConnectorAnchor(doc, c); anchor != 0)
                anchored[anchor].push_back(i);
            else
                levelTop[ConnectorLevel(doc, c)].push_back(i);
        }

        std::vector<StackItem> stack;
        const std::vector<int> nodes = DrawOrder(doc); // nodes in order; a group's contents follow it
        // Walk it, closing each group's level (its loose connectors, then the ones anchored to the group) when
        // its contents end.
        std::vector<int> open; // group ids whose contents are being emitted
        const auto closeTo = [&](int parent) {
            while (!open.empty() && open.back() != parent)
            {
                const int g = open.back();
                open.pop_back();
                for (int ci : levelTop[g])
                    stack.push_back({ true, ci });
                for (int ci : anchored[g])
                    stack.push_back({ true, ci });
            }
        };
        for (int idx : nodes)
        {
            const Node& n = doc.Nodes()[static_cast<size_t>(idx)];
            closeTo(n.parent);
            stack.push_back({ false, idx });
            if (IsGroup(n.shape))
                open.push_back(n.id); // anchored connectors wait until its contents are done
            else
                for (int ci : anchored[n.id])
                    stack.push_back({ true, ci });
        }
        closeTo(0);
        for (int ci : levelTop[0])
            stack.push_back({ true, ci });
        return stack;
    }

    bool KeepContentsInBody(ChartObjects& chart, int groupId)
    {
        std::vector<Node>& nodes = chart.nodes;
        const auto find = [&](int id) -> Node* {
            for (Node& n : nodes)
                if (n.id == id)
                    return &n;
            return nullptr;
        };
        Node* group = find(groupId);
        if (!group || !IsGroup(group->shape))
            return false;

        // Everything inside the group (any depth).
        std::vector<int> inside;
        for (size_t k = 0; k < nodes.size(); ++k) // a few passes catch any depth in list order
            for (const Node& n : nodes)
                if ((n.parent == groupId || Contains(inside, n.parent)) && !Contains(inside, n.id))
                    inside.push_back(n.id);
        if (inside.empty())
            return false;

        bool changed = false;
        const Recti inner = InnerRect(*group);
        int top = INT_MAX;
        for (const Node& n : nodes)
            if (n.parent == groupId)
                top = std::min(top, n.rect.y);
        if (const int delta = inner.y - top; delta > 0) // contents poke into the header: all move down together
        {
            for (Node& n : nodes)
                if (Contains(inside, n.id))
                    n.rect.y += delta;
            for (Connector& c : chart.connectors) // lines wholly inside keep their hand-made bends
            {
                const bool startIn = !c.start.Attached() || Contains(inside, c.start.nodeId);
                const bool endIn = !c.end.Attached() || Contains(inside, c.end.nodeId);
                if (startIn && endIn && (c.start.Attached() || c.end.Attached()))
                {
                    for (Vec2i& p : c.manualPath)
                        p.y += delta;
                    for (ConnectorEnd* e : { &c.start, &c.end })
                        if (!e->Attached() && !e->arm)
                            e->point.y += delta;
                }
            }
            changed = true;
        }

        // Grow the group (and the groups holding it) so the contents stay inside the body.
        for (Node* g = group; g && IsGroup(g->shape); g = g->parent ? find(g->parent) : nullptr)
        {
            int bottom = INT_MIN;
            for (const Node& n : nodes)
                if (n.parent == g->id)
                    bottom = std::max(bottom, n.rect.Bottom());
            if (bottom == INT_MIN)
                break;
            const int need = bottom + NodeConstants::kGroupMargin - g->rect.Bottom();
            if (need <= 0)
                break;
            g->rect.height += need;
            changed = true;
        }
        return changed;
    }

    bool FitAroundChildren(ChartObjects& chart, int groupId, const std::vector<int>& added)
    {
        std::vector<Node>& nodes = chart.nodes;
        const auto find = [&](int id) -> Node* {
            for (Node& n : nodes)
                if (n.id == id)
                    return &n;
            return nullptr;
        };
        const auto subtree = [&](int rootId) { // the object + everything inside it
            std::vector<int> ids = { rootId };
            for (size_t k = 0; k < nodes.size(); ++k)
                for (const Node& n : nodes)
                    if (Contains(ids, n.parent) && !Contains(ids, n.id))
                        ids.push_back(n.id);
            return ids;
        };
        Node* group = find(groupId);
        if (!group || !IsGroup(group->shape))
            return false;
        bool changed = false;

        // 1) Added objects above the body (over the header) move down below it, with their contents.
        const Recti inner = InnerRect(*group);
        for (int id : added)
        {
            const Node* n = find(id);
            if (!n || n->parent != groupId || n->rect.y >= inner.y)
                continue;
            const int delta = inner.y - n->rect.y;
            const std::vector<int> moving = subtree(id);
            for (Node& m : nodes)
                if (Contains(moving, m.id))
                    m.rect.y += delta;
            for (Connector& c : chart.connectors) // lines wholly inside keep their hand-made bends
            {
                const bool startIn = !c.start.Attached() || Contains(moving, c.start.nodeId);
                const bool endIn = !c.end.Attached() || Contains(moving, c.end.nodeId);
                if (startIn && endIn && (c.start.Attached() || c.end.Attached()))
                {
                    for (Vec2i& p : c.manualPath)
                        p.y += delta;
                    for (ConnectorEnd* e : { &c.start, &c.end })
                        if (!e->Attached() && !e->arm)
                            e->point.y += delta;
                }
            }
            changed = true;
        }

        // 2) Stretch the group and the groups holding it: left / right / down, never up.
        const int margin = NodeConstants::kGroupMargin;
        for (Node* g = group; g && IsGroup(g->shape); g = g->parent ? find(g->parent) : nullptr)
        {
            int left = INT_MAX, right = INT_MIN, bottom = INT_MIN;
            for (const Node& n : nodes)
                if (n.parent == g->id)
                {
                    left = std::min(left, n.rect.x);
                    right = std::max(right, n.rect.Right());
                    bottom = std::max(bottom, n.rect.Bottom());
                }
            if (left == INT_MAX)
                break;
            bool grew = false;
            if (const int need = g->rect.x - (left - margin); need > 0)
            {
                g->rect.x -= need;
                g->rect.width += need;
                grew = true;
            }
            if (const int need = right + margin - g->rect.Right(); need > 0)
            {
                g->rect.width += need;
                grew = true;
            }
            if (const int need = bottom + margin - g->rect.Bottom(); need > 0)
            {
                g->rect.height += need;
                grew = true;
            }
            if (!grew && g != group)
                break; // the groups further up already hold it
            changed = changed || grew;
        }
        return changed;
    }
}

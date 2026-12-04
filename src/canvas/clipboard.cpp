#include "canvas/clipboard.hpp"

#include "document/hierarchy.hpp"

#include <algorithm>
#include <map>
#include <optional>

namespace Clipboard
{
    namespace
    {
        std::optional<Content>& Store()
        {
            static std::optional<Content> content;
            return content;
        }
    }

    Content FromSelection(const Document& doc)
    {
        Content c;
        std::vector<int> copied;
        for (int id : doc.Selection())
        {
            if (!Hierarchy::Contains(copied, id))
                copied.push_back(id);
            for (int d : Hierarchy::Descendants(doc, id)) // a group brings its contents
                if (!Hierarchy::Contains(copied, d))
                    copied.push_back(d);
        }
        for (const Node& n : doc.Nodes()) // keep the draw order
            if (Hierarchy::Contains(copied, n.id))
                c.nodes.push_back(n);

        for (const Connector& k : doc.Connectors())
        {
            const bool startOk = !k.start.Attached() || Hierarchy::Contains(copied, k.start.nodeId);
            const bool endOk = !k.end.Attached() || Hierarchy::Contains(copied, k.end.nodeId);
            const bool attachedSomewhere = k.start.Attached() || k.end.Attached();
            if (startOk && endOk && (attachedSomewhere || doc.IsConnectorSelected(k.id)))
                c.connectors.push_back(k);
        }
        c.chartUid = doc.Uid();
        return c;
    }

    void Set(Content content)
    {
        content.pastes = 0;
        Store() = std::move(content);
    }

    void Clear()
    {
        Store().reset();
    }

    Content* Get()
    {
        std::optional<Content>& s = Store();
        if (!s || s->Empty())
            return nullptr;
        return &*s;
    }

    ChartObjects PasteInto(Document& doc, const Content& content, const Placement& placement,
                           std::vector<int>& newNodes, std::vector<int>& newConnectors)
    {
        ChartObjects result = doc.Snapshot();
        std::map<int, int> nodeIds, connectorIds;
        for (const Node& n : content.nodes)
            nodeIds[n.id] = doc.TakeNextId();
        for (const Connector& k : content.connectors)
            connectorIds[k.id] = doc.TakeNextId();
        const auto mapped = [](const std::map<int, int>& m, int id) {
            const auto it = m.find(id);
            return it == m.end() ? 0 : it->second;
        };
        const Vec2i d = placement.offset;

        for (Node n : content.nodes)
        {
            const int oldParent = n.parent;
            n.id = mapped(nodeIds, n.id);
            n.rect.x += d.x;
            n.rect.y += d.y;
            if (const int inside = mapped(nodeIds, oldParent); inside != 0)
                n.parent = inside; // its group was copied too
            else if (placement.keepParents)
            {
                const Node* g = doc.FindNode(oldParent);
                n.parent = g && IsGroup(g->shape) ? oldParent : 0;
            }
            else
                n.parent = placement.rootParent;
            n.yesConnector = mapped(connectorIds, n.yesConnector); // YES / NO slots follow copied connectors
            n.noConnector = mapped(connectorIds, n.noConnector);
            newNodes.push_back(n.id);
            result.nodes.push_back(n);
        }

        for (Connector k : content.connectors)
        {
            k.id = mapped(connectorIds, k.id);
            for (ConnectorEnd* e : { &k.start, &k.end })
            {
                if (e->Attached())
                    e->nodeId = mapped(nodeIds, e->nodeId);
                else if (!e->arm) // arms are relative to the other end: they move with it
                {
                    e->point.x += d.x;
                    e->point.y += d.y;
                }
            }
            k.above = mapped(nodeIds, k.above); // stays lifted only if that sibling was copied too
            for (Vec2i& p : k.manualPath)
            {
                p.x += d.x;
                p.y += d.y;
            }
            newConnectors.push_back(k.id);
            result.connectors.push_back(k);
        }
        return result;
    }
}

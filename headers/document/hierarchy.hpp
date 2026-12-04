#pragma once

#include "document/connector.hpp"
#include "document/node.hpp"
#include "math_types.hpp"

#include <vector>

class Document;
struct ChartObjects;

// Group / parent helpers (objects point at their group with Node::parent).
namespace Hierarchy
{
    std::vector<int> Children(const Document& doc, int groupId);    // direct children
    std::vector<int> Descendants(const Document& doc, int groupId); // all levels
    bool IsDescendant(const Document& doc, int id, int ancestorId);
    int  Depth(const Document& doc, int id);                       // 0 = top level

    // Board area children must stay in: rect minus margin and title bar.
    Recti InnerRect(const Node& group);
    // Rect a group needs to wrap its DIRECT children (+ margin + title bar). Empty if no children.
    bool EncapsulateRect(const Document& doc, const Node& group, Recti& out);
    // Bounding box of `ids`.
    Recti Bounds(const Document& doc, const std::vector<int>& ids);

    // Deepest group whose area contains the point / fully contains the rect, skipping `exclude`. 0 = none.
    int DeepestGroupAt(const Document& doc, const Vec2i& point, const std::vector<int>& exclude);
    int DeepestGroupContaining(const Document& doc, const Recti& rect, const std::vector<int>& exclude);
    // Lowest group that contains all of `ids` (their common parent level). 0 = top level.
    int CommonParent(const Document& doc, const std::vector<int>& ids);

    // Indices into doc.Nodes() in draw order (2026-12-02): ONE stack in list (creation) order, newer on top; a
    // group is followed straight away by all its contents (recursively), so a group in front covers another
    // group and its contents. Connectors are drawn on top of all of it (by the editor).
    std::vector<int> DrawOrder(const Document& doc);

    bool Contains(const std::vector<int>& ids, int id);

    // The full stack (2026-12-02): objects AND connectors, bottom to top. A connector sits at the level of the
    // deepest group holding both its ends, right after the higher of its ends there (or after `above`, if that
    // sibling is higher still). Connectors with no attached end go on top of the top level.
    struct StackItem
    {
        bool connector = false;
        int index = 0; // into doc.Nodes() or doc.Connectors()
    };
    std::vector<StackItem> StackOrder(const Document& doc);
    int ConnectorLevel(const Document& doc, const Connector& c);      // group id (0 = top level)
    // The sibling (at the connector's level) it is drawn right after: 0 = top of its level (no attached end).
    int ConnectorAnchor(const Document& doc, const Connector& c);
    // The lowest sibling it may sit on: the higher of its ends at its level (0 = none).
    int ConnectorLowestAnchor(const Document& doc, const Connector& c);

    // A group's contents must sit in its BODY (below the header, kGroupMargin clear). If the header grew (divider
    // dragged down, longer title), this moves all the contents down together and grows the group, and any group
    // holding it, so they stay inside. Works on a chart copy; returns true if it changed anything.
    bool KeepContentsInBody(ChartObjects& chart, int groupId);

    // After objects were ADDED to a group (2026-12-04, group nesting): an added object poking above the body
    // moves down below the header (with its contents); then the group and every group holding it stretch
    // LEFT / RIGHT / DOWN (never up) so all their children stay inside (+ kGroupMargin). Works on a chart copy.
    bool FitAroundChildren(ChartObjects& chart, int groupId, const std::vector<int>& added);
}

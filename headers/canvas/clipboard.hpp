#pragma once

#include "document/connector.hpp"
#include "document/document.hpp"
#include "document/node.hpp"
#include "math_types.hpp"

#include <string>
#include <vector>

// Copy / paste of chart objects (Phase 12a). One clipboard for the app run: it pastes into any chart of any
// project until something else is copied or the app closes (between app runs / windows = system clipboard, later).
namespace Clipboard
{
    struct Content
    {
        std::string chartUid; // chart it was copied from (Ctrl+V there keeps the original groups)
        std::vector<Node> nodes;            // draw order; a copied group brings everything inside it
        std::vector<Connector> connectors;  // only those whose attached ends are all copied
        int pastes = 0;                     // Ctrl+V count since the copy (each one steps further)

        bool Empty() const { return nodes.empty() && connectors.empty(); }
    };

    // What copying the current selection holds (doesn't change the clipboard).
    Content FromSelection(const Document& doc);

    void Set(Content content);
    void Clear();
    // The clipboard if it holds something, else nullptr.
    Content* Get();

    // Where pasted roots go.
    struct Placement
    {
        Vec2i offset{};        // world px added to every copy
        bool keepParents = false; // keep each root's original group if it exists in `doc` (same chart only)
        int rootParent = 0;    // otherwise: the group the roots join (0 = none)
    };

    // The chart with the copies added (new ids, offset, groups, connector ends remapped).
    // Fills the new ids so the caller can select them. Takes ids from `doc` (TakeNextId).
    ChartObjects PasteInto(Document& doc, const Content& content, const Placement& placement,
                           std::vector<int>& newNodes, std::vector<int>& newConnectors);
}

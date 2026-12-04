#pragma once

#include "document/node.hpp"
#include "panel_dock.hpp"

#include <set>
#include <string>
#include <vector>

class Document;

// Chart tree panel (11d-1): every object of the active chart as a tree (groups fold open / closed), in
// creation order, then the connectors under a "Connectors" heading. Linked with the canvas both ways:
//   click = select (Ctrl toggles, Shift selects a range), double-click = select + centre the view on it;
//   selecting on the canvas highlights the row and scrolls it into view (folded groups open).
// A filter box at the top narrows the list by name.
class ChartTreePanel : public Panel
{
public:
    const char* Title() const override { return "Chart tree"; }
    void Update(const Recti& content, bool inputEnabled) override;
    void Draw(const Recti& content) const override;
    bool HasKeyboardFocus() const override { return m_filterFocus; }
    void DropKeyboardFocus() override { m_filterFocus = false; }

    // One visible row (public for tests).
    struct Row
    {
        enum class Kind { Object, Connector, Heading } kind;
        int id = 0;
        int depth = 0;
        std::string name;
        ObjectKind shape = ObjectKind::Node;
        bool locked = false;
        bool hasChildren = false;
        bool collapsed = false;
    };
    std::vector<Row> BuildRows(const Document& doc) const;
    static std::string NodeName(const Node& node);
    static const char* TypeName(ObjectKind shape); // "Node", "Junction", ... (also used by the status bar)
    static std::string ConnectorName(const Document& doc, int connectorId);

private:
    Recti FilterRect(const Recti& content) const;
    Recti ListRect(const Recti& content) const;
    Recti FooterRect(const Recti& content) const; // totals line at the bottom
    void  Click(Document& doc, const std::vector<Row>& rows, int index, bool doubleClick);
    void  FollowCanvasSelection(const Document& doc, const Recti& list);

    std::set<int> m_collapsed;   // groups folded closed (per session)
    std::string m_filter;
    bool m_filterFocus = false;
    int  m_scroll = 0;           // px
    int  m_anchor = 0;           // Shift+click range start (row key: object id, connectors negative; 0 = none)
    bool m_dragThumb = false;
    int  m_dragOffset = 0;
    int  m_frame = 0;
    int  m_lastClickFrame = -1000;
    int  m_lastClickKey = 0;
    std::vector<int> m_seenSelection, m_seenConnectors; // to notice canvas selection changes
    std::string m_seenChart;     // chart uid (switching tabs resets the view)
};

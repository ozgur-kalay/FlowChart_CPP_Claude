#pragma once

#include "canvas/alignment.hpp"
#include "document/connector.hpp"
#include "document/document.hpp"
#include "document/node.hpp"
#include "math_types.hpp"

#include <optional>
#include <string>
#include <vector>

class CanvasCamera;
class Document;
struct GridSettings;

enum class CanvasTool
{
    Select,
    Node,     // click on the canvas places a rectangle node
    Junction, // ... a Junction (round multi-directional) node
    Question, // ... a Question node
    Group,    // drag a rectangle (or click) to create a group; it adopts what it touches
    Text,     // click places a Text object (starts in edit mode)
    Note,     // click places a Note (starts in edit mode)
};

// Mouse + keyboard editing of nodes on the active chart:
// select / Shift add / Ctrl toggle, drag (snap + alignment guides), resize handles, box select,
// create (Node / Junction / Question / Group tools), Del, Ctrl+A, L (TEMP lock), T (TEMP change type),
// groups: drop onto a group to join it, Ctrl+G wrap selection, E (TEMP encapsulate), U (TEMP remove from group).
// Every change goes through the undo history.
class NodeEditor
{
public:
    // inputAllowed = false while popups/dialogs are open or the mouse is outside the canvas.
    void Update(Document& doc, const CanvasCamera& camera, const GridSettings& grid, CanvasTool& tool,
                bool inputAllowed);
    void Draw(const Document& doc, const CanvasCamera& camera) const;

    bool IsBusy() const { return m_state != State::Idle; } // a drag/resize/box is in progress
    void Cancel();                                         // e.g. when switching tabs

    // A double-click on an unlocked node asks to edit its title or body text.
    struct EditRequest
    {
        int nodeId;
        TextSectionId section;
        Vec2i screenPoint;
        // Connector label instead of node text (connectorId >= 0):
        int connectorId = -1;
        int labelIndex = -1;
        bool newLabel = false;
        ChartObjects before{}; // chart before the label was created/edited (undo)
    };
    std::optional<EditRequest> TakeEditRequest();

    // A new connector was released on empty canvas: the scene shows the node-type popup at this screen point,
    // then calls ResolveNodePopup with the chosen shape (or nothing = dismissed: the connector keeps a free end).
    std::optional<Vec2i> TakeNodePopupRequest();
    void ResolveNodePopup(Document& doc, std::optional<ObjectKind> shape);

    // Group nesting (2026-12-04): a dragged GROUP dropped on another group (its centre over the group's board)
    // doesn't join straight away: the editor asks "Add to "<title>"" / "Don't add" (the choice applies to
    // everything that was dragged). Ordinary objects alone still join without asking.
    struct NestRequest
    {
        Vec2i at;           // screen (the mouse)
        std::string target; // the group's title ("Group" if it has none)
        int items = 0;      // dragged objects (top level of the selection)
    };
    std::optional<NestRequest> TakeNestRequest();
    void ResolveNest(Document& doc, bool add); // add = join the group (it stretches); else stay beside it

    // Del on selected groups that have children: the scene asks "Delete all / Keep contents / Cancel" and then
    // calls ResolveDeleteGroups. Keep contents = only the groups go; their children stay where they are and join
    // whichever group is behind them (or none). One answer for all selected groups.
    struct DeleteGroupsRequest
    {
        int groups = 0;          // selected groups that have children
        int children = 0;        // objects inside them (all levels)
        std::string firstName;   // title of the first such group
    };
    std::optional<DeleteGroupsRequest> TakeDeleteGroupsRequest();
    void ResolveDeleteGroups(Document& doc, bool keepContents); // Cancel: just don't call it

    // ---- Actions (menus + shortcuts). All undoable. ----
    void ClearSelection(Document& doc);                // objects, connectors and the selected label
    void ActionDelete(Document& doc);                  // Del (groups with children: asks first)
    void ActionSelectAll(Document& doc);               // Ctrl+A
    // Copy / paste (12a). One clipboard for the app run (any chart, any project); Ctrl+V lands at the original spot
    // + one grid step per paste, PasteAt centres the copies on a world point (right-click) and joins the group there.
    void ActionCopy(const Document& doc);              // Ctrl+C
    void ActionCut(Document& doc);                     // Ctrl+X
    void ActionPaste(Document& doc);                   // Ctrl+V
    void ActionPasteAt(Document& doc, const Vec2i& world);
    void ActionDuplicate(Document& doc);               // Ctrl+D (leaves the clipboard alone)
    // Arrange (12b): stacking order among SIBLINGS (same parent; a group moves with its contents). Selected
    // connectors move too (never below the higher of their own ends). Several selected keep their order.
    enum class ArrangeOp { Front, Forward, Backward, Back };
    void ActionArrange(Document& doc, ArrangeOp op);   // Ctrl+Shift+] / Ctrl+] / Ctrl+[ / Ctrl+Shift+[
    bool CanCopy(const Document& doc) const { return !doc.Selection().empty() || !doc.SelectedConnectors().empty(); }
    bool CanPaste() const;
    // Connector `cid` is drawn above whatever object is topmost at `world` (or there is none).
    bool ConnectorOnTop(const Document& doc, int cid, const Vec2i& world) const;
    void ActionGroup(Document& doc);                   // Ctrl+G: wrap the selection in a new group
    void ActionUngroup(Document& doc);                 // selected groups go, their contents stay
    void ActionRemoveFromGroup(Document& doc);         // selected objects move up one level
    void ActionFitGroups(Document& doc);               // selected groups fit around their contents (was E)
    void ActionToggleLock(Document& doc);              // Ctrl+L
    void ActionSetType(Document& doc, ObjectKind shape); // Node / Junction / Question
    void ActionEditText(Document& doc, int nodeId, const CanvasCamera& camera);
    void ActionEditLabel(Document& doc, int connectorId, int index, const Vec2i& screen);
    void ActionDeleteLabel(Document& doc, int connectorId, int index) { DeleteLabel(doc, connectorId, index); }
    void ActionAddLabel(Document& doc, int connectorId, const Vec2i& world, const Vec2i& screen)
    {
        CreateLabelAndEdit(doc, connectorId, world, screen);
    }
    void ActionAddNodeAt(Document& doc, const GridSettings& grid, const Vec2i& world, const Vec2i& screen,
                         ObjectKind shape);

    // Menu state
    bool HasSelectedLabel() const { return m_selLabelConn >= 0; }
    bool SelectionAllLocked(const Document& doc) const;
    std::optional<ObjectKind> SelectionType(const Document& doc) const; // shared type of changeable nodes
    // Does the (unlocked) selection contain groups / changeable nodes / objects inside a group?
    bool SelectionHas(const Document& doc, bool groups, bool changeable, bool inGroup) const;

    // ---- Style (11b) ----
    enum class StyleProp
    {
        Fill, Outline, OutlineWidth, TextColour, TextSize, Header, SeparatorWidth, LineColour, Thickness,
        Bold, Italic, Underline, Strike, // 11c-1: value 1 = on, 0 = off
        HAlign, VAlign,                  // 11c-2: value = the enum (HAlign / VAlign) as int
        Font,                            // 11c-3: use ApplyFont (the family is a string)
    };
    // What the selection has, for the style toolbar. A value is set only when every target shares it
    // (unset = mixed, or nothing it applies to). The bools say which controls apply at all.
    struct StyleState
    {
        bool shapes = false; // fill / outline / outline width (all objects but Text)
        bool text = false;   // text colour / size (objects + labels)
        bool lines = false;  // connector colour / thickness
        bool groups = false; // header colour
        std::optional<Color> fill, outline, textColour, header, lineColour;
        std::optional<int> outlineWidth, textSize, thickness, separatorWidth;
        std::optional<bool> bold, italic, underline, strike; // all text has it (true) / none (false) / mixed
        std::optional<int> hAlign, vAlign; // HAlign / VAlign as int (mixed = unset)
        bool vAlignAllowed = false;        // object text selected (labels have no vertical alignment)
        std::optional<std::string> font;   // family ("" = default); unset = mixed / no text
    };
    StyleState QueryStyle(const Document& doc) const;
    bool SelectionHasCustomHeader(const Document& doc) const; // a selected group with its own header colour
    // One undo step. Fill on groups: `resetCustomHeaders` makes custom headers follow the new body again.
    void ApplyStyle(Document& doc, StyleProp prop, Color colour, int value, bool resetCustomHeaders = false);
    // Font family of the selected objects' / labels' text (one undo step). The default family is stored as "".
    void ApplyFont(Document& doc, const std::string& family);

    // Right-click: what is under the mouse (it gets selected).
    struct MenuTarget
    {
        enum class Kind { Canvas, Object, Connector, Label } kind = Kind::Canvas;
        int id = -1;
        int labelIndex = -1;
        Vec2i world{};
    };
    MenuTarget PrepareContextMenu(Document& doc, const CanvasCamera& camera, const Vec2i& screen);

    // View > Show group grid (global).
    void SetShowGroupGrid(bool show) { m_showGroupGrid = show; }

    // Mouse cursor the editor would like (raylib MouseCursor value), e.g. resize over the divider.
    int WantedCursor() const { return m_wantedCursor; }

private:
    std::string m_applyFontFamily; // ApplyFont -> ApplyStyle(Font)
    enum class State
    {
        Idle,
        Pressed,     // pressed on a node, not moved enough to drag yet
        Dragging,
        Resizing,
        BoxSelecting,
        DividerDragging, // moving the line between title and body
        GroupDrawing,    // Group tool: dragging out the new group's rectangle
        ConnectorCreating,    // dragging a new connector out of a pivot
        ConnectorEndDragging, // moving one end of an existing connector
        SegmentDragging,      // moving one straight segment of a connector across (press anywhere on it)
        LabelDragging,        // sliding a connector label along its path
    };

    // Resize handles: 0..7 = TL, T, TR, R, BR, B, BL, L
    static Recti HandleScreenRect(const Recti& nodeScreen, int handle);
    int  HitHandle(const Document& doc, const CanvasCamera& camera, const Vec2i& mouseScreen) const;
    int  HitNode(const Document& doc, const Vec2i& world) const; // topmost node id, or -1
    int  HitDivider(const Document& doc, const CanvasCamera& camera, const Vec2i& mouseScreen) const;

    void BeginPress(Document& doc, const CanvasCamera& camera, const Vec2i& mouseScreen);
    void UpdateDrag(Document& doc, const CanvasCamera& camera, const GridSettings& grid, const Vec2i& mouseWorld);
    void UpdateResize(Document& doc, const CanvasCamera& camera, const GridSettings& grid, const Vec2i& mouseWorld);
    void UpdateDivider(Document& doc, const GridSettings& grid, const Vec2i& mouseWorld);

    // Connectors
    int  PivotObjectAt(const Document& doc, const CanvasCamera& camera, const Vec2i& mouseScreen, int skipFor) const;
    bool HitPivot(const Document& doc, const CanvasCamera& camera, const Vec2i& mouseScreen, int& outNode,
                  ConnectorEnd& outEnd) const;
    int  HitConnector(const Document& doc, const CanvasCamera& camera, const Vec2i& mouseWorld) const;
    // Topmost connector segment under a world point (segment index + direction), or -1.
    int  HitSegment(const Document& doc, const CanvasCamera& camera, const Vec2i& mouseWorld, int& outSegment,
                    bool& outHorizontal) const;
    int  HitLabel(const Document& doc, const CanvasCamera& camera, const Vec2i& mouseScreen, int& outIndex) const;
    void DrawLabels(const Document& doc, const CanvasCamera& camera, const Connector& c) const;
    int  HitConnectorEnd(const Document& doc, const CanvasCamera& camera, const Vec2i& mouseScreen, bool& isStart) const;
    void UpdateConnectorDrag(const Document& doc, const CanvasCamera& camera, const Vec2i& mouseScreen,
                             const Vec2i& mouseWorld);
    void DeleteSelection(Document& doc, bool keepGroupContents = false);
    void DrawConnectorOverlays(const Document& doc, const CanvasCamera& camera) const;
    void DrawPivots(const Document& doc, const CanvasCamera& camera, int nodeId) const;
    void FinishGesture(Document& doc);
    void HandleKeys(Document& doc);
    int  CreateNodeAt(Document& doc, const GridSettings& grid, const Vec2i& world, ObjectKind shape); // new id
    bool NoteAt(const Document& doc, const Vec2i& world) const; // the topmost object here is a Note
    bool CreateNodeFromPivot(Document& doc); // click on a side-centre pivot: new node of the same type + connector
    void CommitDraftConnector(Document& doc, const std::optional<Node>& newNode);

    // Groups
    void FinishGroupDrawing(Document& doc);
    void CreateGroup(Document& doc, Recti rect, int parent, const std::vector<int>& adopt);
    void DeleteLabel(Document& doc, int connectorId, int index);
    void CreateLabelAndEdit(Document& doc, int connectorId, const Vec2i& world, const Vec2i& screen);
    void ApplyStrongSnap(const Document& doc, Vec2i& delta); // sets m_heldByStrongSnap

    State m_state = State::Idle;
    std::optional<CanvasTool> m_stickyTool; // built with Ctrl held: keep this tool until Ctrl is released
    Vec2i m_pressScreen{};
    Vec2i m_pressWorld{};
    int   m_pressedNode = -1;
    bool  m_pressWasSelected = false; // node was already selected when pressed (click may narrow selection)

    // Original rects of the nodes being moved/resized (id + rect), for the undo command.
    struct Original
    {
        int id;
        Recti rect;
        Node node; // full node before the gesture (undo)
    };
    std::vector<Original> m_originals;
    int m_resizeHandle = -1;

    Vec2i m_boxCurrentWorld{};
    std::vector<GuideLine> m_guides; // shown while dragging/resizing
    int m_hoverNode = -1;

    // Double-click detection
    int   m_frame = 0;
    int   m_lastClickFrame = -1000;
    int   m_lastClickNode = -1;
    Vec2i m_lastClickScreen{};
    std::optional<EditRequest> m_editRequest;

    Node m_dividerBefore{}; // node before a divider drag
    ChartObjects m_dividerChart; // the whole chart before it (contents may be pushed down; undo)

    // Dragging + groups
    std::vector<int> m_topMoved;      // dragged objects whose parent is NOT also being dragged
    int  m_dragParent = 0;            // shared parent of m_topMoved (0 = none / mixed)
    bool m_dragStartedInside = false; // they started inside that parent's board (strong snap applies)
    int  m_dropTarget = 0;            // group under the mouse while dragging (highlighted)
    bool m_heldByStrongSnap = false;  // the strong snap is holding them inside their group right now

    // Connector gestures
    Connector    m_connDraft{};         // the connector being created / edited (live preview)
    Connector    m_connOriginal{};      // the same connector at the press (each drag frame starts from it)
    int          m_connEditId = -1;     // existing connector whose end is dragged
    bool         m_connEditStart = false;
    ChartObjects m_connBefore{};        // chart before the gesture (undo)
    int          m_connOtherNode = 0;   // object at the fixed end (parent/child rule)
    int          m_pivotNode = -1;      // object whose pivots are shown
    bool         m_hoverPivot = false;  // Idle: the pivot a press would pick (drawn highlighted)
    Vec2i        m_hoverPivotPos{};
    int          m_snapNode = -1;       // object the dragged end will attach to
    bool         m_snapped = false;
    Vec2i        m_snapPoint{};
    int          m_hoverConnector = -1;
    // Labels: selection (one label), sliding, double-click on a line
    int          m_selLabelConn = -1;
    int          m_selLabelIndex = -1;
    int          m_lineClickConn = -1;
    int          m_lineClickFrame = -1000;
    Vec2i        m_lineClickScreen{};
    int          m_lastLabelClickConn = -1;
    int          m_lastLabelClickIndex = -1;
    int          m_lastLabelClickFrame = -1000;
    Vec2i        m_lastLabelClickScreen{};
    std::vector<Vec2i> m_segPath;       // segment drag: the path at the press
    int          m_segIndex = -1;
    bool         m_segHorizontal = false;
    std::optional<DeleteGroupsRequest> m_deleteGroupsRequest;
    bool         m_nestPending = false;   // a dropped group waits for "Add to" / "Don't add"
    std::string  m_nestChartUid;
    int          m_nestTarget = 0;
    std::vector<int> m_nestIds;           // the dragged objects (top level)
    ChartObjects m_nestBefore, m_nestMoved; // before the drag / moved but not re-parented yet
    std::optional<NestRequest> m_nestRequest;
    bool         m_popupPending = false;  // a released new connector waits for the node-type popup
    std::string  m_popupChartUid;
    std::optional<Vec2i> m_popupRequest;

    // Grid as of the last Update (gestures that finish outside Update use it).
    bool m_snapEnabled = false;
    int  m_cellSize = 0;
    int  m_wantedCursor = 0;
    bool m_showGroupGrid = true;
};

#pragma once

#include "canvas/node_editor.hpp"
#include "document/document.hpp"
#include "document/node.hpp"
#include "math_types.hpp"

#include <functional>
#include <optional>
#include <string>
#include <vector>

class CanvasCamera;

// Editing the title or body text of one node (Phase 6a: plain text), or a connector label (9b-4).
// Keys: type, Backspace/Delete, arrows (+Shift to select), Home/End, Ctrl+A/C/X/V, Ctrl+Z (inside the session),
// Ctrl+Enter = new line, Enter / Esc / click outside = finish.
// The node is updated live (it grows to fit); finishing records ONE undo step for the whole session.
class TextEditor
{
public:
    bool IsActive() const { return m_active; }

    void Begin(Document& doc, int nodeId, TextSectionId section, const CanvasCamera& camera, const Vec2i& screenPoint);
    // Label: `before` = the chart before the label was created/edited (create + typing = ONE undo step).
    // A label left empty when editing finishes is removed.
    void BeginLabel(Document& doc, int connectorId, int labelIndex, const CanvasCamera& camera,
                    const Vec2i& screenPoint, ChartObjects before, bool isNew);
    void Update(Document& doc, const CanvasCamera& camera);
    void Finish(); // records the undo step (if anything changed) and saves

    void Draw(const Document& doc, const CanvasCamera& camera) const; // selection + caret

    // Rich text (11c-1). Bold / italic / underline / strike / colour / size from the style bar or Ctrl+B/I/U:
    // applies to the selected characters, or (nothing selected) to what is typed next.
    void ApplyCharStyle(Document& doc, const std::function<void(CharStyle&)>& change);
    // Alignment of the text being edited (11c-2): the whole text area. Labels: horizontal only.
    void ApplyAlignment(Document& doc, std::optional<HAlign> h, std::optional<VAlign> v);
    // Font family of the text being edited (11c-3): the whole text area. The default family is stored as "".
    void ApplyFont(Document& doc, const std::string& family);
    // The style bar shows the selection's character style while editing (overrides the text fields).
    void OverrideStyleState(const Document& doc, NodeEditor::StyleState& state) const;

    int WantedCursor(const Document& doc, const CanvasCamera& camera) const;

private:
    struct Snapshot
    {
        TextSection section; // text + runs
        int caret;
        int anchor;
    };

    // What is being edited, laid out as a node (a label is a virtual node: see ConnectorGeometry::LabelBox).
    bool Target(const Document& doc, Node& out) const;
    TextSection& Section(Document& doc);       // the section being edited (a label's working copy)
    CharStyle TypingStyle(const TextSection& section) const; // style for newly typed characters
    void ToggleFlag(Document& doc, bool CharStyle::*flag);
    bool EditingLabel() const { return m_labelConnector >= 0; }

    void Insert(Document& doc, const std::string& s);
    void DeleteSelection(Document& doc);
    bool HasSelection() const { return m_caret != m_anchor; }
    int  SelStart() const { return m_caret < m_anchor ? m_caret : m_anchor; }
    int  SelEnd() const { return m_caret < m_anchor ? m_anchor : m_caret; }
    void PushUndo(const Document& doc);
    void AfterTextChange(Document& doc);
    void MoveVertical(Document& doc, const CanvasCamera& camera, int direction, bool select);
    void MoveTo(int index, bool select);

    bool m_active = false;
    std::string m_chartUid;
    int m_nodeId = -1;
    TextSectionId m_section = TextSectionId::Body;
    Node m_before{}; // node when editing started (for undo)

    // Label editing
    int          m_labelConnector = -1;
    int          m_labelIndex = -1;
    bool         m_labelIsNew = false;
    TextSection  m_labelSection;     // working copy (text + runs), written back to the connector after each change
    TextSection  m_labelBefore;
    ChartObjects m_beforeChart{};

    int m_caret = 0;
    int m_anchor = 0;            // selection = [min(caret, anchor), max)
    bool m_mouseSelecting = false;
    int m_frame = 0;             // caret blink
    int m_tick = 0;              // frames since editing began (double-click timing)
    int m_lastClickTick = -1000;
    Vec2i m_lastClickScreen{};
    std::optional<CharStyle> m_pendingStyle; // B / I etc. with nothing selected: used for the next typed text

    std::vector<Snapshot> m_undo; // inside this session only
};

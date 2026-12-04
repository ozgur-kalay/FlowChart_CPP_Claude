#include "canvas/text_editor.hpp"

#include "canvas/canvas_camera.hpp"
#include "canvas/connector_geometry.hpp"
#include "canvas/style.hpp"
#include "constants/colour_constants.hpp"
#include "constants/text_constants.hpp"
#include "document/command.hpp"
#include "document/document.hpp"
#include "document/hierarchy.hpp"
#include "document/workspace.hpp"
#include "raylib_convert.hpp"
#include "text/font_cache.hpp"
#include "text/text_layout.hpp"

#include <raylib.h>

#include <cctype>
#include <cstdlib>
#include <utility>

#include <algorithm>

namespace
{
    bool CtrlDown()  { return IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL); }
    bool ShiftDown() { return IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT); }
    bool Pressed(int key) { return IsKeyPressed(key) || IsKeyPressedRepeat(key); }

    // Words (Ctrl+arrows, Ctrl+Backspace/Delete, double-click): letters, digits and '_'.
    bool IsWordChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

    int WordLeft(const std::string& t, int i) // start of this / the previous word
    {
        while (i > 0 && !IsWordChar(t[static_cast<size_t>(i - 1)]))
            --i;
        while (i > 0 && IsWordChar(t[static_cast<size_t>(i - 1)]))
            --i;
        return i;
    }

    int WordRight(const std::string& t, int i) // start of the next word (after the spaces)
    {
        const int n = static_cast<int>(t.size());
        if (i < n && IsWordChar(t[static_cast<size_t>(i)]))
            while (i < n && IsWordChar(t[static_cast<size_t>(i)]))
                ++i;
        else if (i < n && t[static_cast<size_t>(i)] != ' ')
            ++i; // punctuation / line break: one step
        while (i < n && t[static_cast<size_t>(i)] == ' ')
            ++i;
        return i;
    }

    // Double-click: the word (or run of spaces, or single symbol) at i.
    std::pair<int, int> WordAt(const std::string& t, int i)
    {
        const int n = static_cast<int>(t.size());
        if (n == 0)
            return { 0, 0 };
        if (i >= n || (i > 0 && !IsWordChar(t[static_cast<size_t>(i)]) && IsWordChar(t[static_cast<size_t>(i - 1)])))
            --i; // clicked just after a word's end: that word
        const char c = t[static_cast<size_t>(i)];
        const auto same = [&](char o) { return IsWordChar(c) ? IsWordChar(o) : (c == ' ' ? o == ' ' : false); };
        int a = i, b = i + 1;
        while (a > 0 && same(t[static_cast<size_t>(a - 1)]))
            --a;
        while (b < n && same(t[static_cast<size_t>(b)]))
            ++b;
        return { a, b };
    }

    // English only: printable ASCII + newline. Tabs become spaces, \r is dropped.
    std::string CleanText(const char* raw)
    {
        std::string out;
        if (!raw)
            return out;
        for (const char* p = raw; *p; ++p)
        {
            const unsigned char c = static_cast<unsigned char>(*p);
            if (c == '\n' || (c >= 32 && c <= 126))
                out.push_back(static_cast<char>(c));
            else if (c == '\t')
                out.push_back(' ');
        }
        return out;
    }

    Recti NodeScreenRect(const CanvasCamera& camera, const Recti& world)
    {
        const Vec2i a = camera.WorldToScreen(world.Position());
        const Vec2i b = camera.WorldToScreen({ world.Right(), world.Bottom() });
        return { a.x, a.y, b.x - a.x, b.y - a.y };
    }
}

bool TextEditor::Target(const Document& doc, Node& out) const
{
    if (EditingLabel())
    {
        const Connector* c = doc.FindConnector(m_labelConnector);
        if (!c || m_labelIndex < 0 || m_labelIndex >= static_cast<int>(c->labels.size()))
            return false;
        out = ConnectorGeometry::LabelBox(doc, *c, m_labelIndex);
        return true;
    }
    const Node* node = doc.FindNode(m_nodeId);
    if (!node)
        return false;
    out = *node;
    return true;
}

TextSection& TextEditor::Section(Document& doc)
{
    if (EditingLabel())
        return m_labelSection;
    return doc.FindNode(m_nodeId)->Section(m_section);
}

CharStyle TextEditor::TypingStyle(const TextSection& section) const
{
    if (m_pendingStyle)
        return *m_pendingStyle;
    // Continue the style of the character before the caret (or after it at the very start).
    const int at = m_caret > 0 ? m_caret - 1 : 0;
    return RichText::StyleAt(section.runs, at);
}

void TextEditor::Begin(Document& doc, int nodeId, TextSectionId section, const CanvasCamera& camera,
                       const Vec2i& screenPoint)
{
    const Node* node = doc.FindNode(nodeId);
    if (!node || node->locked)
        return;

    m_active = true;
    m_chartUid = doc.Uid();
    m_labelConnector = -1;
    m_nodeId = nodeId;
    m_section = section;
    m_before = *node;
    m_tick = 0;
    m_lastClickTick = -1000;
    m_undo.clear();
    m_pendingStyle.reset();
    m_mouseSelecting = false;
    m_frame = 0;
    m_caret = m_anchor = TextLayout::HitTest(*node, section, camera, screenPoint);
}

void TextEditor::BeginLabel(Document& doc, int connectorId, int labelIndex, const CanvasCamera& camera,
                            const Vec2i& screenPoint, ChartObjects before, bool isNew)
{
    const Connector* c = doc.FindConnector(connectorId);
    if (!c || labelIndex < 0 || labelIndex >= static_cast<int>(c->labels.size()))
        return;

    m_active = true;
    m_chartUid = doc.Uid();
    m_nodeId = -1;
    m_section = TextSectionId::Body;
    m_labelConnector = connectorId;
    m_labelIndex = labelIndex;
    m_labelIsNew = isNew;
    const ConnectorLabel& label = c->labels[static_cast<size_t>(labelIndex)];
    m_labelSection = TextSection{};
    m_labelSection.text = label.text;
    m_labelSection.fontSize = label.fontSize;
    m_labelSection.runs = label.runs;
    m_labelSection.hAlign = label.hAlign;
    m_labelSection.fontFamily = label.fontFamily;
    m_labelBefore = m_labelSection;
    m_pendingStyle.reset();
    m_beforeChart = std::move(before);
    m_tick = 0;
    m_lastClickTick = -1000;
    m_undo.clear();
    m_mouseSelecting = false;
    m_frame = 0;
    const Node box = ConnectorGeometry::LabelBox(doc, *c, labelIndex);
    m_caret = m_anchor = isNew ? 0 : TextLayout::HitTest(box, TextSectionId::Body, camera, screenPoint);
}

void TextEditor::Finish()
{
    if (!m_active)
        return;
    m_active = false;

    Workspace& ws = Workspace::GetInstance();
    Document* doc = ws.FindOpenDocumentByUid(m_chartUid);
    if (!doc)
        return;

    if (EditingLabel())
    {
        const Connector* c = doc->FindConnector(m_labelConnector);
        m_labelConnector = -1;
        if (!c || m_labelIndex < 0 || m_labelIndex >= static_cast<int>(c->labels.size()))
            return;
        Connector edited = *c;
        const bool empty = edited.labels[static_cast<size_t>(m_labelIndex)].text.empty();
        if (empty) // an empty label is removed
        {
            edited.labels.erase(edited.labels.begin() + m_labelIndex);
            doc->ReplaceConnector(edited);
        }
        const bool changed = m_labelIsNew ? !empty : (empty || !(m_labelSection == m_labelBefore));
        if (changed)
        {
            ws.PushDone(std::make_unique<SnapshotCommand>(m_chartUid, m_beforeChart, doc->Snapshot()));
            if (!doc->Save())
                ws.SaveActiveDocument();
        }
        return;
    }
    const Node* now = doc->FindNode(m_nodeId);
    if (!now)
        return;

    const bool changed = !(now->title == m_before.title) || !(now->body == m_before.body) ||
                         !(now->rect == m_before.rect) || now->titleHeight != m_before.titleHeight;
    // A group whose header grew with its title: keep its contents below it (one undo step with the text).
    if (changed && IsGroup(now->shape))
        if (ChartObjects after = doc->Snapshot(); Hierarchy::KeepContentsInBody(after, m_nodeId))
        {
            ChartObjects before = doc->Snapshot();
            for (Node& n : before.nodes)
                if (n.id == m_nodeId)
                    n = m_before;
            doc->Restore(after);
            ws.PushDone(std::make_unique<SnapshotCommand>(m_chartUid, std::move(before), std::move(after)));
            if (!doc->Save())
                ws.SaveActiveDocument();
            return;
        }
    if (changed)
    {
        ws.PushDone(std::make_unique<ReplaceNodesCommand>(
            m_chartUid, std::vector<ReplaceNodesCommand::Entry>{ { m_before, *now } }));
        if (!doc->Save())
            ws.SaveActiveDocument(); // marks the save error if it fails again
    }
}

void TextEditor::PushUndo(const Document& doc)
{
    Node node;
    if (!Target(doc, node))
        return;
    m_undo.push_back({ node.Section(m_section), m_caret, m_anchor });
    if (static_cast<int>(m_undo.size()) > TextConstants::kSessionUndoLimit)
        m_undo.erase(m_undo.begin());
}

void TextEditor::AfterTextChange(Document& doc)
{
    if (EditingLabel())
    {
        // Write the working text back: the label box follows the text every frame.
        if (const Connector* c = doc.FindConnector(m_labelConnector);
            c && m_labelIndex >= 0 && m_labelIndex < static_cast<int>(c->labels.size()))
        {
            Connector edited = *c;
            ConnectorLabel& label = edited.labels[static_cast<size_t>(m_labelIndex)];
            label.text = m_labelSection.text;
            label.runs = m_labelSection.runs;
            label.hAlign = m_labelSection.hAlign;
            label.fontFamily = m_labelSection.fontFamily;
            doc.ReplaceConnector(edited);
        }
    }
    else if (Node* node = doc.FindNode(m_nodeId))
        TextLayout::FitHeight(*node); // grow to fit (never shrinks by itself)
    m_frame = 0;                      // keep the caret visible while typing
}

void TextEditor::DeleteSelection(Document& doc)
{
    if (!HasSelection())
        return;
    TextSection& sec = Section(doc);
    RichText::Erase(sec.text, sec.runs, SelStart(), SelEnd());
    m_caret = m_anchor = SelStart();
}

void TextEditor::Insert(Document& doc, const std::string& s)
{
    DeleteSelection(doc);
    TextSection& sec = Section(doc);
    RichText::Insert(sec.text, sec.runs, m_caret, s, TypingStyle(sec));
    m_caret += static_cast<int>(s.size());
    m_anchor = m_caret;
}

void TextEditor::MoveTo(int index, bool select)
{
    if (index != m_caret)
        m_pendingStyle.reset(); // the caret moved: typing continues the text's own style
    m_caret = index;
    if (!select)
        m_anchor = m_caret;
    m_frame = 0;
}

void TextEditor::MoveVertical(Document& doc, const CanvasCamera& camera, int direction, bool select)
{
    Node target;
    if (!Target(doc, target))
        return;
    const Node* node = &target;
    const TextLayout::ScreenText placed = TextLayout::PlaceOnScreen(*node, m_section, camera);
    const std::string& text = node->Section(m_section).text;

    for (size_t i = 0; i < placed.lines.size(); ++i)
    {
        const auto& line = placed.lines[i];
        if (m_caret < line.start || m_caret > line.end)
            continue;
        const int target = static_cast<int>(i) + direction;
        if (target < 0)
            return MoveTo(0, select);
        if (target >= static_cast<int>(placed.lines.size()))
            return MoveTo(static_cast<int>(text.size()), select);

        // Same x on the other line.
        const int x = TextLayout::CaretX(node->Section(m_section), line, m_caret);
        const auto& other = placed.lines[static_cast<size_t>(target)];
        return MoveTo(TextLayout::HitTest(*node, m_section, camera, { x, other.y + other.height / 2 }), select);
    }
}

void TextEditor::Update(Document& doc, const CanvasCamera& camera)
{
    if (!m_active)
        return;
    Node target;
    if (doc.Uid() != m_chartUid || !Target(doc, target))
    {
        Finish();
        return;
    }
    const Node* node = &target;
    ++m_frame;
    ++m_tick;

    const std::string& current = Section(doc).text;
    const int length = static_cast<int>(current.size());
    m_caret = std::clamp(m_caret, 0, length);
    m_anchor = std::clamp(m_anchor, 0, length);

    // ---- Mouse: click inside the section moves the caret / drag selects; click elsewhere finishes ----
    const Vec2i mouse = MouseScreenPosition();
    const Recti sectionScreen = NodeScreenRect(camera, TextLayout::SectionRect(*node, m_section));
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        if (sectionScreen.Contains(mouse))
        {
            const bool doubleClick = m_tick - m_lastClickTick <= TextConstants::kDoubleClickFrames &&
                                     std::abs(mouse.x - m_lastClickScreen.x) <= TextConstants::kDoubleClickMaxMove &&
                                     std::abs(mouse.y - m_lastClickScreen.y) <= TextConstants::kDoubleClickMaxMove;
            const int hit = TextLayout::HitTest(*node, m_section, camera, mouse);
            if (doubleClick) // select the word
            {
                const auto [a, b] = WordAt(current, hit);
                MoveTo(a, false);
                MoveTo(b, true);
                m_mouseSelecting = false;
                m_lastClickTick = -1000; // a third click starts over
            }
            else
            {
                MoveTo(hit, ShiftDown());
                m_mouseSelecting = true;
                m_lastClickTick = m_tick;
                m_lastClickScreen = mouse;
            }
        }
        else
        {
            Finish();
            return;
        }
    }
    if (m_mouseSelecting)
    {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT))
            m_caret = TextLayout::HitTest(*node, m_section, camera, mouse);
        else
            m_mouseSelecting = false;
    }

    // ---- Finish ----
    if (IsKeyPressed(KEY_ESCAPE) || ((IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) && !CtrlDown()))
    {
        Finish();
        return;
    }

    const bool ctrl = CtrlDown();
    const bool shift = ShiftDown();

    // ---- Session undo ----
    if (ctrl && Pressed(KEY_Z))
    {
        if (!m_undo.empty())
        {
            const Snapshot s = m_undo.back();
            m_undo.pop_back();
            Section(doc) = s.section;
            m_caret = s.caret;
            m_anchor = s.anchor;
            AfterTextChange(doc);
        }
        return;
    }

    // ---- Editing keys ----
    if (ctrl && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)))
    {
        PushUndo(doc);
        Insert(doc, "\n");
        AfterTextChange(doc);
    }
    // Ctrl+Shift+W / E / R / T: align left / centre / right / justify (four keys in a row).
    if (ctrl && shift)
    {
        if (IsKeyPressed(KEY_W)) ApplyAlignment(doc, HAlign::Left, std::nullopt);
        if (IsKeyPressed(KEY_E)) ApplyAlignment(doc, HAlign::Centre, std::nullopt);
        if (IsKeyPressed(KEY_R)) ApplyAlignment(doc, HAlign::Right, std::nullopt);
        if (IsKeyPressed(KEY_T)) ApplyAlignment(doc, HAlign::Justify, std::nullopt);
    }
    if (ctrl && IsKeyPressed(KEY_B))
        ToggleFlag(doc, &CharStyle::bold);
    if (ctrl && IsKeyPressed(KEY_I))
        ToggleFlag(doc, &CharStyle::italic);
    if (ctrl && IsKeyPressed(KEY_U))
        ToggleFlag(doc, &CharStyle::underline);
    if (ctrl && IsKeyPressed(KEY_A))
    {
        m_anchor = 0;
        m_caret = length;
    }
    if (ctrl && (IsKeyPressed(KEY_C) || IsKeyPressed(KEY_X)) && HasSelection())
    {
        const std::string selected = Section(doc).text.substr(static_cast<size_t>(SelStart()),
                                                              static_cast<size_t>(SelEnd() - SelStart()));
        SetClipboardText(selected.c_str());
        if (IsKeyPressed(KEY_X))
        {
            PushUndo(doc);
            DeleteSelection(doc);
            AfterTextChange(doc);
        }
    }
    if (ctrl && Pressed(KEY_V))
    {
        const std::string pasted = CleanText(GetClipboardText());
        if (!pasted.empty())
        {
            PushUndo(doc);
            Insert(doc, pasted);
            AfterTextChange(doc);
        }
    }

    if (Pressed(KEY_BACKSPACE))
    {
        PushUndo(doc);
        if (HasSelection())
            DeleteSelection(doc);
        else if (m_caret > 0)
        {
            TextSection& sec = Section(doc);
            const int from = ctrl ? WordLeft(sec.text, m_caret) : m_caret - 1; // Ctrl: the word before
            RichText::Erase(sec.text, sec.runs, from, m_caret);
            m_anchor = m_caret = from;
        }
        AfterTextChange(doc);
    }
    if (Pressed(KEY_DELETE))
    {
        PushUndo(doc);
        if (HasSelection())
            DeleteSelection(doc);
        else if (m_caret < static_cast<int>(Section(doc).text.size()))
        {
            TextSection& sec = Section(doc);
            RichText::Erase(sec.text, sec.runs, m_caret, ctrl ? WordRight(sec.text, m_caret) : m_caret + 1);
        }
        AfterTextChange(doc);
    }

    // Typed characters (Ctrl shortcuts are not text).
    for (int c = GetCharPressed(); c > 0; c = GetCharPressed())
    {
        if (ctrl || c < 32 || c > 126)
            continue;
        PushUndo(doc);
        Insert(doc, std::string(1, static_cast<char>(c)));
        AfterTextChange(doc);
    }

    // ---- Caret movement ----
    const int len = static_cast<int>(Section(doc).text.size());
    const std::string& now = Section(doc).text;
    if (Pressed(KEY_LEFT)) // Ctrl: a word at a time
        MoveTo(ctrl ? WordLeft(now, m_caret) : !shift && HasSelection() ? SelStart() : std::max(0, m_caret - 1), shift);
    if (Pressed(KEY_RIGHT))
        MoveTo(ctrl ? WordRight(now, m_caret) : !shift && HasSelection() ? SelEnd() : std::min(len, m_caret + 1), shift);
    if (Pressed(KEY_UP))
        MoveVertical(doc, camera, -1, shift);
    if (Pressed(KEY_DOWN))
        MoveVertical(doc, camera, +1, shift);
    if (IsKeyPressed(KEY_HOME) || IsKeyPressed(KEY_END))
    {
        Node now;
        if (!Target(doc, now))
            return;
        const TextLayout::ScreenText placed = TextLayout::PlaceOnScreen(now, m_section, camera);
        for (const auto& line : placed.lines)
            if (m_caret >= line.start && m_caret <= line.end)
            {
                MoveTo(IsKeyPressed(KEY_HOME) ? line.start : line.end, shift);
                break;
            }
    }
}

void TextEditor::Draw(const Document& doc, const CanvasCamera& camera) const
{
    if (!m_active || doc.Uid() != m_chartUid)
        return;
    Node node;
    if (!Target(doc, node))
        return;
    // Outline of the section (or label box) being edited.
    Recti outlineWorld = TextLayout::SectionRect(node, m_section);
    if (EditingLabel())
        if (const Connector* c = doc.FindConnector(m_labelConnector))
            outlineWorld = ConnectorGeometry::LabelRect(doc, *c, m_labelIndex);
    const Recti section = NodeScreenRect(camera, outlineWorld);
    DrawRectangleLinesEx(ToRectangle(section), 1.0f, ColourConstants::kEditingOutline);

    const TextLayout::ScreenText placed = TextLayout::PlaceOnScreen(node, m_section, camera);
    const TextSection& sectionText = node.Section(m_section);
    auto xAt = [&](const TextLayout::ScreenLine& line, int i) { return TextLayout::CaretX(sectionText, line, i); };

    // Selection highlight.
    if (HasSelection())
    {
        for (const auto& line : placed.lines)
        {
            const int a = std::max(SelStart(), line.start);
            const int b = std::min(SelEnd(), line.end);
            if (a > b || (a == b && !(SelStart() <= line.end && SelEnd() > line.end)))
                continue;
            const int x0 = xAt(line, a);
            const int x1 = std::max(xAt(line, b), x0 + 4); // show selected line breaks too
            DrawRectangle(x0, line.y, x1 - x0, line.height, ColourConstants::kTextSelection);
        }
    }

    // Caret (blinking).
    if ((m_frame / TextConstants::kCaretBlinkFrames) % 2 == 0)
    {
        for (const auto& line : placed.lines)
        {
            if (m_caret < line.start || m_caret > line.end)
                continue;
            DrawRectangle(xAt(line, m_caret), line.y, 1, std::max(line.height, 2), ColourConstants::kTextCaret);
            break;
        }
    }
}

int TextEditor::WantedCursor(const Document& doc, const CanvasCamera& camera) const
{
    if (!m_active)
        return MOUSE_CURSOR_DEFAULT;
    Node node;
    if (!Target(doc, node))
        return MOUSE_CURSOR_DEFAULT;
    const Recti section = NodeScreenRect(camera, TextLayout::SectionRect(node, m_section));
    return section.Contains(MouseScreenPosition()) ? MOUSE_CURSOR_IBEAM : MOUSE_CURSOR_DEFAULT;
}

void TextEditor::ToggleFlag(Document& doc, bool CharStyle::*flag)
{
    // On if any selected character lacks it, otherwise off (typing style: flips).
    const TextSection& sec = Section(doc);
    bool on = true;
    if (HasSelection())
        on = !RichText::All(static_cast<int>(sec.text.size()), sec.runs, SelStart(), SelEnd(),
                            [&](const CharStyle& c) { return c.*flag; });
    else
        on = !(TypingStyle(sec).*flag);
    ApplyCharStyle(doc, [&](CharStyle& c) { c.*flag = on; });
}

void TextEditor::ApplyCharStyle(Document& doc, const std::function<void(CharStyle&)>& change)
{
    if (!m_active)
        return;
    TextSection& sec = Section(doc);
    if (!HasSelection())
    {
        CharStyle typing = TypingStyle(sec);
        change(typing);
        m_pendingStyle = typing; // used for the next typed text
        m_frame = 0;
        return;
    }
    PushUndo(doc);
    RichText::Modify(static_cast<int>(sec.text.size()), sec.runs, SelStart(), SelEnd(), change);
    AfterTextChange(doc);
}

void TextEditor::OverrideStyleState(const Document& doc, NodeEditor::StyleState& state) const
{
    if (!m_active)
        return;
    Node target;
    if (!Target(doc, target))
        return;
    const TextSection& sec = target.Section(m_section);

    // Default colour of this text: the object's (or label's) text colour.
    Color base = Style::Text(target);
    if (EditingLabel())
        if (const Connector* c = doc.FindConnector(m_labelConnector);
            c && m_labelIndex >= 0 && m_labelIndex < static_cast<int>(c->labels.size()))
            base = Style::LabelText(c->labels[static_cast<size_t>(m_labelIndex)]);

    std::vector<CharStyle> styles;
    if (HasSelection())
    {
        const std::vector<CharStyle> all = RichText::Expand(static_cast<int>(sec.text.size()), sec.runs);
        styles.assign(all.begin() + SelStart(), all.begin() + std::min(SelEnd(), static_cast<int>(all.size())));
    }
    if (styles.empty())
        styles.push_back(TypingStyle(sec));

    state.text = true;
    const auto shared = [&](auto get) {
        auto first = get(styles.front());
        for (const CharStyle& c : styles)
            if (!(get(c) == first))
                return std::optional<decltype(first)>{};
        return std::optional<decltype(first)>{ first };
    };
    state.bold = shared([](const CharStyle& c) { return c.bold; });
    state.italic = shared([](const CharStyle& c) { return c.italic; });
    state.underline = shared([](const CharStyle& c) { return c.underline; });
    state.strike = shared([](const CharStyle& c) { return c.strike; });
    state.textSize = shared([&](const CharStyle& c) { return c.size ? *c.size : sec.fontSize; });
    const auto colour = shared([&](const CharStyle& c) {
        const Color k = c.colour ? *c.colour : base;
        return (static_cast<unsigned>(k.r) << 24) | (static_cast<unsigned>(k.g) << 16) | (static_cast<unsigned>(k.b) << 8) | k.a;
    });
    state.hAlign = static_cast<int>(EditingLabel() ? sec.hAlign.value_or(HAlign::Centre) : TextLayout::HAlignOf(target, m_section));
    state.vAlignAllowed = !EditingLabel();
    state.font = sec.fontFamily;
    state.vAlign.reset();
    if (!EditingLabel())
        state.vAlign = static_cast<int>(TextLayout::VAlignOf(target, m_section));
    state.textColour.reset();
    if (colour)
        state.textColour = Color{ static_cast<unsigned char>(*colour >> 24), static_cast<unsigned char>((*colour >> 16) & 0xFF),
                                  static_cast<unsigned char>((*colour >> 8) & 0xFF), static_cast<unsigned char>(*colour & 0xFF) };
}

void TextEditor::ApplyAlignment(Document& doc, std::optional<HAlign> h, std::optional<VAlign> v)
{
    if (!m_active)
        return;
    PushUndo(doc);
    TextSection& sec = Section(doc);
    if (EditingLabel())
    {
        if (h)
            sec.hAlign = *h == HAlign::Centre ? std::nullopt : h; // labels: centre is the default, no vertical
    }
    else if (const Node* node = doc.FindNode(m_nodeId))
    {
        if (h)
            sec.hAlign = TextLayout::HAlignForStore(*node, m_section, *h);
        if (v)
            sec.vAlign = TextLayout::VAlignForStore(*node, m_section, *v);
    }
    AfterTextChange(doc);
}

void TextEditor::ApplyFont(Document& doc, const std::string& family)
{
    if (!m_active)
        return;
    PushUndo(doc);
    Section(doc).fontFamily = family == TextConstants::kDefaultFontFamily ? std::string{} : family;
    AfterTextChange(doc); // label box / node height follow the new font
}

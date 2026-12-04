#pragma once

#include "canvas/node_editor.hpp"
#include "colour_picker.hpp"
#include "font_picker.hpp"
#include "math_types.hpp"
#include "menu.hpp"

#include <optional>
#include <string>
#include <vector>

// Style toolbar (11b): a fixed bar under the menu bar (dockable in 11d).
//   Fill · Outline · outline width · [Header · separator width, groups only] | Text colour · font · size · B I U S ·
//   horizontal / vertical alignment |
//   Line colour · thickness | Lock
// Controls that don't apply to the selection are greyed. Mixed values show a striped swatch / "-".
class StyleToolbar
{
public:
    static Recti BoundsFor(int screenWidth, int top);

    struct Request
    {
        bool lockToggle = false;
        NodeEditor::StyleProp prop = NodeEditor::StyleProp::Fill;
        Color colour{ 0, 0, 0, 255 };
        int value = 0;
        std::string font; // StyleProp::Font: the chosen family
    };
    struct LockState
    {
        bool enabled = false; // objects selected
        bool locked = false;  // all of them locked
    };

    std::optional<Request> Update(const Recti& bounds, const NodeEditor::StyleState& style, LockState lock,
                                  bool inputEnabled);
    void Draw(const Recti& bounds, const NodeEditor::StyleState& style, LockState lock) const;
    bool IsPopupOpen() const { return m_picker.IsOpen() || m_dropdown.IsOpen() || m_fontPicker.IsOpen(); }
    void ClosePopups();

private:
    enum class Kind { Colour, Dropdown, Font, Toggle, Lock, Separator };
    struct Control
    {
        Kind kind;
        NodeEditor::StyleProp prop;
        const char* label;
        Recti rect;
        bool enabled;
    };
    std::vector<Control> Layout(const Recti& bounds, const NodeEditor::StyleState& style) const;

    ColourPicker m_picker;
    FontPicker m_fontPicker;
    MenuPanels m_dropdown;
    NodeEditor::StyleProp m_openProp = NodeEditor::StyleProp::Fill;
};

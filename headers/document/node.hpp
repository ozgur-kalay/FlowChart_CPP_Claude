#pragma once

#include "constants/text_constants.hpp"
#include "text/rich_text.hpp"
#include "math_types.hpp"

#include <raylib.h>

#include <optional>

#include <string>

// A node on a chart.
//   Node     : the plain box (one text area, the body)
//   Junction : round "Multi-directional Node" (was "Circle"), one text area (the body)
//   Question : a round node (like Junction) that marks decisions ("?" badge; YES/NO arrow labels come with connectors)
//   Group    : a board other objects sit on (title bar only, children found by `parent`)
//   Text     : free text: no fill/outline, no connectors, sized to its text (Phase 10)
//   Note     : sticky note: yellow fill + outline, wraps its text, no connectors, always drawn on top (Phase 10)
// What kind of canvas object it is (not its geometric shape; "rect" means a rectangle, e.g. Recti).
enum class ObjectKind
{
    Node,
    Junction,
    Question,
    Group,
    Text,
    Note,
};

inline bool IsGroup(ObjectKind shape)
{
    return shape == ObjectKind::Group;
}

// Text and Note objects: no pivots / connectors, not routing obstacles.
inline bool IsAnnotation(ObjectKind shape)
{
    return shape == ObjectKind::Text || shape == ObjectKind::Note;
}

inline bool IsRound(ObjectKind shape)
{
    return shape == ObjectKind::Junction || shape == ObjectKind::Question;
}

enum class TextSectionId
{
    Title,
    Body,
};

struct TextSection
{
    std::string text;
    int fontSize = TextConstants::kDefaultFontSize; // world px
    std::vector<StyleRun> runs;                     // per-character styling (11c-1); empty = plain
    std::optional<HAlign> hAlign;                   // only set when different from the default
    std::optional<VAlign> vAlign;
    std::string fontFamily; // 11c-3: "" = the default font (Segoe UI); a missing family falls back to it

    bool operator==(const TextSection& o) const
    {
        return text == o.text && fontSize == o.fontSize && runs == o.runs && hAlign == o.hAlign &&
               vAlign == o.vAlign && fontFamily == o.fontFamily;
    }
};

// Per-object style (11b). Only what the user changed is stored; anything unset follows the defaults in the
// constants (see NodeStyle helpers in canvas/style.hpp). Colours are RGBA; alpha is kept (255 for now) so
// opacity can be tried later without changing the file format.
struct NodeStyle
{
    std::optional<Color> fill;
    std::optional<Color> outline;
    std::optional<Color> text;
    std::optional<Color> header;     // groups only; unset = follows the body (a darker shade of the fill)
    std::optional<int> outlineWidth;   // world px
    std::optional<int> separatorWidth; // groups: header/body line, world px

    bool Empty() const { return !fill && !outline && !text && !header && !outlineWidth && !separatorWidth; }
};

struct Node
{
    int id = 0;            // unique within its chart, never reused
    ObjectKind shape = ObjectKind::Node;
    Recti rect{};          // world px
    bool locked = false;
    int parent = 0;        // id of the group this object belongs to (0 = none)

    TextSection title; // GROUPS only (title bar). Nodes use the body only (decided 2026-11-25).
    TextSection body;  // the text of Node / Junction / Question objects
    // Group title bar height the user set (divider position). Never drawn smaller than the title text
    // needs, so the effective height can be larger (see TextLayout). Unused by nodes.
    int titleHeight = TextConstants::kDefaultTitleHeight;

    // QUESTION nodes: which outgoing connectors hold the YES / NO slots (connector ids, 0 = free).
    // A slot is free again once that connector is gone or no longer starts here. Dropped on type change.
    int yesConnector = 0;
    int noConnector = 0;

    NodeStyle style;

    TextSection& Section(TextSectionId id) { return id == TextSectionId::Title ? title : body; }
    const TextSection& Section(TextSectionId id) const { return id == TextSectionId::Title ? title : body; }
};

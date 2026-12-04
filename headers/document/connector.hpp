#pragma once

#include "constants/text_constants.hpp"
#include "text/rich_text.hpp"
#include "math_types.hpp"

#include <raylib.h>

#include <optional>
#include <string>
#include <vector>

// Which side of an object an attached connector end sits on.
enum class Side
{
    Top,
    Right,
    Bottom,
    Left,
};

enum class ArrowHead
{
    None,
    Arrow,  // filled triangle (default end)
    Circle, // filled dot (default start)
};

// One end of a connector: attached to an object's side, or free at a point.
struct ConnectorEnd
{
    int nodeId = 0;     // 0 = free end
    Side side = Side::Right;
    int permille = 500; // position along the side, 0..1000 (Top/Bottom: left->right, Left/Right: top->bottom)
    Vec2i point{};      // free end: world position, or (arm) offset from the OTHER end's attachment point
    bool arm = false;   // free end that moves with the other (attached) end - "like an arm"

    bool Attached() const { return nodeId != 0; }
};

// A text label sitting ON a connector, in a box (solid fill + outline in the connector's colour).
struct ConnectorLabel
{
    std::string text;
    int fontSize = TextConstants::kDefaultFontSize; // world px
    int permille = 500;                             // position along the path, 0..1000 of its length
    std::optional<Color> textColour;                // unset = default text colour
    std::vector<StyleRun> runs;
    std::optional<HAlign> hAlign; // multi-line labels (11c-2); unset = centre
    std::string fontFamily;       // 11c-3: "" = default font                     // per-character styling (11c-1)
};

// A connector (arrow). Ownership = its START end (see notes: delete rules).
struct Connector
{
    int id = 0; // shares the chart's id counter with nodes
    ConnectorEnd start;
    ConnectorEnd end;
    ArrowHead startHead = ArrowHead::Circle;
    ArrowHead endHead = ArrowHead::Arrow;
    int thickness = 0;                 // 0 = use the global default
    Color colour = { 0, 0, 0, 255 };   // one colour for the line and both heads
    // Hand-edited path (segment movers): corner points incl. both ends. Used only while its first/last points
    // still match the ends; once an end (or its node) moves, the connector routes automatically again.
    std::vector<Vec2i> manualPath;
    std::vector<ConnectorLabel> labels; // deleted with the connector
    // Stacking (2026-12-02): a connector is drawn right above the higher of its two ends (at the level of their
    // deepest shared group). `above` (set by Arrange) lifts it to just above that sibling instead; 0 = default.
    int above = 0;
};

#pragma once

// Connectors (arrows) and pivots.
namespace ConnectorConstants
{
    // Pivots (world px)
    inline constexpr int kPivotSpacing = 10; // sub-pivots every N px along Node/group edges

    // Pivots (screen px)
    inline constexpr int kPivotMainRadius = 4;  // corners + edge centres
    inline constexpr int kPivotSubRadius  = 2;
    inline constexpr int kPivotHoverMargin = 12; // hovering this close to an object shows its pivots
    // Pivot BAND (screen px): pressing (or dropping a dragged end) anywhere from kPivotBandInside inside the edge to
    // kPivotBandOutside outside it picks the nearest pivot. Round shapes: within kPivotMainPriority of a dot.
    inline constexpr int kPivotBandInside   = 4;
    inline constexpr int kPivotBandOutside  = 10;
    inline constexpr int kPivotMainPriority = 10; // a corner / edge-centre pivot this close wins over nearer small ones
    inline constexpr int kPivotOffset      = 2;  // pivot DOTS are drawn this far outside the edge (along the side's
                                                 // outward direction); connectors still attach ON the edge

    // Lines
    inline constexpr int kDefaultThickness = 2;  // world px (global default)
    inline constexpr int kMinThickness     = 1;

    // Routing (world px)
    inline constexpr int kFreeEndAlign     = 20;  // a free end this close to the pivot's straight line lines up with it
    inline constexpr int kRouteStubCells   = 2;   // grid cells straight out of a pivot before the first bend
    inline constexpr int kRouteClearance   = 10;  // keep at least this far from obstacles (rounded up to the grid)
    inline constexpr int kRouteBendPenalty = 40;  // each bend costs like this much extra length (fewer bends)
    inline constexpr int kRouteSearchMargin = 400; // obstacles further than this from both ends are ignored (speed)
    inline constexpr int kHitTolerancePx   = 5;  // screen px around the line that counts as "on it"
    inline constexpr int kEndHandleSize    = 8;  // screen px squares at the ends of a selected connector

    // Labels (new labels; existing ones keep their saved font size)
    inline constexpr int kLabelFontSize     = 12; // world px
    inline constexpr int kLabelPadding      = 3;  // world px between the text and the box edge
    inline constexpr int kLabelMinChars     = 3;  // empty/short labels are at least this many characters wide
    inline constexpr int kLabelOutlineWidth = 1;  // screen px

    // Question nodes: default labels on the first two outgoing connectors
    inline constexpr const char* kYesLabel = "YES";
    inline constexpr const char* kNoLabel  = "NO";
    inline constexpr int kQuestionLabelPermille = 200; // close to the Question node (20% along the path)
    inline constexpr int kQuestionLabelFontSize = kLabelFontSize;

    // Arrowheads (multiples of the line thickness, world px)
    inline constexpr int kArrowLengthFactor = 5;
    inline constexpr int kArrowWidthFactor  = 4;
    inline constexpr int kStartDotFactor    = 2; // radius of the start circle
    inline constexpr int kMinArrowLength    = 8;
    inline constexpr int kMinStartDot       = 3;
}

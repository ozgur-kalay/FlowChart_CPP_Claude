#pragma once

// Nodes: sizes, handles, dragging, alignment guides.
namespace NodeConstants
{
    // Rectangle node (world px)
    inline constexpr int kDefaultWidth  = 160;
    inline constexpr int kDefaultHeight = 80;
    inline constexpr int kMinWidth      = 40;
    inline constexpr int kMinHeight     = 40;

    // Round nodes: Junction / Question (diameter, world px)
    inline constexpr int kDefaultRoundSize = 100;
    inline constexpr int kMinRoundSize     = 40;
    inline constexpr int kCircleSegments    = 72;  // smoothness of drawn circles
    inline constexpr int kQuestionBadgeRadius = 9; // screen px, the "?" badge on Question nodes

    // Click on a side-centre pivot: gap to the new node (world px; initially the default size in that direction)
    inline constexpr int kNewNodeGapX     = kDefaultWidth;     // Node, left/right
    inline constexpr int kNewNodeGapY     = kDefaultHeight;    // Node, up/down
    inline constexpr int kNewRoundNodeGap = kDefaultRoundSize; // Junction / Question, any direction

    // Note objects (world px)
    inline constexpr int kDefaultNoteWidth  = 160;
    inline constexpr int kDefaultNoteHeight = 160;

    // Groups (world px)
    inline constexpr int kDefaultGroupWidth  = 300;
    inline constexpr int kDefaultGroupHeight = 200;
    inline constexpr int kMinGroupWidth      = 80;
    inline constexpr int kMinGroupHeight     = 80;
    inline constexpr int kGroupTitleHeight   = 28;  // title bar of a new group
    inline constexpr int kGroupMargin        = 20;  // ENFORCED space between a group's edge and its children
    inline constexpr int kGroupBreakout      = 30;  // drag this far past the inner edge to pull a child outside
    inline constexpr int kDropTargetOutline  = 3;   // screen px, highlight of the group you are dropping onto

    // Drawing (screen px, independent of zoom)
    inline constexpr int kOutlineWidth  = 2;
    inline constexpr int kGroupOutlineWidth   = 3; // groups: 1 px heavier than nodes (Ozgur 2026-12-01)
    inline constexpr int kGroupSeparatorWidth = 2; // header/body line of a group (world px, scales with zoom)
    inline constexpr int kHandleSize    = 8;   // resize handle square
    inline constexpr int kHandleOffset  = 12;   // handles sit this far outside the node
    inline constexpr int kLockMarkSize  = 10;

    // Interaction (screen px)
    inline constexpr int kDragThreshold  = 3;  // mouse must move this far before a press becomes a drag
    inline constexpr int kGuidePullPx    = 6;  // alignment guides pull the node within this distance
    inline constexpr int kNestTitleMaxChars = 28; // "Add to "<group title>"" popup (longer titles end with ...)
}

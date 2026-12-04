#pragma once

#include <array>

// Canvas: grid, snapping, camera zoom.
namespace CanvasConstants
{
    // Grid
    inline constexpr int  kGridCellSize          = 20;   // px (world), also the snap size
    inline constexpr int  kGridMajorEvery        = 5;    // a main line every N cells
    inline constexpr int  kGridLineWidth         = 1;    // screen px
    inline constexpr int  kMinMinorLineSpacingPx = 6;    // hide minor lines when closer than this on screen
    inline constexpr int  kMinMajorLineSpacingPx = 6;    // hide main lines when closer than this on screen
    inline constexpr bool kSnapEnabledByDefault  = true;

    // Zoom (whole percent, 100 = 1:1)
    inline constexpr int kZoomDefaultPercent = 100;
    inline constexpr int kZoomMinPercent     = 10;
    inline constexpr int kZoomMaxPercent     = 400;
    inline constexpr int kZoomStepPercent    = 10;   // each wheel notch zooms by this % of current zoom
    inline constexpr int kZoomMenuStepPercent = 25;  // View > Zoom in / out
    inline constexpr int kZoomFitMarginPx     = 40;  // View > Zoom to fit all: screen px around everything
    inline constexpr int kRightClickMaxMovePx = 4;   // right press + release within this = a click (menu), else a pan

    // Quick zoom levels in the status bar zoom menu (zoom around the screen centre).
    inline constexpr std::array<int, 5> kZoomPresetsPercent = { 10, 50, 100, 200, 400 };
    inline constexpr int kGroupDotSize = 2;      // group board: dot where grid lines cross (screen px)
    inline constexpr int kGroupMajorDotSize = 3; // where two main lines cross
}

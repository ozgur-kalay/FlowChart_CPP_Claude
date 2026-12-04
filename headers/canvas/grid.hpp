#pragma once

#include "math_types.hpp"

#include <raylib.h>

class CanvasCamera;

// Grid + snapping settings. Phase 2: owned by the editor. Later: set from the style toolbar.
struct GridSettings
{
    int  cellSize    = 0;
    bool snapEnabled = false;

    static GridSettings Default();
};

// Round to the nearest grid line (works for negative values).
int   SnapValue(int value, int cellSize);
Vec2i SnapPoint(const Vec2i& point, int cellSize);

// Snaps only if snapping is enabled.
Vec2i ApplySnap(const Vec2i& point, const GridSettings& grid);

// Draws minor + main grid lines covering the visible canvas area (screen space, crisp 1 px lines).
void DrawGrid(const CanvasCamera& camera, const GridSettings& grid);

// Grid inside a group's board (world rect), drawn as DOTS where the grid lines would cross (2026-12-04). The
// lines sit on the SAME world positions as the canvas grid; which are main lines is counted LOCALLY from the first
// line inside the board (bigger dot where two main lines cross).
void DrawBoardGrid(const CanvasCamera& camera, const GridSettings& grid, const Recti& boardWorld, Color minorColour,
                   Color majorColour); // minor / major DOT colours

#include "canvas/grid.hpp"

#include "settings.hpp"

#include "canvas/canvas_camera.hpp"
#include "constants/canvas_constants.hpp"
#include "constants/colour_constants.hpp"

#include <raylib.h>

#include <algorithm>

GridSettings GridSettings::Default()
{
    return { Settings::GridSize(), Settings::Current().snap }; // project settings (11d-3)
}

int SnapValue(int value, int cellSize)
{
    if (cellSize <= 0)
        return value;
    // nearest multiple: floor((v + cell/2) / cell) * cell
    return static_cast<int>(FloorDiv(static_cast<long long>(value) + cellSize / 2, cellSize) * cellSize);
}

Vec2i SnapPoint(const Vec2i& point, int cellSize)
{
    return { SnapValue(point.x, cellSize), SnapValue(point.y, cellSize) };
}

Vec2i ApplySnap(const Vec2i& point, const GridSettings& grid)
{
    return grid.snapEnabled ? SnapPoint(point, grid.cellSize) : point;
}

namespace
{
    // Draws one set of lines (all minor or all main), every `step` world px.
    // skipEvery > 0: skip lines that fall on multiples of skipEvery (so minor lines don't overdraw main lines).
    void DrawLineSet(const CanvasCamera& camera, int step, int skipEvery, Color colour)
    {
        using namespace CanvasConstants;

        const Recti view = camera.Viewport();
        const Vec2i worldTopLeft = camera.ScreenToWorld({ view.Left(), view.Top() });
        const Vec2i worldBottomRight = camera.ScreenToWorld({ view.Right(), view.Bottom() });

        // Vertical lines
        for (long long x = FloorDiv(worldTopLeft.x, step) * step; x <= worldBottomRight.x; x += step)
        {
            if (skipEvery > 0 && FloorMod(x, skipEvery) == 0)
                continue;
            const int sx = camera.WorldToScreen({ static_cast<int>(x), 0 }).x;
            DrawRectangle(sx, view.Top(), kGridLineWidth, view.height, colour);
        }

        // Horizontal lines
        for (long long y = FloorDiv(worldTopLeft.y, step) * step; y <= worldBottomRight.y; y += step)
        {
            if (skipEvery > 0 && FloorMod(y, skipEvery) == 0)
                continue;
            const int sy = camera.WorldToScreen({ 0, static_cast<int>(y) }).y;
            DrawRectangle(view.Left(), sy, view.width, kGridLineWidth, colour);
        }
    }
}

void DrawGrid(const CanvasCamera& camera, const GridSettings& grid)
{
    using namespace CanvasConstants;

    if (grid.cellSize <= 0)
        return;

    const int minorStep = grid.cellSize;
    const int majorStep = grid.cellSize * kGridMajorEvery;

    const bool showMinor = camera.WorldLengthToScreen(minorStep) >= kMinMinorLineSpacingPx;
    const bool showMajor = camera.WorldLengthToScreen(majorStep) >= kMinMajorLineSpacingPx;

    if (showMinor)
        DrawLineSet(camera, minorStep, showMajor ? majorStep : 0, ColourConstants::kGridMinorLine);
    if (showMajor)
        DrawLineSet(camera, majorStep, 0, ColourConstants::kGridMajorLine);
}

void DrawBoardGrid(const CanvasCamera& camera, const GridSettings& grid, const Recti& board, Color minorColour,
                   Color majorColour)
{
    using namespace CanvasConstants;

    const int cell = grid.cellSize;
    if (cell <= 0 || board.width <= 0 || board.height <= 0)
        return;

    const bool showMinor = camera.WorldLengthToScreen(cell) >= kMinMinorLineSpacingPx;
    const bool showMajor = camera.WorldLengthToScreen(cell * kGridMajorEvery) >= kMinMajorLineSpacingPx;
    if (!showMinor && !showMajor)
        return;

    // Board on screen, clipped to the visible canvas.
    const Vec2i a = camera.WorldToScreen(board.Position());
    const Vec2i b = camera.WorldToScreen({ board.Right(), board.Bottom() });
    const Recti view = camera.Viewport();
    const int sx0 = std::max(a.x, view.Left()), sx1 = std::min(b.x, view.Right());
    const int sy0 = std::max(a.y, view.Top()), sy1 = std::min(b.y, view.Bottom());
    if (sx0 >= sx1 || sy0 >= sy1)
        return;

    // First canvas grid line inside the board on each axis = local line 0 (a main line).
    const long long firstX = FloorDiv(board.Left() + cell - 1, cell) * cell;
    const long long firstY = FloorDiv(board.Top() + cell - 1, cell) * cell;

    // Dots where the grid lines cross (2026-12-04, was lines): faint ones, a little stronger where two main
    // lines cross. Only the dots the zoom shows as separate (same spacing rules as the lines).
    const int minorDot = kGroupDotSize, majorDot = kGroupMajorDotSize;
    for (long long y = firstY; y < board.Bottom(); y += cell)
    {
        const bool majorY = FloorMod((y - firstY) / cell, kGridMajorEvery) == 0;
        const int py = camera.WorldToScreen({ 0, static_cast<int>(y) }).y;
        if (py < sy0 || py >= sy1)
            continue;
        for (long long x = firstX; x < board.Right(); x += cell)
        {
            const bool majorX = FloorMod((x - firstX) / cell, kGridMajorEvery) == 0;
            const bool major = majorX && majorY;
            if ((major && !showMajor) || (!major && !showMinor))
                continue;
            const int px = camera.WorldToScreen({ static_cast<int>(x), 0 }).x;
            if (px < sx0 || px >= sx1)
                continue;
            const int size = major ? majorDot : minorDot;
            DrawRectangle(px - size / 2, py - size / 2, size, size, major ? majorColour : minorColour);
        }
    }

}

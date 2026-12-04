#pragma once

#include "math_types.hpp"

#include <raylib.h>

// Camera over the unlimited canvas. All state is integer:
//   - target: world point shown at the centre of the viewport
//   - zoom:   whole percent (100 = 1:1)
// Conversion:  screen = (world - target) * zoom / 100 + viewportCentre
class CanvasCamera
{
public:
    CanvasCamera();

    // Screen area the canvas occupies (excludes status bar / toolbars). Call when the window size changes.
    void SetViewport(const Recti& viewport);
    const Recti& Viewport() const { return m_viewport; }

    // Right-drag pans, mouse wheel zooms toward the cursor. Only reacts when the mouse is inside the viewport.
    void HandleInput();

    // Set zoom (clamped) keeping the viewport centre fixed. Used by the zoom menu.
    void SetZoomCentered(int zoomPercent);

    // View menu: zoom in / out one step around the viewport centre.
    void ZoomStep(bool in);
    // Show a world rect (e.g. everything) with a screen margin; zoom clamped.
    void FitWorldRect(const Recti& world, int marginPx);
    // A right click (press + release without dragging) inside the viewport happened: true once, with its point.
    bool ConsumeRightClick(Vec2i& screenPoint);

    // Restore a saved camera (target + zoom, clamped).
    void SetState(const Vec2i& target, int zoomPercent);

    // True once after a pan finished or the zoom changed (used to trigger autosave).
    bool ConsumeChanged();

    Vec2i ScreenToWorld(const Vec2i& screen) const;
    Vec2i WorldToScreen(const Vec2i& world) const;
    int   WorldLengthToScreen(int length) const;

    int   ZoomPercent() const { return m_zoomPercent; }
    Vec2i Target() const { return m_target; }

    // For drawing world-space objects with BeginMode2D (float conversion happens here only).
    Camera2D ToRaylibCamera() const;

private:
    void ZoomAt(const Vec2i& screenPoint, int newZoomPercent);

    Recti m_viewport{};
    Vec2i m_target{};
    int   m_zoomPercent;
    bool  m_changed = false;

    // Panning: remember where the drag started to avoid rounding drift.
    bool  m_isPanning = false;
    Vec2i m_panStartMouse{};
    Vec2i m_panStartTarget{};
    bool  m_rightClick = false;
    Vec2i m_rightClickAt{};
};

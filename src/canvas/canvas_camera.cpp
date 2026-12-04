#include "canvas/canvas_camera.hpp"

#include "constants/canvas_constants.hpp"
#include "raylib_convert.hpp"

#include <algorithm>

CanvasCamera::CanvasCamera()
    : m_zoomPercent(CanvasConstants::kZoomDefaultPercent)
{
}

void CanvasCamera::SetViewport(const Recti& viewport)
{
    m_viewport = viewport;
}

void CanvasCamera::HandleInput()
{
    const Vec2i mouse = MouseScreenPosition();
    const bool mouseInView = m_viewport.Contains(mouse);

    // --- Pan (right drag) ---
    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && mouseInView)
    {
        m_isPanning = true;
        m_panStartMouse = mouse;
        m_panStartTarget = m_target;
    }
    if (m_isPanning)
    {
        if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT))
        {
            const Vec2i delta = mouse - m_panStartMouse;
            m_target = {
                m_panStartTarget.x - static_cast<int>(FloorDiv(static_cast<long long>(delta.x) * 100, m_zoomPercent)),
                m_panStartTarget.y - static_cast<int>(FloorDiv(static_cast<long long>(delta.y) * 100, m_zoomPercent)),
            };
        }
        else
        {
            m_isPanning = false;
            const Vec2i moved = mouse - m_panStartMouse;
            if (std::abs(moved.x) <= CanvasConstants::kRightClickMaxMovePx &&
                std::abs(moved.y) <= CanvasConstants::kRightClickMaxMovePx)
            {
                m_target = m_panStartTarget; // a click, not a pan
                m_rightClick = true;
                m_rightClickAt = m_panStartMouse;
            }
            else if (!(m_target == m_panStartTarget))
                m_changed = true;
        }
    }

    // --- Zoom (wheel, toward cursor) ---
    const float wheel = GetMouseWheelMove(); // raylib boundary: only the sign is used
    if (wheel != 0.0f && mouseInView && !m_isPanning)
    {
        using namespace CanvasConstants;
        int newZoom = m_zoomPercent;
        if (wheel > 0.0f)
            newZoom = std::max(m_zoomPercent + 1, m_zoomPercent * (100 + kZoomStepPercent) / 100);
        else
            newZoom = std::min(m_zoomPercent - 1, m_zoomPercent * 100 / (100 + kZoomStepPercent));
        ZoomAt(mouse, std::clamp(newZoom, kZoomMinPercent, kZoomMaxPercent));
    }
}

bool CanvasCamera::ConsumeRightClick(Vec2i& screenPoint)
{
    if (!m_rightClick)
        return false;
    m_rightClick = false;
    screenPoint = m_rightClickAt;
    return true;
}

void CanvasCamera::ZoomStep(bool in)
{
    using namespace CanvasConstants;
    const int next = in ? std::max(m_zoomPercent + 1, m_zoomPercent * (100 + kZoomMenuStepPercent) / 100)
                        : std::min(m_zoomPercent - 1, m_zoomPercent * 100 / (100 + kZoomMenuStepPercent));
    SetZoomCentered(next);
}

void CanvasCamera::FitWorldRect(const Recti& world, int marginPx)
{
    using namespace CanvasConstants;
    const int w = std::max(1, m_viewport.width - 2 * marginPx);
    const int h = std::max(1, m_viewport.height - 2 * marginPx);
    const int zoomX = static_cast<int>(100LL * w / std::max(1, world.width));
    const int zoomY = static_cast<int>(100LL * h / std::max(1, world.height));
    m_zoomPercent = std::clamp(std::min(zoomX, zoomY), kZoomMinPercent, kZoomMaxPercent);
    m_target = world.Center();
    m_changed = true;
}

void CanvasCamera::SetZoomCentered(int zoomPercent)
{
    using namespace CanvasConstants;
    ZoomAt(m_viewport.Center(), std::clamp(zoomPercent, kZoomMinPercent, kZoomMaxPercent));
}

void CanvasCamera::SetState(const Vec2i& target, int zoomPercent)
{
    using namespace CanvasConstants;
    m_target = target;
    m_zoomPercent = std::clamp(zoomPercent, kZoomMinPercent, kZoomMaxPercent);
    m_isPanning = false;
    m_changed = false;
}

bool CanvasCamera::ConsumeChanged()
{
    const bool changed = m_changed;
    m_changed = false;
    return changed;
}

void CanvasCamera::ZoomAt(const Vec2i& screenPoint, int newZoomPercent)
{
    if (newZoomPercent == m_zoomPercent)
        return;

    // Keep the world point under the cursor fixed on screen.
    const Vec2i worldUnderCursor = ScreenToWorld(screenPoint);
    m_zoomPercent = newZoomPercent;
    m_changed = true;
    const Vec2i fromCentre = screenPoint - m_viewport.Center();
    m_target = {
        worldUnderCursor.x - static_cast<int>(FloorDiv(static_cast<long long>(fromCentre.x) * 100, m_zoomPercent)),
        worldUnderCursor.y - static_cast<int>(FloorDiv(static_cast<long long>(fromCentre.y) * 100, m_zoomPercent)),
    };
}

Vec2i CanvasCamera::ScreenToWorld(const Vec2i& screen) const
{
    const Vec2i fromCentre = screen - m_viewport.Center();
    return {
        static_cast<int>(FloorDiv(static_cast<long long>(fromCentre.x) * 100, m_zoomPercent)) + m_target.x,
        static_cast<int>(FloorDiv(static_cast<long long>(fromCentre.y) * 100, m_zoomPercent)) + m_target.y,
    };
}

Vec2i CanvasCamera::WorldToScreen(const Vec2i& world) const
{
    const Vec2i fromTarget = world - m_target;
    return Vec2i{
        static_cast<int>(FloorDiv(static_cast<long long>(fromTarget.x) * m_zoomPercent, 100)),
        static_cast<int>(FloorDiv(static_cast<long long>(fromTarget.y) * m_zoomPercent, 100)),
    } + m_viewport.Center();
}

int CanvasCamera::WorldLengthToScreen(int length) const
{
    return static_cast<int>(static_cast<long long>(length) * m_zoomPercent / 100);
}

Camera2D CanvasCamera::ToRaylibCamera() const
{
    Camera2D cam{};
    cam.offset = ToVector2(m_viewport.Center());
    cam.target = ToVector2(m_target);
    cam.rotation = 0.0f;
    cam.zoom = static_cast<float>(m_zoomPercent) / 100.0f;
    return cam;
}

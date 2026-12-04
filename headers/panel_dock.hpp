#pragma once

#include "math_types.hpp"

#include <vector>

// A panel shown in the dock (11d-1). The dock draws the frame (header, close button, resize grip);
// the panel draws and handles its content area.
class Panel
{
public:
    virtual ~Panel() = default;
    virtual const char* Title() const = 0;
    virtual void Update(const Recti& content, bool inputEnabled) = 0;
    virtual void Draw(const Recti& content) const = 0;
    virtual bool HasKeyboardFocus() const { return false; } // typing goes to the panel (e.g. a filter box)
    virtual void DropKeyboardFocus() {}
};

// Right-hand dock holding panels (one shown at a time; tabs when there are several). Resized by dragging its
// inner edge, closed with its x (re-opened from the View menu). Remembered in settings.json from 11d-3.
class PanelDock
{
public:
    void Add(Panel* panel);
    bool IsVisible() const { return m_visible; }
    void SetVisible(bool visible) { m_visible = visible; }
    int  Width() const { return m_width; }        // 0 = default
    void SetWidth(int width) { m_width = width; } // (clamped when laid out)

    // The dock's area inside the editor's middle area (empty when hidden).
    Recti BoundsIn(const Recti& middle) const;

    // True when the dock wants this frame's input: the mouse is over it, a resize drag is running or a panel
    // has keyboard focus. A press outside drops the keyboard focus first (so the canvas gets that press).
    bool WantsInput(const Recti& bounds);
    void Update(const Recti& bounds);
    void Draw(const Recti& bounds) const;
    int  WantedCursor(const Recti& bounds) const; // resize cursor over / while dragging the inner edge

private:
    Recti HeaderRect(const Recti& b) const;
    Recti CloseRect(const Recti& b) const;
    Recti ContentRect(const Recti& b) const;
    Recti GripRect(const Recti& b) const;
    Recti TabRect(const Recti& b, int index) const;

    std::vector<Panel*> m_panels;
    int  m_active = 0;
    bool m_visible = true;
    int  m_width = 0; // 0 = default
    bool m_resizing = false;
    int  m_resizeStartX = 0, m_resizeStartWidth = 0;
};

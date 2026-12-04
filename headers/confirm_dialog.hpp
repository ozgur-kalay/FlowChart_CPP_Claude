#pragma once

#include "math_types.hpp"

#include <raylib.h>

#include <string>
#include <vector>

// Modal dialog: title, message (lines split by '\n') and a row of buttons.
// While open it blocks all other input. Esc = the cancel button.
class ConfirmDialog
{
public:
    void Open(std::string title, std::string message, std::vector<std::string> buttons, int cancelIndex);
    void Close() { m_isOpen = false; }
    // Optional colour previews (label + swatch) shown above the buttons. Call after Open (Open clears them).
    void SetSwatches(std::vector<std::pair<std::string, Color>> swatches) { m_swatches = std::move(swatches); }
    bool IsOpen() const { return m_isOpen; }

    // Returns the clicked button index this frame (the dialog closes), or -1.
    int Update();
    void Draw() const;

private:
    struct Layout
    {
        Recti box;
        std::vector<Recti> buttons;
    };
    Layout ComputeLayout() const;
    std::vector<std::string> MessageLines() const;

    bool m_isOpen = false;
    std::string m_title;
    std::string m_message;
    std::vector<std::string> m_buttons;
    int m_cancelIndex = -1;
    std::vector<std::pair<std::string, Color>> m_swatches;
};

// Shared look for modal windows.
void DrawModalOverlay();
void DrawModalBox(const Recti& box);

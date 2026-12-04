#pragma once

#include "math_types.hpp"

#include <utility>

#include <string>

// Simple single-line text box. Temporary until the real text system (Phase 6).
// Typing appends at the end, Backspace deletes. Printable ASCII only for now.
class TextInput
{
public:
    void Clear() { m_text.clear(); }
    void SetText(std::string text) { m_text = std::move(text); m_frameCounter = 0; }
    const std::string& Text() const { return m_text; }

    // Handles typing. Returns true if the text changed.
    bool Update(int maxLength);

    // fontSize 0 = kTextInputFontSize. The caret shows only when focused; `placeholder` (grey) shows while empty.
    void Draw(const Recti& bounds, int fontSize = 0, bool focused = true, const char* placeholder = "") const;

private:
    std::string m_text;
    int m_frameCounter = 0;
};

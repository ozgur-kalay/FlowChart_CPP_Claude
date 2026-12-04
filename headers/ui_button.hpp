#pragma once

#include "math_types.hpp"

// Simple immediate-mode button. Temporary — replaced by the full UI in Phase 11.
// Draws the button and returns true on the frame it is clicked (left button released over it).
bool DrawButton(const Recti& bounds, const char* label);

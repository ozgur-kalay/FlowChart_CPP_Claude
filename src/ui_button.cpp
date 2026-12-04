#include "ui_button.hpp"

#include "constants/colour_constants.hpp"
#include "constants/ui_constants.hpp"
#include "raylib_convert.hpp"
#include "text/font_cache.hpp"

#include <raylib.h>

bool DrawButton(const Recti& bounds, const char* label)
{
    const bool hovered = bounds.Contains(MouseScreenPosition());
    const bool pressed = hovered && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    const bool clicked = hovered && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);

    Color background = ColourConstants::kButtonBackground;
    if (pressed)
        background = ColourConstants::kButtonPressed;
    else if (hovered)
        background = ColourConstants::kButtonHover;

    DrawRectangle(bounds.x, bounds.y, bounds.width, bounds.height, background);
    DrawRectangleLinesEx(ToRectangle(bounds),
                         static_cast<float>(UiConstants::kButtonOutlineWidth),
                         ColourConstants::kButtonOutline);

    const int textWidth = UiTextWidth(label, UiConstants::kButtonFontSize);
    const int textX = bounds.x + (bounds.width - textWidth) / 2;
    const int textY = bounds.y + (bounds.height - UiConstants::kButtonFontSize) / 2;
    UiText(label, textX, textY, UiConstants::kButtonFontSize, ColourConstants::kButtonText);

    return clicked;
}

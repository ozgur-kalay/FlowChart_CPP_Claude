#include "text_input.hpp"

#include "constants/colour_constants.hpp"
#include "constants/ui_constants.hpp"
#include "raylib_convert.hpp"
#include "text/font_cache.hpp"

#include <raylib.h>

bool TextInput::Update(int maxLength)
{
    ++m_frameCounter;
    bool changed = false;

    for (int c = GetCharPressed(); c > 0; c = GetCharPressed())
    {
        if (c >= 32 && c <= 126 && static_cast<int>(m_text.size()) < maxLength)
        {
            m_text.push_back(static_cast<char>(c));
            changed = true;
        }
    }

    if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !m_text.empty())
    {
        m_text.pop_back();
        changed = true;
    }

    if (changed)
        m_frameCounter = 0; // keep the cursor visible while typing
    return changed;
}

void TextInput::Draw(const Recti& bounds, int fontSize, bool focused, const char* placeholder) const
{
    using namespace UiConstants;
    const int size = fontSize > 0 ? fontSize : kTextInputFontSize;

    DrawRectangle(bounds.x, bounds.y, bounds.width, bounds.height, ColourConstants::kTextInputBackground);
    DrawRectangleLinesEx(ToRectangle(bounds), 1.0f,
                         focused ? ColourConstants::kTextInputFocusOutline : ColourConstants::kTextInputOutline);

    const int textX = bounds.x + kTextInputPaddingX;
    const int textY = bounds.y + (bounds.height - size) / 2;
    BeginScissorMode(bounds.x + 1, bounds.y, bounds.width - 2, bounds.height);
    if (m_text.empty() && placeholder[0] != '\0')
        UiText(placeholder, textX, textY, size, ColourConstants::kTextInputPlaceholder);
    UiText(m_text.c_str(), textX, textY, size, ColourConstants::kTextInputText);

    const bool cursorVisible = focused && (m_frameCounter / kTextCursorBlinkFrames) % 2 == 0;
    if (cursorVisible)
    {
        const int cursorX = textX + UiTextWidth(m_text.c_str(), size) + 2;
        DrawRectangle(cursorX, textY, 2, size, ColourConstants::kTextInputText);
    }
    EndScissorMode();
}

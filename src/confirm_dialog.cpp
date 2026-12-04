#include "confirm_dialog.hpp"

#include "constants/colour_constants.hpp"
#include "constants/ui_constants.hpp"
#include "raylib_convert.hpp"
#include "ui_button.hpp"
#include "text/font_cache.hpp"

#include <raylib.h>

#include <algorithm>

void DrawModalOverlay()
{
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), ColourConstants::kModalOverlay);
}

void DrawModalBox(const Recti& box)
{
    DrawRectangle(box.x, box.y, box.width, box.height, ColourConstants::kModalBackground);
    DrawRectangleLinesEx(ToRectangle(box), 1.0f, ColourConstants::kModalOutline);
}

void ConfirmDialog::Open(std::string title, std::string message, std::vector<std::string> buttons, int cancelIndex)
{
    m_title = std::move(title);
    m_message = std::move(message);
    m_buttons = std::move(buttons);
    m_cancelIndex = cancelIndex;
    m_swatches.clear();
    m_isOpen = true;
}

std::vector<std::string> ConfirmDialog::MessageLines() const
{
    std::vector<std::string> lines;
    size_t start = 0;
    while (true)
    {
        const size_t end = m_message.find('\n', start);
        lines.push_back(m_message.substr(start, end - start));
        if (end == std::string::npos)
            break;
        start = end + 1;
    }
    return lines;
}

ConfirmDialog::Layout ConfirmDialog::ComputeLayout() const
{
    using namespace UiConstants;

    const int lineCount = static_cast<int>(MessageLines().size());
    const int height = kModalPadding + kModalTitleFontSize + kModalSectionGap +
                       lineCount * (kModalTextFontSize + kModalLineSpacing) + kModalSectionGap +
                       (m_swatches.empty() ? 0 : kModalSwatchRowHeight + kModalSectionGap) +
                       kModalButtonHeight + kModalPadding;

    Layout layout;
    layout.box = { (GetScreenWidth() - kModalWidth) / 2, (GetScreenHeight() - height) / 2, kModalWidth, height };

    const int count = static_cast<int>(m_buttons.size());
    const int innerWidth = kModalWidth - 2 * kModalPadding;
    const int buttonWidth = (innerWidth - (count - 1) * kModalButtonSpacing) / std::max(1, count);
    const int buttonY = layout.box.Bottom() - kModalPadding - kModalButtonHeight;
    for (int i = 0; i < count; ++i)
        layout.buttons.push_back({ layout.box.x + kModalPadding + i * (buttonWidth + kModalButtonSpacing), buttonY,
                                   buttonWidth, kModalButtonHeight });
    return layout;
}

int ConfirmDialog::Update()
{
    if (!m_isOpen)
        return -1;

    if (IsKeyPressed(KEY_ESCAPE) && m_cancelIndex >= 0)
    {
        Close();
        return m_cancelIndex;
    }

    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
    {
        const Layout layout = ComputeLayout();
        const Vec2i mouse = MouseScreenPosition();
        for (int i = 0; i < static_cast<int>(layout.buttons.size()); ++i)
        {
            if (layout.buttons[static_cast<size_t>(i)].Contains(mouse))
            {
                Close();
                return i;
            }
        }
    }
    return -1;
}

void ConfirmDialog::Draw() const
{
    using namespace UiConstants;

    if (!m_isOpen)
        return;

    const Layout layout = ComputeLayout();
    DrawModalOverlay();
    DrawModalBox(layout.box);

    int y = layout.box.y + kModalPadding;
    const int x = layout.box.x + kModalPadding;
    UiText(m_title.c_str(), x, y, kModalTitleFontSize, ColourConstants::kModalText);
    y += kModalTitleFontSize + kModalSectionGap;

    for (const std::string& line : MessageLines())
    {
        UiText(line.c_str(), x, y, kModalTextFontSize, ColourConstants::kModalText);
        y += kModalTextFontSize + kModalLineSpacing;
    }

    if (!m_swatches.empty()) // colour previews: swatch with its caption underneath
    {
        y += kModalSectionGap - kModalLineSpacing;
        int sx = x;
        for (const auto& [caption, colour] : m_swatches)
        {
            const int w = std::max(kModalSwatchWidth, UiTextWidth(caption.c_str(), kModalSwatchFontSize));
            const Recti sw{ sx + (w - kModalSwatchWidth) / 2, y, kModalSwatchWidth, kModalSwatchHeight };
            DrawRectangle(sw.x, sw.y, sw.width, sw.height, colour);
            DrawRectangleLinesEx(ToRectangle(sw), 1.0f, ColourConstants::kModalOutline);
            UiText(caption.c_str(), sx + (w - UiTextWidth(caption.c_str(), kModalSwatchFontSize)) / 2,
                     sw.Bottom() + 4, kModalSwatchFontSize, ColourConstants::kModalText);
            sx += w + kModalSwatchGap;
        }
    }

    for (size_t i = 0; i < m_buttons.size(); ++i)
        DrawButton(layout.buttons[i], m_buttons[i].c_str()); // visual only; clicks handled in Update
}

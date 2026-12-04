#include "bin_window.hpp"

#include "confirm_dialog.hpp"
#include "constants/colour_constants.hpp"
#include "constants/ui_constants.hpp"
#include "raylib_convert.hpp"
#include "ui_button.hpp"
#include "text/font_cache.hpp"

#include <raylib.h>

#include <algorithm>

void BinWindow::Open(std::vector<std::string> binCharts)
{
    m_charts = std::move(binCharts);
    m_checked.assign(m_charts.size(), false);
    m_scroll = 0;
    m_isOpen = true;
}

std::vector<std::string> BinWindow::SelectedCharts() const
{
    std::vector<std::string> selected;
    for (size_t i = 0; i < m_charts.size(); ++i)
        if (m_checked[i])
            selected.push_back(m_charts[i]);
    return selected;
}

bool BinWindow::AllChecked() const
{
    return !m_checked.empty() && std::all_of(m_checked.begin(), m_checked.end(), [](bool b) { return b; });
}

int BinWindow::VisibleRows() const
{
    return std::min(static_cast<int>(m_charts.size()), UiConstants::kBinMaxVisibleRows);
}

BinWindow::Layout BinWindow::ComputeLayout() const
{
    using namespace UiConstants;

    const int listHeight = std::max(1, VisibleRows()) * kBinRowHeight;
    const int height = kModalPadding + kModalTitleFontSize + kModalSectionGap + kModalTextFontSize +
                       kModalSectionGap + kBinRowHeight + listHeight + kModalSectionGap + kModalButtonHeight +
                       kModalPadding;

    Layout layout;
    layout.box = { (GetScreenWidth() - kModalWidth) / 2, (GetScreenHeight() - height) / 2, kModalWidth, height };

    const int innerX = layout.box.x + kModalPadding;
    const int innerWidth = kModalWidth - 2 * kModalPadding;
    const int headerY = layout.box.y + kModalPadding + kModalTitleFontSize + kModalSectionGap + kModalTextFontSize +
                        kModalSectionGap;
    layout.selectAllRow = { innerX, headerY, innerWidth, kBinRowHeight };
    layout.list = { innerX, headerY + kBinRowHeight, innerWidth, listHeight };

    const int buttonY = layout.box.Bottom() - kModalPadding - kModalButtonHeight;
    const int buttonWidth = (innerWidth - 2 * kModalButtonSpacing) / 3;
    layout.restoreButton = { innerX, buttonY, buttonWidth, kModalButtonHeight };
    layout.deleteButton = { innerX + buttonWidth + kModalButtonSpacing, buttonY, buttonWidth, kModalButtonHeight };
    layout.continueButton = { innerX + 2 * (buttonWidth + kModalButtonSpacing), buttonY, buttonWidth,
                              kModalButtonHeight };
    return layout;
}

Recti BinWindow::RowBounds(const Layout& layout, int visibleIndex) const
{
    return { layout.list.x, layout.list.y + visibleIndex * UiConstants::kBinRowHeight, layout.list.width,
             UiConstants::kBinRowHeight };
}

BinWindow::Action BinWindow::Update()
{
    if (!m_isOpen)
        return Action::None;

    if (IsKeyPressed(KEY_ESCAPE))
        return Action::Close;

    // Scroll long lists.
    const int maxScroll = std::max(0, static_cast<int>(m_charts.size()) - UiConstants::kBinMaxVisibleRows);
    const float wheel = GetMouseWheelMove(); // raylib boundary: sign only
    if (wheel < 0.0f)
        m_scroll = std::min(m_scroll + 1, maxScroll);
    else if (wheel > 0.0f)
        m_scroll = std::max(m_scroll - 1, 0);

    if (!IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
        return Action::None;

    const Layout layout = ComputeLayout();
    const Vec2i mouse = MouseScreenPosition();

    if (layout.selectAllRow.Contains(mouse))
    {
        const bool newValue = !AllChecked();
        std::fill(m_checked.begin(), m_checked.end(), newValue);
        return Action::None;
    }

    for (int i = 0; i < VisibleRows(); ++i)
    {
        if (RowBounds(layout, i).Contains(mouse))
        {
            const size_t index = static_cast<size_t>(m_scroll + i);
            m_checked[index] = !m_checked[index];
            return Action::None;
        }
    }

    const bool anySelected = !SelectedCharts().empty();
    if (layout.restoreButton.Contains(mouse) && anySelected)
        return Action::RestoreSelected;
    if (layout.deleteButton.Contains(mouse) && anySelected)
        return Action::DeleteSelected;
    if (layout.continueButton.Contains(mouse))
        return Action::Close;
    return Action::None;
}

namespace
{
    void DrawCheckbox(const Recti& row, bool checked)
    {
        using namespace UiConstants;
        const Recti box{ row.x + 6, row.y + (row.height - kCheckboxSize) / 2, kCheckboxSize, kCheckboxSize };
        DrawRectangleLinesEx(ToRectangle(box), 1.0f, ColourConstants::kCheckboxOutline);
        if (checked)
            DrawRectangle(box.x + 4, box.y + 4, box.width - 8, box.height - 8, ColourConstants::kCheckboxTick);
    }

    int RowTextX(const Recti& row)
    {
        return row.x + 6 + UiConstants::kCheckboxSize + 10;
    }
}

void BinWindow::Draw() const
{
    using namespace UiConstants;

    if (!m_isOpen)
        return;

    const Layout layout = ComputeLayout();
    DrawModalOverlay();
    DrawModalBox(layout.box);

    int y = layout.box.y + kModalPadding;
    const int x = layout.box.x + kModalPadding;
    const std::string title = "Bin - " + std::to_string(m_charts.size()) + " deleted chart(s)";
    UiText(title.c_str(), x, y, kModalTitleFontSize, ColourConstants::kModalText);
    y += kModalTitleFontSize + kModalSectionGap;
    UiText("Tick charts, then restore them or delete them permanently.", x, y, kModalTextFontSize,
             ColourConstants::kInfoText);

    const Vec2i mouse = MouseScreenPosition();

    // "Select all" row
    const Recti& header = layout.selectAllRow;
    if (header.Contains(mouse))
        DrawRectangle(header.x, header.y, header.width, header.height, ColourConstants::kRowHover);
    DrawCheckbox(header, AllChecked());
    UiText("Select all", RowTextX(header), header.y + (header.height - kModalTextFontSize) / 2, kModalTextFontSize,
             ColourConstants::kModalText);
    DrawRectangle(header.x, header.Bottom() - 1, header.width, 1, ColourConstants::kModalOutline);
    for (int i = 0; i < VisibleRows(); ++i)
    {
        const size_t index = static_cast<size_t>(m_scroll + i);
        const Recti row = RowBounds(layout, i);
        if (row.Contains(mouse))
            DrawRectangle(row.x, row.y, row.width, row.height, ColourConstants::kRowHover);

        DrawCheckbox(row, m_checked[index]);
        UiText(m_charts[index].c_str(), RowTextX(row), row.y + (row.height - kModalTextFontSize) / 2,
                 kModalTextFontSize, ColourConstants::kModalText);
    }
    if (static_cast<int>(m_charts.size()) > VisibleRows())
        UiText("(scroll for more)", layout.list.x, layout.list.Bottom() + 2, kModalTextFontSize - 4,
                 ColourConstants::kInfoText);

    DrawButton(layout.restoreButton, "Restore selected"); // visual only; clicks handled in Update
    DrawButton(layout.deleteButton, "Delete selected");
    DrawButton(layout.continueButton, "Continue");
}

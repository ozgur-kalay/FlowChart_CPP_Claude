#pragma once

#include "math_types.hpp"

#include <string>
#include <vector>

// Modal "Bin" window: lists the project's deleted charts with tick boxes (+ a "Select all" row).
// Buttons: Restore selected / Delete selected (permanent) / Continue.
class BinWindow
{
public:
    enum class Action
    {
        None,
        RestoreSelected,
        DeleteSelected,
        Close,
    };

    void Open(std::vector<std::string> binCharts);
    void Close() { m_isOpen = false; }
    bool IsOpen() const { return m_isOpen; }

    Action Update();
    void Draw() const;

    std::vector<std::string> SelectedCharts() const;

private:
    struct Layout
    {
        Recti box;
        Recti selectAllRow;
        Recti list;
        Recti restoreButton;
        Recti deleteButton;
        Recti continueButton;
    };
    Layout ComputeLayout() const;
    int VisibleRows() const;
    Recti RowBounds(const Layout& layout, int visibleIndex) const;
    bool AllChecked() const;

    bool m_isOpen = false;
    std::vector<std::string> m_charts;
    std::vector<bool> m_checked;
    int m_scroll = 0;
};

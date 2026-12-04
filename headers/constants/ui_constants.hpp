#pragma once

// Sizes for UI elements (start screen, buttons, captions).
namespace UiConstants
{
    // Help window (12c)
    inline constexpr int kHelpWidth       = 920; // capped to the screen
    inline constexpr int kHelpHeight      = 720; // capped to the screen; both tabs scroll
    inline constexpr int kHelpHeaderH     = 44;
    inline constexpr int kHelpTabH        = 34;
    inline constexpr int kHelpPad         = 16;
    inline constexpr int kHelpTitleSize   = 20;
    inline constexpr int kHelpFontSize    = 16;
    inline constexpr int kHelpGroupSize   = 16; // group headings (bold)
    inline constexpr int kHelpKeySize     = 15;
    inline constexpr int kHelpRowH        = 26;
    inline constexpr int kHelpKeyPadX     = 6;
    inline constexpr int kHelpCloseSize   = 24;
    inline constexpr int kHelpWheelPx     = 60;
    inline constexpr int kHelpScreenMargin = 20; // the window stays this far inside a small screen

    // Start screen (2026-11-28 redesign): sidebar | your projects | the selected project's charts
    inline constexpr int kStartSidebarWidth  = 230;
    inline constexpr int kStartChartsWidth   = 380;
    inline constexpr int kStartPad           = 16;
    inline constexpr int kStartTitleSize     = 24;  // "FlowChart" in the sidebar
    inline constexpr int kStartHeadingSize   = 20;  // "Your projects", project name over the charts
    inline constexpr int kStartTextSize      = 16;  // names, buttons
    inline constexpr int kStartMetaSize      = 13;  // chart counts, dates, column headers, hints
    inline constexpr int kStartButtonH       = 36;
    inline constexpr int kStartInputH        = 32;
    inline constexpr int kStartSearchWidth   = 220;
    inline constexpr int kStartProjectRowH   = 52;  // name + chart count
    inline constexpr int kStartChartRowH     = 36;
    inline constexpr int kStartHeaderH       = 56;  // heading row
    inline constexpr int kStartColumnHeadH   = 24;  // "Name / Last opened" row
    inline constexpr int kStartIconSize      = 18;
    inline constexpr int kStartWheelRows     = 3;   // rows scrolled per mouse-wheel notch
    inline constexpr int kStartLogoSize      = 26;
    inline constexpr int kStartFolderFooterH = 44;  // Settings at the bottom of the sidebar
    inline constexpr int kStartRowButtonW    = 84;  // Locate... / Remove on a missing project's row
    inline constexpr int kStartRowButtonH    = 26;
    inline constexpr int kNewDialogWidth     = 560; // New project dialog
    inline constexpr int kNewDialogLabelW    = 90;

    // Text input box
    inline constexpr int kTextInputWidth        = 420;
    inline constexpr int kTextInputHeight       = 44;
    inline constexpr int kTextInputFontSize     = 22;
    inline constexpr int kTextInputPaddingX     = 10;
    inline constexpr int kTextCursorBlinkFrames = 30;  // cursor on/off every N frames

    // Tab bar (top of editor)
    inline constexpr int kTabBarHeight       = 32;
    inline constexpr int kTabFontSize        = 16;
    inline constexpr int kTabPaddingX        = 16;
    inline constexpr int kTabCloseSize       = 16;   // the x box
    inline constexpr int kTabRenameMinWidth  = 120;  // the name box while renaming a tab
    inline constexpr int kTabGap             = 2;    // between tabs
    inline constexpr int kTabAddButtonWidth  = 32;

    // Modal dialogs (confirm, Bin window)
    inline constexpr int kModalWidth          = 680;
    inline constexpr int kModalPadding        = 20;
    inline constexpr int kModalTitleFontSize  = 24;
    inline constexpr int kModalTextFontSize   = 18;
    inline constexpr int kModalLineSpacing    = 6;
    inline constexpr int kModalButtonHeight   = 40;
    inline constexpr int kModalButtonSpacing  = 12;
    inline constexpr int kModalSectionGap     = 18;
    inline constexpr int kModalSwatchWidth    = 90;  // colour previews in a dialog (e.g. group header)
    inline constexpr int kModalSwatchHeight   = 34;
    inline constexpr int kModalSwatchFontSize = 16;
    inline constexpr int kModalSwatchGap      = 24;
    inline constexpr int kModalSwatchRowHeight = kModalSwatchHeight + 4 + kModalSwatchFontSize;

    // Bin window list
    inline constexpr int kBinRowHeight        = 32;
    inline constexpr int kBinMaxVisibleRows   = 8;   // scroll with the mouse wheel beyond this
    inline constexpr int kCheckboxSize        = 18;

    // Temporary canvas toolbar (left)
    inline constexpr int kToolbarWidth      = 64;

    // Panel dock (11d-1): right edge of the editor, under the tab bar
    inline constexpr int kPanelDefaultWidth = 260;
    inline constexpr int kPanelMinWidth     = 160;
    inline constexpr int kPanelMaxPercent   = 50;  // of the window width
    inline constexpr int kPanelGripWidth    = 5;   // resize handle on the inner (left) edge
    inline constexpr int kPanelHeaderHeight = 30;
    inline constexpr int kPanelFontSize     = 16;
    inline constexpr int kPanelPad          = 8;

    // Settings window (11d-3)
    inline constexpr int kSettingsWidth     = 760; // 640 until 2026-12-03 (App pages need the room)
    inline constexpr int kSettingsHeight    = 480;
    inline constexpr int kSettingsHeaderH   = 44;
    inline constexpr int kSettingsSectionW  = 150;
    inline constexpr int kSettingsPad       = 12;
    inline constexpr int kSettingsRowH      = 32;
    inline constexpr int kSettingsFontSize  = 15;
    inline constexpr int kSettingsTitleSize = 18;
    inline constexpr int kSettingsControlH  = 26;
    inline constexpr int kSettingsCheck     = 18;
    inline constexpr int kSettingsStepper   = 120;
    inline constexpr int kSettingsSwatchW   = 44;
    inline constexpr int kSettingsFontBoxW  = 190;
    inline constexpr int kSettingsButtonH   = 32;
    inline constexpr int kSettingsButtonMinW = 90;
    inline constexpr int kSettingsResetSize  = 18; // per-item reset arrow
    inline constexpr int kSettingsGroupH     = 26; // "This project" / "App" headings in the sidebar
    inline constexpr int kSettingsGroupGap   = 8;
    inline constexpr int kSettingsGroupSize  = 13;
    inline constexpr int kSettingsLabelW     = 130; // App pages: label column
    inline constexpr int kSettingsHintSize   = 13;
    inline constexpr int kSettingsMenuTextW  = 420; // recent folders dropdown: paths cut to this width

    // Chart tree panel (11d-1)
    inline constexpr int kTreeRowHeight     = 24;
    inline constexpr int kTreeIndent        = 16;  // per nesting level
    inline constexpr int kTreeIconSize      = 14;
    inline constexpr int kTreeFilterHeight  = 26;
    inline constexpr int kTreeFooterHeight  = 26;  // totals line
    inline constexpr int kTreeScrollbarW    = 10;
    inline constexpr int kTreeWheelRows     = 3;
    inline constexpr int kTreeMaxFilter     = 40;
    inline constexpr int kTreeMaxNameChars  = 60;  // longer names are cut (then shortened to fit with "...")
    inline constexpr int kToolButtonWidth   = 54;  // button incl. its caption (restyled 11d-4)
    inline constexpr int kToolButtonHeight  = 52;
    inline constexpr int kToolIconAreaH     = 32;  // icon area at the top of a button; caption below
    inline constexpr int kToolButtonGap     = 4;
    inline constexpr int kToolCaptionSize   = 16;  // caption font size
    inline constexpr int kToolbarTopPadding = 8;
    inline constexpr int kToolSeparatorGap  = 9;   // space (with a line) between Select and the build tools

    // Buttons (all)
    inline constexpr int kButtonFontSize      = 20;
    inline constexpr int kButtonOutlineWidth  = 1;

    // Editor messages (e.g. "no open charts")
    inline constexpr int kEditorInfoFontSize = 20;

    // Status bar
    inline constexpr int kStatusBarHeight   = 36;
    inline constexpr int kStatusBarFontSize = 16;
    inline constexpr int kStatusBarPaddingX = 10;  // inside each slot, both sides

    // Fixed widths for status bar items whose text changes (stops items to the right from jumping).
    // Fixed slot widths (text area, px) so nothing shifts as values change
    inline constexpr int kStatusBarZoomWidth     = 44;  // "100%"
    inline constexpr int kStatusBarPositionWidth = 110; // "X 1240  Y -380"
    inline constexpr int kStatusBarSnapWidth     = 30;  // "Snap"
    inline constexpr int kStatusBarGridWidth     = 46;  // "Grid 20"
    inline constexpr int kStatusBarContextWidth  = 300; // selection details / tool hint / editing hint

    // System messages (status bar, bottom right), e.g. "Saved"
    inline constexpr int kStatusMessageSeconds = 2;

    // Menu bar + dropdown / right-click menus (Phase 11a). Text drawn with the UI font (Segoe UI) at these sizes.
    inline constexpr int kMenuBarHeight       = 30; // Prev: 26 - Changed 18:35 26/11/2026. 
    inline constexpr int kMenuBarTitlePadX    = 9;   // left/right padding of a title in the bar
    inline constexpr int kMenuBarTitleInsetY  = 3;   // highlight box inset (top/bottom)
    inline constexpr int kMenuFontSize        = 16; //  Prev: 13 - Changed 18:35 26/11/2026. 
    inline constexpr int kMenuItemHeight      = 24;
    inline constexpr int kMenuSeparatorHeight = 9;
    inline constexpr int kMenuPadY            = 4;   // space above the first / below the last item
    inline constexpr int kMenuCheckColumn     = 24;  // left column for check marks
    inline constexpr int kMenuIconColumn      = 24;  // icon column after the check column (only when items have icons)
    inline constexpr int kMenuPadRight        = 12;
    inline constexpr int kMenuShortcutGap     = 28;  // min space between label and shortcut
    inline constexpr int kMenuArrowColumn     = 14;  // right column for the submenu arrow
    inline constexpr int kMenuMinWidth        = 170;
    inline constexpr int kMenuSubmenuOverlap  = 2;   // submenu overlaps its parent panel by this
    inline constexpr int kMenuItemInsetX      = 4;   // hover highlight inset from the panel edges

    // Popup menus (e.g. zoom menu)
    inline constexpr int kPopupItemHeight   = 24;
    inline constexpr int kPopupFontSize     = 16;
    inline constexpr int kPopupPaddingX     = 12;
    inline constexpr int kPopupMinWidth     = 90;
}

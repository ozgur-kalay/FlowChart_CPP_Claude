#pragma once

#include <raylib.h>

// All colours used by the app.
namespace ColourConstants
{
    // Canvas
    inline constexpr Color kCanvasBackground = { 255, 255, 255, 255 }; // white

    // Grid
    inline constexpr Color kGridMinorLine = { 235, 235, 235, 255 };
    inline constexpr Color kGridMajorLine = { 205, 205, 205, 255 };

    // Status bar
    inline constexpr Color kStatusBarMessage    = { 22, 92, 186, 255 };   // system message (bottom right)
    inline constexpr Color kStatusOk            = { 29, 140, 100, 255 };  // "Saved", snap-on dot
    inline constexpr Color kStatusError         = { 205, 55, 55, 255 };   // save error
    inline constexpr Color kStatusOff           = { 178, 178, 184, 255 }; // snap-off dot

    // Popup menus
    // Menu bar + menus (11a): neutral greys + one blue accent for hover / the open menu.
    inline constexpr Color kMenuBarBackground = { 247, 247, 248, 255 };
    inline constexpr Color kMenuBarBottomLine = { 218, 218, 222, 255 };
    inline constexpr Color kMenuBackground    = { 255, 255, 255, 255 };
    inline constexpr Color kMenuBorder        = { 200, 200, 206, 255 };
    inline constexpr Color kMenuText          = { 28, 28, 30, 255 };
    inline constexpr Color kMenuShortcutText  = { 128, 128, 134, 255 };
    inline constexpr Color kMenuDisabledText  = { 178, 178, 184, 255 };
    inline constexpr Color kMenuSeparator     = { 228, 228, 232, 255 };
    inline constexpr Color kMenuAccentFill    = { 226, 237, 252, 255 }; // hover / open menu
    inline constexpr Color kMenuAccentText    = { 22, 92, 186, 255 };

    inline constexpr Color kPopupBackground = { 250, 250, 250, 255 };
    inline constexpr Color kPopupOutline    = { 120, 120, 120, 255 };
    inline constexpr Color kPopupHover      = { 220, 220, 220, 255 };
    inline constexpr Color kPopupCurrent    = { 200, 220, 245, 255 }; // currently active option
    inline constexpr Color kPopupText       = { 0, 0, 0, 255 };

    // Start screen
    inline constexpr Color kErrorText = { 200, 30, 30, 255 };
    inline constexpr Color kInfoText  = { 110, 110, 110, 255 };

    // Modal dialogs
    inline constexpr Color kModalOverlay    = { 0, 0, 0, 90 };   // dims everything behind a dialog
    inline constexpr Color kModalBackground = { 250, 250, 250, 255 };
    inline constexpr Color kModalOutline    = { 80, 80, 80, 255 };
    inline constexpr Color kModalText       = { 0, 0, 0, 255 };
    inline constexpr Color kRowHover        = { 230, 230, 230, 255 };
    inline constexpr Color kCheckboxOutline = { 0, 0, 0, 255 };
    inline constexpr Color kCheckboxTick    = { 40, 120, 220, 255 };

    // Nodes
    inline constexpr Color kNodeFill            = { 255, 255, 255, 255 }; // white
    inline constexpr Color kNodeOutline         = { 0, 0, 0, 255 };       // black
    inline constexpr Color kNodeHoverOutline    = { 90, 150, 230, 255 };
    inline constexpr Color kNodeSelectedOutline = { 30, 110, 220, 255 };
    inline constexpr Color kNodeLockedOutline   = { 150, 150, 150, 255 };
    inline constexpr Color kLockMark            = { 120, 120, 120, 255 };
    inline constexpr Color kHandleFill          = { 255, 255, 255, 255 };
    inline constexpr Color kHandleOutline       = { 30, 110, 220, 255 };
    inline constexpr Color kSelectionBoxFill    = { 30, 110, 220, 40 };
    inline constexpr Color kSelectionBoxOutline = { 30, 110, 220, 200 };
    inline constexpr Color kAlignmentGuide      = { 230, 40, 140, 255 };
    inline constexpr Color kGroupFill           = { 255, 255, 255, 255 }; // white, like nodes
    inline constexpr Color kGroupOutline        = { 0, 0, 0, 255 };
    inline constexpr Color kGroupTitleFill      = { 225, 225, 225, 255 }; // light grey header: tells groups from nodes
    inline constexpr int   kHeaderShadePercent  = 88;  // a custom group fill: header = fill × this % (darker)
    inline constexpr Color kGroupGridDot  = { 210, 210, 210, 255 }; // group board DOTS (2026-12-04; were lines)
    inline constexpr Color kGroupGridMajorDot  = { 185, 185, 185, 255 }; // where two main lines cross
    inline constexpr Color kDropTarget          = { 40, 170, 90, 255 };   // group lights up: drop = join it

    // Node text
    inline constexpr Color kNodeText          = { 0, 0, 0, 255 };       // black (default text colour)
    inline constexpr Color kNodeDivider       = { 0, 0, 0, 255 };       // line between title and body
    inline constexpr Color kTextPlaceholder   = { 170, 170, 170, 255 }; // text too small to read
    inline constexpr Color kEmptyTextHint     = { 150, 150, 150, 255 }; // "Text" / "Note" placeholder
    inline constexpr Color kNoteFill          = { 255, 236, 140, 255 }; // sticky-note yellow
    inline constexpr Color kNoteOutline       = { 0, 0, 0, 255 };
    inline constexpr Color kTextObjectOutline = { 120, 120, 120, 255 }; // dashed outline (hover/selected)
    inline constexpr Color kTextCaret         = { 0, 0, 0, 255 };
    inline constexpr Color kTextSelection     = { 30, 110, 220, 90 };
    inline constexpr Color kEditingOutline    = { 30, 110, 220, 255 };

    // Connectors + pivots
    inline constexpr Color kConnectorDefault  = { 0, 0, 0, 255 };       // black
    inline constexpr Color kConnectorSelected = { 30, 110, 220, 255 };
    inline constexpr Color kConnectorHover    = { 90, 150, 230, 255 };
    inline constexpr Color kPivot             = { 30, 110, 220, 255 };
    inline constexpr Color kPivotSnapped      = { 40, 170, 90, 255 };   // the pivot a dragged end will attach to
    inline constexpr Color kEndHandleFill     = { 255, 255, 255, 255 };

    // Temporary canvas toolbar
    inline constexpr Color kToolIcon          = { 88, 88, 96, 255 };   // icons + captions (mid grey)

    // Text input
    inline constexpr Color kTextInputBackground = { 255, 255, 255, 255 };
    inline constexpr Color kTextInputOutline    = { 0, 0, 0, 255 };
    inline constexpr Color kTextInputText       = { 0, 0, 0, 255 };
    inline constexpr Color kTextInputFocusOutline = { 22, 92, 186, 255 };
    inline constexpr Color kStartRowHover         = { 242, 242, 245, 255 }; // start screen list rows
    inline constexpr Color kTextInputPlaceholder  = { 150, 150, 156, 255 };

    // Tab bar
    inline constexpr Color kTabBarBackground = { 230, 230, 230, 255 };
    inline constexpr Color kTabBarBottomLine = { 190, 190, 190, 255 };
    inline constexpr Color kTabBackground    = { 215, 215, 215, 255 };
    inline constexpr Color kTabHover         = { 235, 235, 235, 255 };
    inline constexpr Color kTabActive        = { 255, 255, 255, 255 };
    inline constexpr Color kTabText          = { 0, 0, 0, 255 };
    inline constexpr Color kTabCloseHover    = { 200, 60, 60, 255 };

    // Text
    inline constexpr Color kTextDefault = { 0, 0, 0, 255 }; // black

    // Simple buttons (start screen, temporary editor buttons)
    inline constexpr Color kButtonBackground = { 245, 245, 245, 255 };
    inline constexpr Color kButtonHover      = { 220, 220, 220, 255 };
    inline constexpr Color kButtonPressed    = { 200, 200, 200, 255 };
    inline constexpr Color kButtonOutline    = { 0, 0, 0, 255 };
    inline constexpr Color kButtonText       = { 0, 0, 0, 255 };
}

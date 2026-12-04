#pragma once

// Every keyboard shortcut label in ONE place (12c): the menus show these, and the Help window lists the table.
// Change a key here and in its handler; the labels follow everywhere.
namespace Shortcuts
{
    // File and charts
    inline constexpr const char* kSave = "Ctrl+S";
    inline constexpr const char* kNewChart = "Ctrl+N";
    inline constexpr const char* kRenameChart = "F2";
    inline constexpr const char* kSettings = "Ctrl+,";
    inline constexpr const char* kHelp = "F1";
    // Edit
    inline constexpr const char* kUndo = "Ctrl+Z";
    inline constexpr const char* kRedo = "Ctrl+Y";
    inline constexpr const char* kCut = "Ctrl+X";
    inline constexpr const char* kCopy = "Ctrl+C";
    inline constexpr const char* kPaste = "Ctrl+V";
    inline constexpr const char* kDuplicate = "Ctrl+D";
    inline constexpr const char* kSelectAll = "Ctrl+A";
    inline constexpr const char* kDelete = "Del";
    inline constexpr const char* kEditText = "Enter";
    // Arrange
    inline constexpr const char* kGroup = "Ctrl+G";
    inline constexpr const char* kLock = "Ctrl+L";
    inline constexpr const char* kToFront = "Ctrl+Shift+]";
    inline constexpr const char* kForward = "Ctrl+]";
    inline constexpr const char* kBackward = "Ctrl+[";
    inline constexpr const char* kToBack = "Ctrl+Shift+[";
    // View
    inline constexpr const char* kZoomFit = "F";
    inline constexpr const char* kZoomIn = "Ctrl+=";
    inline constexpr const char* kZoomOut = "Ctrl+-";
    inline constexpr const char* kZoom100 = "Ctrl+0";
    inline constexpr const char* kSnap = "G";

    struct Entry
    {
        const char* group;  // starts a new heading when it changes
        const char* action;
        const char* keys;
    };

    // The Help window's table: two columns, split at kSecondColumnStart.
    inline constexpr Entry kTable[] = {
        { "File and charts", "Save", kSave },
        { "File and charts", "New chart", kNewChart },
        { "File and charts", "Rename chart", kRenameChart },
        { "File and charts", "Settings", kSettings },
        { "File and charts", "Help", kHelp },
        { "Edit", "Undo", kUndo },
        { "Edit", "Redo", kRedo },
        { "Edit", "Cut", kCut },
        { "Edit", "Copy", kCopy },
        { "Edit", "Paste", kPaste },
        { "Edit", "Duplicate", kDuplicate },
        { "Edit", "Select all", kSelectAll },
        { "Edit", "Delete", kDelete },
        { "Edit", "Edit selected object's text", kEditText },
        { "Arrange", "Group", kGroup },
        { "Arrange", "Lock / unlock", kLock },
        { "Arrange", "Bring to front", kToFront },
        { "Arrange", "Bring forward", kForward },
        { "Arrange", "Send backward", kBackward },
        { "Arrange", "Send to back", kToBack },
        { "View", "Zoom to fit all", kZoomFit },
        { "View", "Zoom in / out", "Ctrl+=  Ctrl+-" },
        { "View", "Zoom 100%", kZoom100 },
        { "View", "Snap to grid", kSnap },
        { "View", "Pan", "Right-drag" },
        { "View", "Zoom at the mouse", "Wheel" },
        { "Text (while editing)", "Bold / italic / underline", "Ctrl+B  I  U" },
        { "Text (while editing)", "Align L / C / R / justify", "Ctrl+Shift+W  E  R  T" },
        { "Text (while editing)", "New line", "Ctrl+Enter" },
        { "Text (while editing)", "Finish / cancel", "Enter  Esc" },
        { "Text (while editing)", "Jump a word (+Shift selects)", "Ctrl+Left / Right" },
        { "Text (while editing)", "Line start / end", "Home  End" },
        { "Text (while editing)", "Select all text", kSelectAll },
        { "Mouse", "New connector", "Drag from an edge" },
        { "Mouse", "Menu for anything", "Right-click" },
        { "Mouse", "Edit text", "Double-click" },
    };
    inline constexpr int kSecondColumnStart = 20; // "View" starts the right-hand column
}

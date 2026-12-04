#pragma once

// Text: fonts, sizes, spacing, editing.
namespace TextConstants
{
    // Default font: Segoe UI (ships with Windows). Falls back to raylib's built-in font if missing.
    inline constexpr const char* kDefaultFontPath = "C:/Windows/Fonts/segoeui.ttf";
    // Faces of the default font (11c-1), indexed by FontFace: regular, bold, italic, bold italic.
    // A missing face falls back to the regular file.
    inline constexpr const char* kDefaultFontFaces[4] = {
        "C:/Windows/Fonts/segoeui.ttf", "C:/Windows/Fonts/segoeuib.ttf",
        "C:/Windows/Fonts/segoeuii.ttf", "C:/Windows/Fonts/segoeuiz.ttf",
    };

    // Font families (11c-3)
    inline constexpr const char* kDefaultFontFamily = "Segoe UI"; // what the files above are; stored as "" (default)
    inline constexpr const char* kWindowsDirFallback = "C:/Windows"; // when %WINDIR% is not set
    // A missing bold / italic file is faked: bold = drawn twice, this far apart (size / divisor, at least 1 px);
    // italic = slanted by this percent of the height.
    inline constexpr int kFakeBoldDivisor       = 18;
    inline constexpr int kFakeItalicSkewPercent = 20;

    // Rich text drawing (percent of the font size)
    inline constexpr int kBaselinePercent  = 80; // mixed sizes on a line: smaller text sits this far down
    inline constexpr int kUnderlinePercent = 92; // underline below the top of the text
    inline constexpr int kStrikePercent    = 56; // strikethrough below the top of the text
    inline constexpr int kDecorationDivisor = 14; // line thickness = size / this (at least 1 px)

    // Sizes (world px)
    inline constexpr int kDefaultFontSize   = 16; // title + body default
    inline constexpr int kMinFontSize       = 6;  // empty sections can shrink to one line of this size
    inline constexpr int kSectionPadding    = 6;  // space between text and the section edges
    inline constexpr int kDefaultTitleHeight = 28; // title section height of a new node

    // Line height = size + size * kLineSpacingPercent / 100
    inline constexpr int kLineSpacingPercent = 25;

    // Placeholders shown (not stored) while a Text / Note object is empty
    inline constexpr const char* kTextPlaceholder = "Text";
    inline constexpr const char* kNotePlaceholder = "Note";
    inline constexpr const char* kDefaultGroupTitle = "Group"; // new groups start with this title

    // Rendering
    inline constexpr int kMinRenderPx = 4;    // smaller on screen than this: drawn as placeholder lines
    inline constexpr int kMaxRenderPx = 256;  // largest font atlas size loaded

    // Editing
    inline constexpr int kCaretBlinkFrames   = 30;  // caret on/off every N frames
    inline constexpr int kDoubleClickFrames  = 20;  // two clicks within this many frames = double-click
    inline constexpr int kDoubleClickMaxMove = 4;   // screen px the mouse may move between the clicks
    inline constexpr int kDividerGrabPx      = 4;   // screen px above/below the divider that grab it
    inline constexpr int kSessionUndoLimit   = 500; // Ctrl+Z steps inside one editing session
}

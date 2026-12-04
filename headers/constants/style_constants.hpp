#pragma once

#include <raylib.h>

#include <array>

// Style toolbar + colour picker (Phase 11b).
namespace StyleConstants
{
    // Choices in the toolbar's dropdowns
    inline constexpr std::array<int, 6> kWidthChoices = { 1, 2, 3, 4, 5, 6 }; // outline width / line thickness (px)
    inline constexpr std::array<int, 8> kGridSizeChoices = { 8, 10, 12, 16, 20, 24, 32, 40 }; // settings (11d-3)
    inline constexpr std::array<int, 14> kTextSizeChoices = { 8, 10, 12, 14, 16, 18, 20, 24, 28, 32, 40, 48, 64, 72 };

    // Colour picker palette (3 rows of 8): neutrals, then light + strong tints
    inline constexpr std::array<Color, 24> kPalette = { {
        { 255, 255, 255, 255 }, { 241, 239, 232, 255 }, { 211, 209, 199, 255 }, { 136, 135, 128, 255 },
        { 44, 44, 42, 255 },    { 0, 0, 0, 255 },       { 252, 235, 235, 255 }, { 226, 75, 74, 255 },
        { 250, 238, 218, 255 }, { 239, 159, 39, 255 },  { 255, 236, 140, 255 }, { 234, 243, 222, 255 },
        { 99, 153, 34, 255 },   { 225, 245, 238, 255 }, { 29, 158, 117, 255 },  { 230, 241, 251, 255 },
        { 55, 138, 221, 255 },  { 24, 95, 165, 255 },   { 238, 237, 254, 255 }, { 127, 119, 221, 255 },
        { 251, 234, 240, 255 }, { 212, 83, 126, 255 },  { 250, 236, 231, 255 }, { 216, 90, 48, 255 },
    } };
    inline constexpr int kRecentColours = 8; // remembered for the session

    // Layout (screen px)
    inline constexpr int kStyleBarHeight   = 38;
    inline constexpr int kStyleFontSize    = 14;
    inline constexpr int kStylePadX        = 8;   // bar left padding
    inline constexpr int kStyleGap         = 4;   // between controls
    inline constexpr int kStyleGroupGap    = 10;  // around separators
    inline constexpr int kStyleControlH    = 26;
    inline constexpr int kStyleSwatch      = 16;
    inline constexpr int kStyleAlignIconSize = 14; // alignment dropdown icons (11c-2)
    inline constexpr int kStyleControlPadX = 6;
    inline constexpr int kStyleFontBoxWidth = 150; // font dropdown (11c-3)

    // Font picker popup (11c-3)
    inline constexpr int kFontPickerWidth        = 280;
    inline constexpr int kFontPickerPad          = 8;
    inline constexpr int kFontPickerSearchH      = 26;
    inline constexpr int kFontPickerRowH         = 26;
    inline constexpr int kFontPickerSeparatorH   = 9;
    inline constexpr int kFontPickerVisibleRows  = 14;
    inline constexpr int kFontPickerScrollbarW   = 10;
    inline constexpr int kFontPickerWheelRows    = 3;  // rows per mouse wheel step
    inline constexpr int kFontPickerLoadsPerFrame = 4; // fonts loaded for previews per frame (keeps scrolling smooth)
    inline constexpr int kFontPickerPreviewSize  = 16; // names drawn in their own font at this size
    inline constexpr int kFontPickerCheckW       = 18; // check mark column
    inline constexpr int kFontPickerMaxFilter    = 40;

    inline constexpr int kPickerSwatch     = 20;  // palette squares
    inline constexpr int kPickerGap        = 5;
    inline constexpr int kPickerPad        = 10;
    inline constexpr int kPickerSquare     = 160; // custom: saturation/value square
    inline constexpr int kPickerHueWidth   = 18;  // custom: hue bar
}

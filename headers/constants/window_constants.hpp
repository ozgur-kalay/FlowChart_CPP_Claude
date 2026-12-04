#pragma once

// Main window settings.
namespace WindowConstants
{
    inline constexpr const char* kTitle = "FlowChart";

    // Size used before the window is maximised (and when it is restored from maximised).
    inline constexpr int kDefaultWidth  = 1280;
    inline constexpr int kDefaultHeight = 720;

    // Smallest size the user can shrink the window to.
    inline constexpr int kMinWidth  = 800;
    inline constexpr int kMinHeight = 600;

    inline constexpr int kTargetFps = 60;
}

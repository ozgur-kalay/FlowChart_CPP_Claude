#pragma once

#include <filesystem>

// Where the app keeps its own files (installing, 2026-12-04).
//   Installed build (CMake FLOWCHART_INSTALLED_BUILD=ON): %APPDATA%\FlowChart\app_settings.json and
//     %APPDATA%\FlowChart\ImportedFonts\ (created on first use; the installer creates them too).
//   Dev build (default): the repo folder, from the CMake defines FLOWCHART_APP_SETTINGS_FILE and
//     FLOWCHART_IMPORTED_FONTS_DIR, so testing never mixes with an installed copy.
// Projects are not here: they live wherever the user puts them (document/project_list.hpp).
namespace AppPaths
{
    bool IsInstalledBuild();
    std::filesystem::path SettingsFile();
    std::filesystem::path ImportedFontsDir(); // created if missing
}

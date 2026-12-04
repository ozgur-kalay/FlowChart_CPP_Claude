#pragma once

// Files, folders and naming.
namespace FileConstants
{
    // Default location for new projects: <Documents>/FlowChart Projects, unless chosen in Settings > General.
    // See document/project_list.hpp (the projects themselves can live anywhere).
    inline constexpr const char* kDefaultProjectsFolderName = "FlowChart Projects";
    inline constexpr int kProjectFolderCheckFrames = 60; // editor: is the open project's folder still there? (~1 s)
#ifdef FLOWCHART_DEV_PROJECTS_DIR
    // Dev phase: the old Projects/ in the repo. Its projects are added to the list once (first start).
    inline constexpr const char* kDevProjectsDir = FLOWCHART_DEV_PROJECTS_DIR;
#else
    inline constexpr const char* kDevProjectsDir = "";
#endif

    // The app's own files: use AppPaths (platform/app_paths.hpp), which picks dev or installed locations.
    // Installed build: %APPDATA%\<kAppDataFolderName>\ (settings file + imported fonts folder).
    inline constexpr const char* kAppDataFolderName       = "FlowChart";
    inline constexpr const char* kAppSettingsFileName     = "app_settings.json";
    inline constexpr const char* kImportedFontsFolderName = "ImportedFonts";
#ifndef FLOWCHART_INSTALLED
#if !defined(FLOWCHART_IMPORTED_FONTS_DIR) || !defined(FLOWCHART_APP_SETTINGS_FILE)
#error "Dev build: FLOWCHART_IMPORTED_FONTS_DIR and FLOWCHART_APP_SETTINGS_FILE must be defined by CMake"
#endif
    // Dev build: both in the repo folder (11c-3, 11d-3).
    inline constexpr const char* kImportedFontsDir = FLOWCHART_IMPORTED_FONTS_DIR;
    inline constexpr const char* kAppSettingsFile  = FLOWCHART_APP_SETTINGS_FILE;
#endif
    inline constexpr const char* kProjectSettingsFileName = "settings.json";

    inline constexpr const char* kProjectFileName = "project.json";
    inline constexpr const char* kChartExtension  = ".json";
    inline constexpr const char* kBinFolderName   = "Bin";          // deleted charts (inside the project)
    inline constexpr const char* kRestoredSuffix  = " (Restored)";  // added on restore if the name is taken

    // Bump when the JSON layout changes; loaders use it to read older files.
    inline constexpr int kFormatVersion = 1;

    inline constexpr const char* kDefaultChartBaseName = "Chart"; // "Chart 1", "Chart 2", ...
    inline constexpr int kMaxNameLength = 40;                     // project / chart names
    inline constexpr int kJsonIndent    = 4;
}

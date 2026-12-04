#pragma once

#include <raylib.h>

#include <filesystem>
#include <string>
#include <vector>

// Settings (11d-3).
//   Project settings: settings.json in each project folder; only what differs from the defaults is stored.
//                     The defaults are the code constants (never overwritten). New objects use these values;
//                     existing objects keep their own style.
//   App settings:     app_settings.json (window, Chart tree panel, recent colours, last project, app options).
struct ProjectSettings
{
    // Canvas
    int  gridSize;
    bool snap;
    bool groupGrid;
    // New objects
    int nodeWidth, nodeHeight; // Node
    int roundSize;             // Junction / Question diameter
    int noteWidth, noteHeight;
    int groupWidth, groupHeight;
    Color nodeFill, nodeOutline; // Node / Junction / Question
    int outlineWidth;
    // Text
    std::string font;          // "" = the default font
    int textSize;
    Color textColour;
    // Connectors
    Color lineColour;
    int lineThickness;
    int labelSize;
    int stubCells;             // straight run out of a pivot before the first bend (grid cells)

    static ProjectSettings Defaults();
    bool operator==(const ProjectSettings& o) const;
};

struct AppSettings
{
    bool hasWindow = false; // a saved window placement exists
    int windowX = 0, windowY = 0, windowW = 0, windowH = 0;
    bool maximized = true;
    bool treeOpen = true;
    int treeWidth = 0;      // 0 = default
    std::vector<Color> recentColours;
    std::string lastProject; // UTF-8 folder path of the last opened project (was a name before 2026-12-04)
    // Projects (document/project_list.hpp): the list (UTF-8 folder paths) and where new ones go.
    bool hasProjectList = false;                 // false: first start of the list model (Init migrates)
    std::vector<std::string> projects;
    std::string defaultProjectLocation;          // "" = <Documents>/FlowChart Projects
    std::vector<std::string> legacyProjectFolders; // read from the old "projectsFolder" (migration only)
    bool openLastProject = false;   // start in the last project instead of the start screen
    bool hasMyDefaults = false;     // the user's own settings for new projects (App > New projects)
    ProjectSettings myDefaults{};
    bool hasSettingsPos = false; // the Settings window was moved (top-left, screen px)
    int settingsX = 0, settingsY = 0;
};

namespace Settings
{
    ProjectSettings& Current(); // what the editor uses now (includes the Settings window's live preview)
    AppSettings& App();

    // The open project's settings.json (or another project's, for Import).
    std::filesystem::path ProjectFile(const std::filesystem::path& projectFolder);
    ProjectSettings LoadProject(const std::filesystem::path& projectFolder); // missing / broken: defaults
    bool SaveProject(const std::filesystem::path& projectFolder, const ProjectSettings& settings);

    void LoadApp();
    bool SaveApp();

    // Grid size in force (routing, snapping, drawing).
    inline int GridSize() { return Current().gridSize; }
}

#pragma once

#include "confirm_dialog.hpp"
#include "settings_window.hpp"
#include "math_types.hpp"
#include "popup_menu.hpp"
#include "scenes/scene.hpp"
#include "text_input.hpp"

#include <ctime>
#include <filesystem>
#include <string>
#include <vector>

// Start screen (redesign 2026-11-28; project list 2026-12-04): sidebar (New project..., Import project...,
// Scan folder..., Settings) | Your projects (the project LIST: name + location, last opened first; missing
// ones greyed with Locate... / Remove) | the selected project's charts. Click selects, double-click opens.
// Right-click a project: Open / Rename / Show in Explorer / Remove from list / Delete (Recycle Bin).
// Projects are identified by their folder (UTF-8 path = "key"); two projects may share a name.
class StartScene : public Scene
{
public:
    StartScene();

    void Update() override;
    void Draw() override;

    // Read-only views (tests).
    const std::string& SelectedProject() const { return m_selectedProject; } // key (folder path)
    std::string SelectedProjectName() const;
    std::vector<std::string> VisibleProjectNames() const;
    std::vector<std::string> ChartNames() const;
    const std::string& Message() const { return m_message; }

private:
    struct ProjectRow
    {
        std::string key;               // UTF-8 folder path
        std::filesystem::path folder;
        std::string name;              // the folder's name
        bool missing = false;          // folder not found (deleted / moved / drive unplugged)
        int charts = 0;
        std::time_t opened = 0;        // project.json last written (opening a project rewrites it)
    };
    struct ChartRow
    {
        std::string name;
        std::time_t edited = 0;
    };
    enum class Focus { Search, NewName, Rename };
    enum class Target { None, Project, Chart };
    enum class Confirm { None, DeleteProject };

    struct Layout
    {
        Recti sidebar, main, charts;
        Recti newButton, importButton, scanButton;
        Recti settingsFooter;                // bottom of the sidebar: opens Settings (App pages)
        Recti search, projectList, openButton, chartList;
        // New project dialog
        Recti dialog, nameInput, locationBox, browseButton, createButton, cancelButton;
        int createsY = 0, errorY = 0;
    };
    Layout ComputeLayout() const;

    void RefreshProjects(); // re-reads the list (keeps the selection)
    void RefreshCharts();   // charts of the selected project
    std::vector<int> VisibleProjects() const; // indices into m_projects that pass the search
    std::vector<std::string> VisibleProjectKeys() const;
    const ProjectRow* FindRow(const std::string& key) const;
    void KeepSelectionVisible();
    Recti ProjectRowRect(const Layout& l, int row) const;
    Recti ChartRowRect(const Layout& l, int row) const;
    Recti RenameRect(const Layout& l) const; // the inline name box over the row being renamed
    Recti LocateRect(const Layout& l, int row) const; // missing project row buttons
    Recti RemoveRect(const Layout& l, int row) const;

    void UpdateMouse(const Layout& l);
    void UpdateKeys();
    void UpdateNewDialog(const Layout& l);
    bool DoubleClicked(Target target, const std::string& name);
    void SelectProject(const std::string& key);

    void OpenProject(const std::string& key);
    void OpenChart(const std::string& chartName);
    void OpenNewDialog();
    void CreateProject();
    void CloseNewProject();
    void ImportProject();
    void ScanFolder();
    void LocateProject(const std::string& key);
    void RemoveFromList(const std::string& key);
    void ExportProject(const std::string& key); // Save dialog, then a plain .zip of the whole folder
    void StartRename(Target target, const std::string& name);
    void CommitRename();
    void CancelRename();
    void DeleteChart(const std::string& chartName);
    void DeleteProject(const std::string& key);
    void ChooseMenu(int choice);
    std::string ShortPath(const std::filesystem::path& folder, int size, int width) const;
    void SetMessage(std::string text, bool error);

    void DrawSidebar(const Layout& l) const;
    void DrawProjects(const Layout& l) const;
    void DrawCharts(const Layout& l) const;
    void DrawSettingsFooter(const Layout& l) const;
    void DrawNewDialog(const Layout& l) const;

    std::vector<ProjectRow> m_projects;
    std::vector<ChartRow> m_charts;
    std::string m_selectedProject; // key
    std::string m_selectedChart;

    TextInput m_search;
    TextInput m_newName;
    TextInput m_renameInput;
    Focus m_focus = Focus::Search;
    bool m_newOpen = false;
    std::filesystem::path m_newLocation; // New project dialog
    std::string m_newError;

    Target m_renaming = Target::None;
    std::string m_renameOriginal; // project: key; chart: name

    PopupMenu m_menu;
    Target m_menuFor = Target::None;
    std::string m_menuTarget;
    bool m_menuMissing = false; // the menu is for a missing project (Locate / Remove only)
    ConfirmDialog m_confirm;
    SettingsWindow m_settings; // App pages only (no project open)
    Confirm m_confirmFor = Confirm::None;
    std::string m_deleteTarget;
    bool m_wasFocused = true; // window focus last frame (regained: refresh the lists)

    std::string m_message; // under the project list (errors red, info grey)
    bool m_messageIsError = false;

    int m_projectScroll = 0; // px
    int m_chartScroll = 0;

    int m_frame = 0;
    Target m_lastClickTarget = Target::None;
    std::string m_lastClickName;
    int m_lastClickFrame = -1000;
    Vec2i m_lastClickPos{};
};

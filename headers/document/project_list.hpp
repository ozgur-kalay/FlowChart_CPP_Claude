#pragma once

#include <filesystem>
#include <string>
#include <vector>

// The projects the app knows about (2026-12-04, replaces the single "projects folder"): a list of project
// FOLDERS that can live anywhere (Godot / Unity Hub style). Stored in app_settings.json ("projects", UTF-8
// paths). New projects go in the default location (Settings > General; default: <Documents>/FlowChart
// Projects). Import adds one project folder; Scan adds every project inside a folder. "Remove from list"
// keeps the files; deleting a project (Project::DeleteProject) sends it to the Recycle Bin.
namespace ProjectList
{
    // Default location for new projects.
    std::filesystem::path DefaultLocation();
    void SetDefaultLocation(const std::filesystem::path& folder); // "" = back to <Documents>/FlowChart Projects
    bool IsBuiltInDefault();                                       // no location chosen in Settings

    // First start of this version: the projects of the old "projects folder" (current + recent + dev
    // folder + default location) are added. Creates the default location. After Settings::LoadApp.
    void Init();

    std::vector<std::filesystem::path> Projects(); // as stored (missing ones too)
    bool Contains(const std::filesystem::path& folder);
    void Add(const std::filesystem::path& folder);
    void Remove(const std::filesystem::path& folder); // the files stay
    void Replace(const std::filesystem::path& from, const std::filesystem::path& to); // rename / Locate...

    bool IsProjectFolder(const std::filesystem::path& folder); // has project.json
    // Import project...: "" = added (or already in the list); else why not.
    std::string Import(const std::filesystem::path& folder);
    // Scan folder...: the folder itself and the folders directly inside it that are projects. Returns how
    // many were added (already listed ones don't count).
    int Scan(const std::filesystem::path& folder);

    // The remembered last project (Settings "lastProject": its folder).
    std::filesystem::path LastProject();
    void SetLastProject(const std::filesystem::path& folder); // "" = none

    // UTF-8 text <-> path (the settings file and drawing use UTF-8).
    std::string ToUtf8(const std::filesystem::path& path);
    std::filesystem::path FromUtf8(const std::string& text);
    std::filesystem::path Normal(const std::filesystem::path& path); // absolute, no trailing separator
    bool Same(const std::filesystem::path& a, const std::filesystem::path& b); // case-insensitive, normalised
}

#pragma once

#include <filesystem>
#include <string>
#include <vector>

// A project = a folder (anywhere; see document/project_list.hpp) holding project.json + one .json file per chart.
// The FOLDER CONTENTS decide which charts exist; project.json only keeps name, order and tab state.
class Project
{
public:
    // Creates <location>/<name>/ with project.json and an empty first chart, and adds it to the project list.
    // Returns error text, or "" on success.
    static std::string Create(const std::filesystem::path& location, const std::string& name, Project& outProject);

    // Loads (or repairs) a project folder: scans chart files, merges with project.json, rewrites project.json.
    static std::string Load(const std::filesystem::path& folder, Project& outProject);

    // Chart names in a project folder (scan only, no project.json needed).
    static std::vector<std::string> ListCharts(const std::filesystem::path& folder);

    // Start screen (closed projects only). Each returns error text, or "" on success.
    // Renames the project folder where it is (the list and "last project" follow).
    static std::string RenameProject(const std::filesystem::path& folder, const std::string& newName,
                                     std::filesystem::path& outNewFolder);
    // The project folder goes to the Recycle Bin and off the list.
    static std::string DeleteProject(const std::filesystem::path& folder);

    bool SaveProjectFile() const;

    const std::string& Name() const { return m_name; }
    const std::filesystem::path& Folder() const { return m_folder; }
    std::filesystem::path ChartPath(const std::string& chartName) const;

    const std::vector<std::string>& ChartOrder() const { return m_chartOrder; }
    const std::vector<std::string>& OpenTabs() const { return m_openTabs; }
    const std::string& ActiveTab() const { return m_activeTab; }

    void SetTabState(std::vector<std::string> openTabs, std::string activeTab);

    // Next free "Chart N" name.
    std::string NextChartName() const;
    void AddChartToOrder(const std::string& chartName);
    void RemoveChartFromOrder(const std::string& chartName);

    // Charts copied by hand keep the original's uid. This gives every duplicate (in the project folder
    // AND the Bin) a new uid. Winner of each duplicate group keeps its uid: a chart in `keepNames`
    // (open tabs + charts the project already knew), otherwise the oldest file. Returns how many were fixed.
    int FixDuplicateUids(const std::vector<std::string>& keepNames) const;

    // Renames a chart file and keeps the order / tab state. Error text or "".
    std::string RenameChart(const std::string& oldName, const std::string& newName);
    // Moves a chart to the Bin and drops it from the tab state. Error text or "".
    std::string DeleteChart(const std::string& chartName);

    // --- Bin (deleted charts live in <project>/Bin/) ---
    std::filesystem::path BinFolder() const;
    std::vector<std::string> ListBin() const;
    // Moves the chart file into Bin/ (numbered suffix if Bin already has that name). Returns error or "".
    std::string MoveChartToBin(const std::string& chartName);
    // Moves a binned chart back. Adds " (Restored)" if the name is taken. Returns error or "".
    std::string RestoreFromBin(const std::string& binName, std::string& outRestoredName);
    // PERMANENTLY deletes the given binned charts (not the Windows Recycle Bin). Removes Bin/ when empty.
    std::string DeleteFromBin(const std::vector<std::string>& binNames);

private:
    std::string m_name;
    std::filesystem::path m_folder;
    std::vector<std::string> m_chartOrder;
    std::vector<std::string> m_openTabs;
    std::string m_activeTab;
};

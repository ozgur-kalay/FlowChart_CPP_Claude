#pragma once

#include "document/command.hpp"
#include "document/document.hpp"
#include "document/project.hpp"

#include <memory>
#include <optional>
#include <string>
#include <vector>

// Singleton: the open project, its open chart tabs and the project-wide undo history
// for this app run (one active project per run).
class Workspace
{
public:
    static Workspace& GetInstance();

    Workspace(const Workspace&) = delete;
    Workspace& operator=(const Workspace&) = delete;

    // Each returns error text, or "" on success. They close any open project first.
    // New project <location>/<name> (the default location if none is given). Added to the project list.
    std::string NewProject(const std::filesystem::path& location, const std::string& name);
    std::string NewProject(const std::string& name);
    std::string OpenProject(const std::filesystem::path& folder); // also becomes the "last project"
    // Opens ONE chart of a project on its own. The project's remembered tabs are left untouched.
    std::string OpenChart(const std::filesystem::path& folder, const std::string& chartName);

    // Saves everything, closes the project and clears the undo history.
    void CloseProject();

    bool HasProject() const { return m_project.has_value(); }
    const Project* GetProject() const { return m_project ? &*m_project : nullptr; }

    // --- Tabs ---
    int TabCount() const { return static_cast<int>(m_tabs.size()); }
    int ActiveTabIndex() const { return m_activeTab; }
    Document* ActiveDocument();
    const Document& TabDocument(int index) const { return *m_tabs[static_cast<size_t>(index)]; }
    void SetActiveTab(int index); // not undoable

    // --- User actions (recorded in the undo history) ---
    void CloseTab(int index);
    std::string AddNewChart();
    // File > Save as copy: copies the active chart to "<name> copy" (numbered if taken), opens it in a new tab.
    // Undo moves the copy to the Bin (like New chart).
    std::string SaveChartCopy();
    std::vector<std::string> ClosedCharts() const;
    std::string OpenClosedChart(const std::string& chartName);
    std::string DeleteChart(int tabIndex); // -> Bin
    // Renames an open chart (file + tab + project list). Undoable. Error text or "".
    std::string RenameChart(int tabIndex, const std::string& newName);
    std::vector<std::string> BinCharts() const;
    std::string RestoreFromBin(const std::vector<std::string>& binNames);
    // PERMANENT delete of the given binned charts. NOT undoable.
    std::string DeleteFromBin(const std::vector<std::string>& binNames);

    // --- Undo / redo (project-wide, time order) ---
    // Records a command that has ALREADY been applied.
    void PushDone(std::unique_ptr<Command> command);
    // Applies a command now and records it. Returns false if it could not be applied.
    bool Execute(std::unique_ptr<Command> command);
    bool CanUndo() const { return !m_undo.empty(); }
    bool CanRedo() const { return !m_redo.empty(); }
    void Undo();
    void Redo();

    // --- Used by commands (no history) ---
    Document* FindOpenDocumentByUid(const std::string& uid);
    std::string RawOpenChart(const std::string& uid, bool activate);   // open (or activate) by uid
    bool RawCloseChart(const std::string& uid);                          // close tab by uid
    std::string RawMoveChartToBin(const std::string& uid);              // close tab if open, move file to Bin
    std::string RawRestoreChart(const std::string& uid, bool activate); // Bin -> project, open tab
    std::string RawRenameChart(const std::string& uid, const std::string& newName); // open or closed

    // The open project's folder was deleted outside the app: create it again and save everything open
    // (charts, project file, settings). "" = done.
    std::string RestoreProjectFolder();

    // Autosave the active chart (call after any change).
    void SaveActiveDocument();
    // Every open chart + the project file (tabs). Before an export.
    void SaveAll();
    bool HasSaveError() const { return m_saveError; }

private:
    Workspace() = default;

    std::string OpenTabsFromProject(const std::vector<std::string>& chartNames, const std::string& active);
    void SaveTabState();
    void RemoveTab(int index);
    int  FindTabByUid(const std::string& uid) const;
    std::string FindChartNameByUid(const std::string& uid) const; // in the project folder
    std::string FindBinNameByUid(const std::string& uid) const;   // in the Bin
    std::string OpenDocument(const std::string& chartName, bool activate);
    void SaveDocument(Document& doc);
    // Opens + activates the chart a command needs. False if it cannot be found.
    bool PrepareChart(const Command& command);
    std::vector<std::string> OpenChartNames() const;

    std::optional<Project> m_project;
    std::vector<std::unique_ptr<Document>> m_tabs;
    int m_activeTab = -1;
    bool m_singleChartMode = false; // opened via Open Chart: don't overwrite the project's remembered tabs
    bool m_saveError = false;

    std::vector<std::unique_ptr<Command>> m_undo;
    std::vector<std::unique_ptr<Command>> m_redo;
};

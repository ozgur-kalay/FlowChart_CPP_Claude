#include "document/workspace.hpp"

#include "settings.hpp"

#include "constants/file_constants.hpp"
#include "document/project_list.hpp"
#include "document/name_rules.hpp"

#include <algorithm>

namespace fs = std::filesystem;

Workspace& Workspace::GetInstance()
{
    static Workspace instance;
    return instance;
}

// =================================================================================================
// Project open / close
// =================================================================================================

std::string Workspace::NewProject(const std::string& name) { return NewProject(ProjectList::DefaultLocation(), name); }

std::string Workspace::NewProject(const fs::path& location, const std::string& name)
{
    CloseProject();

    Project project;
    if (std::string error = Project::Create(location, name, project); !error.empty())
        return error;
    if (const AppSettings& app = Settings::App(); app.hasMyDefaults) // App > New projects
        Settings::SaveProject(project.Folder(), app.myDefaults);

    m_project = std::move(project);
    m_singleChartMode = false;
    return OpenTabsFromProject(m_project->OpenTabs(), m_project->ActiveTab());
}

std::string Workspace::OpenProject(const fs::path& folder)
{
    CloseProject();

    Project project;
    if (std::string error = Project::Load(folder, project); !error.empty())
        return error;
    ProjectList::Add(folder); // opened from anywhere: it's in the list from now on

    m_project = std::move(project);
    m_singleChartMode = false;
    return OpenTabsFromProject(m_project->OpenTabs(), m_project->ActiveTab());
}

std::string Workspace::OpenChart(const fs::path& folder, const std::string& chartName)
{
    CloseProject();

    Project project;
    if (std::string error = Project::Load(folder, project); !error.empty())
        return error;

    m_project = std::move(project);
    m_singleChartMode = true;
    return OpenTabsFromProject({ chartName }, chartName);
}

std::string Workspace::OpenTabsFromProject(const std::vector<std::string>& chartNames, const std::string& active)
{
    std::string errors;
    for (const std::string& name : chartNames)
    {
        auto doc = std::make_unique<Document>(name, m_project->ChartPath(name));
        std::string error;
        if (doc->Load(error))
            m_tabs.push_back(std::move(doc));
        else
            errors += (errors.empty() ? "" : "\n") + error;
    }

    m_activeTab = m_tabs.empty() ? -1 : 0;
    for (int i = 0; i < TabCount(); ++i)
        if (m_tabs[static_cast<size_t>(i)]->Name() == active)
            m_activeTab = i;

    // A broken chart is skipped (its file is left untouched); the rest still open.
    if (!errors.empty() && m_tabs.empty() && !chartNames.empty())
    {
        CloseProject();
        return errors;
    }
    return {};
}

void Workspace::CloseProject()
{
    m_undo.clear(); // history lives until the project changes or the app closes
    m_redo.clear();

    if (!m_project)
        return;

    for (auto& doc : m_tabs)
        doc->Save();
    SaveTabState();

    m_tabs.clear();
    m_activeTab = -1;
    m_project.reset();
    m_singleChartMode = false;
    m_saveError = false;
}

// =================================================================================================
// Tabs + lookups
// =================================================================================================

Document* Workspace::ActiveDocument()
{
    if (m_activeTab < 0 || m_activeTab >= TabCount())
        return nullptr;
    return m_tabs[static_cast<size_t>(m_activeTab)].get();
}

void Workspace::SetActiveTab(int index)
{
    if (index < 0 || index >= TabCount() || index == m_activeTab)
        return;
    SaveActiveDocument();
    m_activeTab = index;
    SaveTabState();
}

void Workspace::RemoveTab(int index)
{
    m_tabs.erase(m_tabs.begin() + index);

    if (m_tabs.empty())
        m_activeTab = -1;
    else if (index < m_activeTab || m_activeTab >= TabCount())
        m_activeTab = std::max(0, m_activeTab - 1); // a neighbour becomes active
}

int Workspace::FindTabByUid(const std::string& uid) const
{
    for (int i = 0; i < TabCount(); ++i)
        if (m_tabs[static_cast<size_t>(i)]->Uid() == uid)
            return i;
    return -1;
}

Document* Workspace::FindOpenDocumentByUid(const std::string& uid)
{
    const int index = FindTabByUid(uid);
    return index >= 0 ? m_tabs[static_cast<size_t>(index)].get() : nullptr;
}

std::string Workspace::FindChartNameByUid(const std::string& uid) const
{
    if (!m_project)
        return {};
    for (const std::string& name : Project::ListCharts(m_project->Folder()))
        if (Document::ReadUid(m_project->ChartPath(name)) == uid)
            return name;
    return {};
}

std::string Workspace::FindBinNameByUid(const std::string& uid) const
{
    if (!m_project)
        return {};
    for (const std::string& name : m_project->ListBin())
        if (Document::ReadUid(m_project->BinFolder() / (name + FileConstants::kChartExtension)) == uid)
            return name;
    return {};
}

std::string Workspace::OpenDocument(const std::string& chartName, bool activate)
{
    auto doc = std::make_unique<Document>(chartName, m_project->ChartPath(chartName));
    std::string error;
    if (!doc->Load(error))
        return error;

    m_tabs.push_back(std::move(doc));
    if (activate || m_activeTab < 0)
        m_activeTab = TabCount() - 1;
    SaveTabState();
    return {};
}

void Workspace::SaveAll()
{
    if (!m_project)
        return;
    for (auto& doc : m_tabs)
        SaveDocument(*doc);
    SaveTabState();
}

std::string Workspace::RestoreProjectFolder()
{
    if (!m_project)
        return {};
    std::error_code ec;
    fs::create_directories(m_project->Folder(), ec);
    if (ec)
        return "Could not create the project folder again.";
    m_saveError = false;
    for (auto& doc : m_tabs)
        SaveDocument(*doc);
    SaveTabState();
    m_project->SaveProjectFile();
    Settings::SaveProject(m_project->Folder(), Settings::Current());
    return m_saveError ? std::string("Saving the project again failed.") : std::string{};
}

void Workspace::SaveDocument(Document& doc)
{
    if (!doc.Save())
        m_saveError = true;
}

void Workspace::SaveActiveDocument()
{
    if (Document* doc = ActiveDocument())
        SaveDocument(*doc);
}

std::vector<std::string> Workspace::ClosedCharts() const
{
    std::vector<std::string> closed;
    if (!m_project)
        return closed;

    for (const std::string& name : m_project->ChartOrder())
    {
        const bool isOpen = std::any_of(m_tabs.begin(), m_tabs.end(), [&](const auto& doc) {
            return NameRules::EqualsIgnoreCase(doc->Name(), name);
        });
        if (!isOpen)
            closed.push_back(name);
    }
    return closed;
}

std::vector<std::string> Workspace::BinCharts() const
{
    return m_project ? m_project->ListBin() : std::vector<std::string>{};
}

void Workspace::SaveTabState()
{
    if (!m_project)
        return;

    if (!m_singleChartMode)
    {
        std::vector<std::string> open;
        for (const auto& doc : m_tabs)
            open.push_back(doc->Name());
        const Document* active = ActiveDocument();
        m_project->SetTabState(std::move(open), active ? active->Name() : std::string{});
    }
    // chartOrder is always saved; open tabs only when the whole project is open.
    if (!m_project->SaveProjectFile())
        m_saveError = true;
}

// =================================================================================================
// Raw operations by uid (no history) — used by commands
// =================================================================================================

std::string Workspace::RawOpenChart(const std::string& uid, bool activate)
{
    if (!m_project)
        return "No project is open.";

    if (const int index = FindTabByUid(uid); index >= 0)
    {
        if (activate)
            SetActiveTab(index);
        return {};
    }

    const std::string name = FindChartNameByUid(uid);
    if (name.empty())
        return "That chart no longer exists.";
    return OpenDocument(name, activate);
}

bool Workspace::RawCloseChart(const std::string& uid)
{
    const int index = FindTabByUid(uid);
    if (index < 0)
        return false;
    SaveDocument(*m_tabs[static_cast<size_t>(index)]);
    RemoveTab(index);
    SaveTabState();
    return true;
}

std::string Workspace::RawMoveChartToBin(const std::string& uid)
{
    if (!m_project)
        return "No project is open.";

    std::string name;
    if (const int index = FindTabByUid(uid); index >= 0)
    {
        Document& doc = *m_tabs[static_cast<size_t>(index)];
        name = doc.Name();
        SaveDocument(doc);
        RemoveTab(index);
    }
    else
    {
        name = FindChartNameByUid(uid);
    }
    if (name.empty())
        return "That chart no longer exists.";

    std::string error = m_project->MoveChartToBin(name);
    SaveTabState();
    return error;
}

std::string Workspace::RawRestoreChart(const std::string& uid, bool activate)
{
    if (!m_project)
        return "No project is open.";

    const std::string binName = FindBinNameByUid(uid);
    if (binName.empty())
        return "That chart is no longer in the Bin.";

    std::string restoredName;
    if (std::string error = m_project->RestoreFromBin(binName, restoredName); !error.empty())
        return error;
    return OpenDocument(restoredName, activate);
}

// =================================================================================================
// User actions (recorded)
// =================================================================================================

void Workspace::CloseTab(int index)
{
    if (index < 0 || index >= TabCount())
        return;
    const std::string uid = m_tabs[static_cast<size_t>(index)]->Uid();
    if (RawCloseChart(uid))
        PushDone(std::make_unique<TabOpenCommand>(uid, /*closeOnApply*/ true));
}

std::string Workspace::AddNewChart()
{
    if (!m_project)
        return "No project is open.";

    const std::string name = m_project->NextChartName();
    auto doc = std::make_unique<Document>(name, m_project->ChartPath(name));
    if (!doc->Save())
    {
        m_saveError = true;
        return "Could not create the chart file.";
    }

    const std::string uid = doc->Uid();
    m_project->AddChartToOrder(name);
    m_tabs.push_back(std::move(doc));
    m_activeTab = TabCount() - 1;
    SaveTabState();

    // Undo moves it to the Bin; redo brings it back.
    PushDone(std::make_unique<BinMoveCommand>(uid, /*toBinOnApply*/ false));
    return {};
}

std::string Workspace::SaveChartCopy()
{
    Document* source = ActiveDocument();
    if (!m_project || !source)
        return "No chart is open.";
    SaveDocument(*source);

    namespace fs = std::filesystem;
    std::string name = source->Name() + " copy";
    std::error_code ec;
    for (int n = 2; fs::exists(m_project->ChartPath(name), ec); ++n)
        name = source->Name() + " copy " + std::to_string(n);
    if (const std::string invalid = NameRules::Validate(name); !invalid.empty())
        return invalid;

    const fs::path target = m_project->ChartPath(name);
    fs::copy_file(source->FilePath(), target, ec);
    if (ec || !Document::AssignNewUid(target))
    {
        fs::remove(target, ec);
        return "Could not copy the chart.";
    }
    m_project->AddChartToOrder(name);
    if (std::string error = OpenDocument(name, /*activate*/ true); !error.empty())
        return error;
    PushDone(std::make_unique<BinMoveCommand>(ActiveDocument()->Uid(), /*toBinOnApply*/ false));
    return {};
}

std::string Workspace::OpenClosedChart(const std::string& chartName)
{
    if (!m_project)
        return "No project is open.";
    if (std::string error = OpenDocument(chartName, true); !error.empty())
        return error;
    PushDone(std::make_unique<TabOpenCommand>(ActiveDocument()->Uid(), /*closeOnApply*/ false));
    return {};
}

std::string Workspace::RawRenameChart(const std::string& uid, const std::string& newName)
{
    if (!m_project)
        return "No project is open.";
    Document* doc = FindOpenDocumentByUid(uid);
    const std::string oldName = doc ? doc->Name() : FindChartNameByUid(uid);
    if (oldName.empty())
        return "That chart no longer exists.";
    if (doc)
        SaveDocument(*doc); // nothing unsaved is left behind under the old name

    if (std::string error = m_project->RenameChart(oldName, newName); !error.empty())
        return error;
    if (doc)
    {
        const std::string trimmed = NameRules::Trim(newName);
        doc->SetNameAndPath(trimmed, m_project->ChartPath(trimmed));
        SaveDocument(*doc); // the file keeps its name inside too
    }
    SaveTabState();
    return {};
}

std::string Workspace::RenameChart(int tabIndex, const std::string& newName)
{
    if (!m_project || tabIndex < 0 || tabIndex >= TabCount())
        return "Nothing to rename.";
    const Document& doc = *m_tabs[static_cast<size_t>(tabIndex)];
    const std::string before = doc.Name();
    const std::string after = NameRules::Trim(newName);
    if (after == before)
        return {};
    const std::string uid = doc.Uid();
    if (std::string error = RawRenameChart(uid, after); !error.empty())
        return error;
    PushDone(std::make_unique<RenameChartCommand>(uid, before, after));
    return {};
}

std::string Workspace::DeleteChart(int tabIndex)
{
    if (!m_project || tabIndex < 0 || tabIndex >= TabCount())
        return "Nothing to delete.";

    const std::string uid = m_tabs[static_cast<size_t>(tabIndex)]->Uid();
    std::string error = RawMoveChartToBin(uid);
    if (error.empty())
        PushDone(std::make_unique<BinMoveCommand>(uid, /*toBinOnApply*/ true));
    return error;
}

std::string Workspace::RestoreFromBin(const std::vector<std::string>& binNames)
{
    if (!m_project)
        return "No project is open.";

    std::string errors;
    std::vector<std::unique_ptr<Command>> parts;
    for (const std::string& binName : binNames)
    {
        const std::string uid =
            Document::ReadUid(m_project->BinFolder() / (binName + FileConstants::kChartExtension));
        std::string restoredName;
        std::string error = m_project->RestoreFromBin(binName, restoredName);
        if (error.empty())
            error = OpenDocument(restoredName, /*activate*/ false);
        if (error.empty() && !uid.empty())
            parts.push_back(std::make_unique<BinMoveCommand>(uid, /*toBinOnApply*/ false));
        if (!error.empty())
            errors += (errors.empty() ? "" : "\n") + error;
    }
    if (!parts.empty())
        PushDone(std::make_unique<CompositeCommand>(std::move(parts)));
    return errors;
}

std::string Workspace::DeleteFromBin(const std::vector<std::string>& binNames)
{
    // Permanent: not recorded. History steps that need these charts will be dropped when reached.
    return m_project ? m_project->DeleteFromBin(binNames) : std::string{};
}

// =================================================================================================
// Undo / redo
// =================================================================================================

void Workspace::PushDone(std::unique_ptr<Command> command)
{
    m_undo.push_back(std::move(command));
    m_redo.clear();
}

bool Workspace::Execute(std::unique_ptr<Command> command)
{
    if (!PrepareChart(*command) || !command->Apply(*this))
        return false;
    if (const std::string uid = command->ChartUid(); !uid.empty())
        if (Document* doc = FindOpenDocumentByUid(uid))
            SaveDocument(*doc);
    PushDone(std::move(command));
    return true;
}

bool Workspace::PrepareChart(const Command& command)
{
    const std::string uid = command.ChartUid();
    if (uid.empty())
        return true;
    return RawOpenChart(uid, /*activate*/ true).empty();
}

std::vector<std::string> Workspace::OpenChartNames() const
{
    // Charts that must keep their uid: open tabs + every chart the project already knows.
    std::vector<std::string> names;
    for (const auto& doc : m_tabs)
        names.push_back(doc->Name());
    if (m_project)
        for (const std::string& name : m_project->ChartOrder())
            names.push_back(name);
    return names;
}

void Workspace::Undo()
{
    if (m_project) // a chart may have been copied by hand while the app runs
        m_project->FixDuplicateUids(OpenChartNames());

    // Steps that can no longer be undone (chart permanently deleted) are dropped; try the next one.
    while (!m_undo.empty())
    {
        std::unique_ptr<Command> command = std::move(m_undo.back());
        m_undo.pop_back();

        if (PrepareChart(*command) && command->Revert(*this))
        {
            if (const std::string uid = command->ChartUid(); !uid.empty())
                if (Document* doc = FindOpenDocumentByUid(uid))
                    SaveDocument(*doc);
            m_redo.push_back(std::move(command));
            return;
        }
    }
}

void Workspace::Redo()
{
    if (m_project)
        m_project->FixDuplicateUids(OpenChartNames());

    while (!m_redo.empty())
    {
        std::unique_ptr<Command> command = std::move(m_redo.back());
        m_redo.pop_back();

        if (PrepareChart(*command) && command->Apply(*this))
        {
            if (const std::string uid = command->ChartUid(); !uid.empty())
                if (Document* doc = FindOpenDocumentByUid(uid))
                    SaveDocument(*doc);
            m_undo.push_back(std::move(command));
            return;
        }
    }
}

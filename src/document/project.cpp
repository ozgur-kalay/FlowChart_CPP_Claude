#include "document/project.hpp"

#include "constants/file_constants.hpp"
#include "document/project_list.hpp"
#include "settings.hpp"
#include "platform/shell.hpp"
#include "document/document.hpp"
#include "document/name_rules.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <fstream>

namespace fs = std::filesystem;
using nlohmann::json;

namespace
{
    bool ContainsName(const std::vector<std::string>& list, const std::string& name)
    {
        return std::any_of(list.begin(), list.end(),
                           [&](const std::string& n) { return NameRules::EqualsIgnoreCase(n, name); });
    }

    std::vector<std::string> ReadStringArray(const json& root, const char* key)
    {
        std::vector<std::string> result;
        const auto it = root.find(key);
        if (it != root.end() && it->is_array())
            for (const json& v : *it)
                if (v.is_string())
                    result.push_back(v.get<std::string>());
        return result;
    }
}

std::vector<std::string> Project::ListCharts(const fs::path& folder)
{
    std::vector<std::string> names;
    std::error_code ec;
    for (const fs::directory_entry& entry : fs::directory_iterator(folder, ec))
    {
        if (!entry.is_regular_file(ec))
            continue;
        const fs::path& p = entry.path();
        if (p.extension() != FileConstants::kChartExtension)
            continue;
        if (NameRules::EqualsIgnoreCase(p.filename().string(), FileConstants::kProjectFileName) ||
            NameRules::EqualsIgnoreCase(p.filename().string(), FileConstants::kProjectSettingsFileName))
            continue; // project.json / settings.json are not charts
        names.push_back(p.stem().string());
    }
    std::sort(names.begin(), names.end());
    return names;
}

std::string Project::RenameProject(const fs::path& folder, const std::string& rawNewName, fs::path& outNewFolder)
{
    outNewFolder = folder;
    const std::string oldName = ProjectList::ToUtf8(folder.filename());
    const std::string newName = NameRules::Trim(rawNewName);
    if (std::string error = NameRules::Validate(newName); !error.empty())
        return error;
    if (newName == oldName)
        return {};
    const fs::path parent = folder.parent_path();
    const fs::path target = parent / ProjectList::FromUtf8(newName);
    const bool caseOnly = NameRules::EqualsIgnoreCase(newName, oldName);
    std::error_code ec;
    if (!caseOnly && fs::exists(target, ec))
        return "There's already a folder with that name there.";
    if (caseOnly) // Windows: a case-only rename needs a step in between
    {
        const fs::path temp = parent / ProjectList::FromUtf8(oldName + ".renaming");
        fs::rename(folder, temp, ec);
        if (!ec)
            fs::rename(temp, target, ec);
    }
    else
        fs::rename(folder, target, ec);
    if (ec)
        return "Could not rename the project folder (is a file in it open?).";

    Project project;
    if (Load(target, project).empty())
    {
        project.m_name = newName;
        project.SaveProjectFile();
    }
    ProjectList::Replace(folder, target); // the list and "last project" follow
    outNewFolder = target;
    return {};
}

std::string Project::DeleteProject(const fs::path& folder)
{
    std::error_code ec;
    if (folder.empty() || !fs::is_directory(folder, ec))
        return "Project folder not found.";
    if (!SystemShell::MoveToRecycleBin(folder))
        return "Could not move the project to the Recycle Bin (is a file in it open?).";
    ProjectList::Remove(folder); // also forgets it as the last project
    return {};
}

std::string Project::Create(const fs::path& location, const std::string& rawName, Project& outProject)
{
    const std::string name = NameRules::Trim(rawName);
    if (std::string error = NameRules::Validate(name); !error.empty())
        return error;
    if (location.empty())
        return "Choose a location for the project.";

    const fs::path folder = ProjectList::Normal(location / ProjectList::FromUtf8(name));
    std::error_code ec;
    if (fs::exists(folder, ec)) // case-insensitive on Windows
        return "There's already a folder with that name there.";
    fs::create_directories(location, ec);
    if (!fs::create_directory(folder, ec))
        return "Could not create the project folder there.";

    Project project;
    project.m_name = name;
    project.m_folder = folder;

    const std::string firstChart = project.NextChartName();
    Document chart(firstChart, project.ChartPath(firstChart));
    if (!chart.Save())
        return "Could not create the first chart file.";

    project.m_chartOrder = { firstChart };
    project.m_openTabs = { firstChart };
    project.m_activeTab = firstChart;
    if (!project.SaveProjectFile())
        return "Could not write project.json.";

    ProjectList::Add(folder);
    outProject = std::move(project);
    return {};
}

std::string Project::Load(const fs::path& folder, Project& outProject)
{
    std::error_code ec;
    if (!fs::is_directory(folder, ec))
        return "Project folder not found.";

    Project project;
    project.m_folder = folder;
    project.m_name = folder.filename().string();

    // project.json is optional: if missing or broken, the folder contents are still used.
    json root = json::object();
    if (std::ifstream file(folder / FileConstants::kProjectFileName); file)
    {
        json parsed = json::parse(file, nullptr, false);
        if (!parsed.is_discarded() && parsed.is_object())
            root = std::move(parsed);
    }
    if (root.contains("name") && root["name"].is_string())
        project.m_name = root["name"].get<std::string>();

    // Hand-copied charts: the chart the project already knew keeps its uid, the copy gets a new one.
    project.FixDuplicateUids(ReadStringArray(root, "chartOrder"));

    // Folder decides which charts exist.
    const std::vector<std::string> onDisk = ListCharts(folder);

    // Keep saved order for charts that still exist, then append new ones (alphabetical).
    for (const std::string& n : ReadStringArray(root, "chartOrder"))
        if (ContainsName(onDisk, n) && !ContainsName(project.m_chartOrder, n))
            project.m_chartOrder.push_back(n);
    for (const std::string& n : onDisk)
        if (!ContainsName(project.m_chartOrder, n))
            project.m_chartOrder.push_back(n);

    for (const std::string& n : ReadStringArray(root, "openTabs"))
        if (ContainsName(onDisk, n) && !ContainsName(project.m_openTabs, n))
            project.m_openTabs.push_back(n);

    if (root.contains("activeTab") && root["activeTab"].is_string())
    {
        const std::string active = root["activeTab"].get<std::string>();
        if (ContainsName(project.m_openTabs, active))
            project.m_activeTab = active;
    }

    // Nothing open but charts exist: open the first one.
    if (project.m_openTabs.empty() && !project.m_chartOrder.empty())
        project.m_openTabs.push_back(project.m_chartOrder.front());
    if (project.m_activeTab.empty() && !project.m_openTabs.empty())
        project.m_activeTab = project.m_openTabs.front();

    project.SaveProjectFile(); // bring project.json in line with the folder
    outProject = std::move(project);
    return {};
}

bool Project::SaveProjectFile() const
{
    json root;
    root["formatVersion"] = FileConstants::kFormatVersion;
    root["name"] = m_name;
    root["chartOrder"] = m_chartOrder;
    root["openTabs"] = m_openTabs;
    root["activeTab"] = m_activeTab;

    std::ofstream file(m_folder / FileConstants::kProjectFileName, std::ios::trunc);
    if (file)
        file << root.dump(FileConstants::kJsonIndent) << '\n';
    return file.good();
}

fs::path Project::ChartPath(const std::string& chartName) const
{
    return m_folder / (chartName + FileConstants::kChartExtension);
}

void Project::SetTabState(std::vector<std::string> openTabs, std::string activeTab)
{
    m_openTabs = std::move(openTabs);
    m_activeTab = std::move(activeTab);
}

std::string Project::NextChartName() const
{
    const std::vector<std::string> onDisk = ListCharts(m_folder);
    for (int n = 1;; ++n)
    {
        std::string candidate = std::string(FileConstants::kDefaultChartBaseName) + " " + std::to_string(n);
        if (!ContainsName(onDisk, candidate) && !ContainsName(m_chartOrder, candidate))
            return candidate;
    }
}

int Project::FixDuplicateUids(const std::vector<std::string>& keepNames) const
{
    struct ChartFile
    {
        fs::path path;
        std::string uid;
        bool keep;                       // open in a tab: must keep its uid
        fs::file_time_type written;
    };

    std::vector<ChartFile> files;
    std::error_code ec;
    for (const std::string& name : ListCharts(m_folder))
    {
        const fs::path path = ChartPath(name);
        files.push_back({ path, Document::ReadUid(path), ContainsName(keepNames, name), fs::last_write_time(path, ec) });
    }
    for (const std::string& name : ListBin())
    {
        const fs::path path = BinFolder() / (name + FileConstants::kChartExtension);
        files.push_back({ path, Document::ReadUid(path), false, fs::last_write_time(path, ec) });
    }

    int fixed = 0;
    for (size_t i = 0; i < files.size(); ++i)
    {
        if (files[i].uid.empty())
            continue; // no uid yet: one is added when the chart is loaded

        // All files sharing this uid.
        std::vector<size_t> group;
        for (size_t j = i; j < files.size(); ++j)
            if (files[j].uid == files[i].uid)
                group.push_back(j);
        if (group.size() < 2)
            continue;

        // Winner: a kept (open) chart, otherwise the oldest file.
        size_t winner = group.front();
        for (size_t g : group)
        {
            const ChartFile& f = files[g];
            const ChartFile& w = files[winner];
            if ((f.keep && !w.keep) || (f.keep == w.keep && f.written < w.written))
                winner = g;
        }

        for (size_t g : group)
        {
            if (g == winner)
                continue;
            if (Document::AssignNewUid(files[g].path))
                ++fixed;
            files[g].uid.clear(); // handled
        }
    }
    return fixed;
}

void Project::RemoveChartFromOrder(const std::string& chartName)
{
    m_chartOrder.erase(std::remove_if(m_chartOrder.begin(), m_chartOrder.end(),
                                      [&](const std::string& n) { return NameRules::EqualsIgnoreCase(n, chartName); }),
                       m_chartOrder.end());
}

std::string Project::RenameChart(const std::string& oldName, const std::string& rawNewName)
{
    const std::string newName = NameRules::Trim(rawNewName);
    if (std::string error = NameRules::Validate(newName); !error.empty())
        return error;
    if (newName == oldName)
        return {};
    const fs::path asFile = newName + FileConstants::kChartExtension;
    if (NameRules::EqualsIgnoreCase(asFile.string(), FileConstants::kProjectFileName) ||
        NameRules::EqualsIgnoreCase(asFile.string(), FileConstants::kProjectSettingsFileName))
        return "That name is used by the project's own files.";
    const bool caseOnly = NameRules::EqualsIgnoreCase(newName, oldName);
    if (!caseOnly && ContainsName(ListCharts(m_folder), newName))
        return "A chart with that name already exists.";

    std::error_code ec;
    if (caseOnly)
    {
        const fs::path temp = m_folder / (oldName + ".renaming");
        fs::rename(ChartPath(oldName), temp, ec);
        if (!ec)
            fs::rename(temp, ChartPath(newName), ec);
    }
    else
        fs::rename(ChartPath(oldName), ChartPath(newName), ec);
    if (ec)
        return "Could not rename the chart file.";

    const auto swap = [&](std::string& n) {
        if (NameRules::EqualsIgnoreCase(n, oldName))
            n = newName;
    };
    for (std::string& n : m_chartOrder)
        swap(n);
    for (std::string& n : m_openTabs)
        swap(n);
    swap(m_activeTab);
    if (!SaveProjectFile())
        return "Could not write project.json.";
    return {};
}

std::string Project::DeleteChart(const std::string& chartName)
{
    m_openTabs.erase(std::remove_if(m_openTabs.begin(), m_openTabs.end(),
                                    [&](const std::string& n) { return NameRules::EqualsIgnoreCase(n, chartName); }),
                     m_openTabs.end());
    if (NameRules::EqualsIgnoreCase(m_activeTab, chartName))
        m_activeTab = m_openTabs.empty() ? std::string{} : m_openTabs.front();
    return MoveChartToBin(chartName); // also saves project.json
}

fs::path Project::BinFolder() const
{
    return m_folder / FileConstants::kBinFolderName;
}

std::vector<std::string> Project::ListBin() const
{
    return ListCharts(BinFolder());
}

std::string Project::MoveChartToBin(const std::string& chartName)
{
    std::error_code ec;
    fs::create_directories(BinFolder(), ec);
    if (ec)
        return "Could not create the Bin folder.";

    const std::vector<std::string> inBin = ListBin();
    std::string target = chartName;
    for (int n = 2; ContainsName(inBin, target); ++n)
        target = chartName + " (" + std::to_string(n) + ")";

    fs::rename(ChartPath(chartName), BinFolder() / (target + FileConstants::kChartExtension), ec);
    if (ec)
        return "Could not move the chart to the Bin.";

    RemoveChartFromOrder(chartName);
    if (!SaveProjectFile())
        return "Could not write project.json.";
    return {};
}

std::string Project::RestoreFromBin(const std::string& binName, std::string& outRestoredName)
{
    const std::vector<std::string> existing = ListCharts(m_folder);
    std::string target = binName;
    if (ContainsName(existing, target))
    {
        target = binName + FileConstants::kRestoredSuffix;
        for (int n = 2; ContainsName(existing, target); ++n)
            target = binName + " (Restored " + std::to_string(n) + ")";
    }

    std::error_code ec;
    fs::rename(BinFolder() / (binName + FileConstants::kChartExtension), ChartPath(target), ec);
    if (ec)
        return "Could not restore " + binName + ".";

    AddChartToOrder(target);
    SaveProjectFile();
    outRestoredName = target;
    return {};
}

std::string Project::DeleteFromBin(const std::vector<std::string>& binNames)
{
    std::string errors;
    for (const std::string& name : binNames)
    {
        std::error_code ec;
        fs::remove(BinFolder() / (name + FileConstants::kChartExtension), ec); // direct delete, NOT the Recycle Bin
        if (ec)
            errors += (errors.empty() ? "" : "\n") + ("Could not delete " + name + ".");
    }

    if (ListBin().empty())
    {
        std::error_code ec;
        fs::remove_all(BinFolder(), ec); // tidy up the empty folder
    }
    return errors;
}

void Project::AddChartToOrder(const std::string& chartName)
{
    if (!ContainsName(m_chartOrder, chartName))
        m_chartOrder.push_back(chartName);
}

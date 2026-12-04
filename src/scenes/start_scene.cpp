#include "scenes/start_scene.hpp"

#include "constants/colour_constants.hpp"
#include "constants/file_constants.hpp"
#include "constants/text_constants.hpp"
#include "constants/ui_constants.hpp"
#include "constants/window_constants.hpp"
#include "document/name_rules.hpp"
#include "document/project.hpp"
#include "document/project_export.hpp"
#include "document/project_list.hpp"
#include "document/workspace.hpp"
#include "platform/shell.hpp"
#include "raylib_convert.hpp"
#include "scenes/scene_manager.hpp"
#include "settings.hpp"
#include "text/font_cache.hpp"

#include <raylib.h>

#include <algorithm>
#include <cmath>
#include <cctype>
#include <chrono>
#include <filesystem>

using namespace UiConstants;
namespace fs = std::filesystem;
namespace cc = ColourConstants;

namespace
{
    enum ProjectMenu { kPmOpen, kPmRename, kPmExplorer, kPmExport, kPmSeparator, kPmRemove, kPmDelete };
    enum MissingMenu { kMmLocate, kMmRemove };
    enum ChartMenu { kCmOpen, kCmRename, kCmDelete };

    // ---- text ----
    void Text(const std::string& s, int x, int y, int size, Color c, FontFace face = FontFace::Regular)
    {
        FontCache::GetInstance().DrawLine(s, { x, y }, size, c, face);
    }

    int TextW(const std::string& s, int size, FontFace face = FontFace::Regular)
    {
        return FontCache::GetInstance().MeasureWidth(s, size, face);
    }

    // Cut with "..." to fit `width`.
    std::string Fit(const std::string& s, int size, int width, FontFace face = FontFace::Regular)
    {
        if (TextW(s, size, face) <= width)
            return s;
        std::string cut = s;
        while (!cut.empty() && TextW(cut + "...", size, face) > width)
            cut.pop_back();
        return cut + "...";
    }

    // ---- times ----
    std::time_t FileTime(const fs::path& p)
    {
        std::error_code ec;
        const fs::file_time_type ft = fs::last_write_time(p, ec);
        if (ec)
            return 0;
        using namespace std::chrono;
        const auto sys = time_point_cast<system_clock::duration>(ft - fs::file_time_type::clock::now() +
                                                                 system_clock::now());
        return system_clock::to_time_t(sys);
    }

    // "Today 08:41", "Yesterday", "24 Nov", "24 Nov 2025".
    std::string When(std::time_t t)
    {
        if (t == 0)
            return {};
        const std::time_t now = std::time(nullptr);
        const std::time_t dayBefore = now - 24 * 60 * 60;
        const std::tm a = *std::localtime(&t);
        const std::tm n = *std::localtime(&now);
        const std::tm y = *std::localtime(&dayBefore);
        char buf[32] = {};
        if (a.tm_year == n.tm_year && a.tm_yday == n.tm_yday)
            std::strftime(buf, sizeof buf, "Today %H:%M", &a);
        else if (a.tm_year == y.tm_year && a.tm_yday == y.tm_yday)
            return "Yesterday";
        else
        {
            std::strftime(buf, sizeof buf, a.tm_year == n.tm_year ? "%d %b" : "%d %b %Y", &a);
            if (buf[0] == '0')
                return buf + 1;
        }
        return buf;
    }

    std::string Lower(std::string s)
    {
        for (char& c : s)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    // ---- drawing ----
    void Fill(const Recti& r, Color c) { DrawRectangle(r.x, r.y, r.width, r.height, c); }

    // primary = accent fill; otherwise a quiet button (outline on hover). `ghost`: no outline at rest.
    void Button(const Recti& r, const std::string& label, bool primary, bool ghost = false)
    {
        const bool hot = r.Contains(MouseScreenPosition());
        if (primary)
            DrawRectangleRounded(ToRectangle(r), 0.18f, 6, cc::kMenuAccentText);
        else if (hot)
            DrawRectangleRounded(ToRectangle(r), 0.18f, 6, cc::kMenuSeparator);
        else if (!ghost) // outline: border colour, then the inside (the sidebar's colour) 1 px in
        {
            DrawRectangleRounded(ToRectangle(r), 0.18f, 6, cc::kMenuBorder);
            DrawRectangleRounded(ToRectangle(Recti{ r.x + 1, r.y + 1, r.width - 2, r.height - 2 }), 0.18f, 6,
                                 cc::kMenuBarBackground);
        }
        const int ty = r.y + (r.height - kStartTextSize) / 2 - 1;
        if (ghost)
            Text(label, r.x + 10, ty, kStartTextSize, cc::kMenuText);
        else
            Text(label, r.x + (r.width - TextW(label, kStartTextSize)) / 2, ty, kStartTextSize,
                 primary ? cc::kMenuBackground : cc::kMenuText);
    }

    void FolderIcon(int x, int y, int s, Color c)
    {
        const int tabW = s * 2 / 5, tabH = std::max(2, s / 6);
        const int bodyY = y + s / 5 + tabH;
        DrawRectangle(x, y + s / 5, tabW, tabH + 1, c);
        DrawRectangleLines(x, bodyY, s, s - (bodyY - y) - s / 8, c);
        DrawRectangle(x, bodyY, s, 2, c);
    }

    void ChartIcon(int x, int y, int s, Color c)
    {
        const int b = std::max(4, s * 2 / 5);
        DrawRectangleLines(x, y, b, b, c);
        DrawRectangleLines(x + s - b, y + s - b, b, b, c);
        DrawLine(x + b / 2, y + b, x + b / 2, y + s - b / 2, c);
        DrawLine(x + b / 2, y + s - b / 2, x + s - b, y + s - b / 2, c);
    }

    void Logo(int x, int y, int s, Color c)
    {
        const int w = s / 2, h = s / 3;
        DrawRectangleRounded(ToRectangle(Recti{ x + (s - w) / 2, y, w, h }), 0.3f, 4, c);
        DrawRectangleRounded(ToRectangle(Recti{ x, y + s - h, w - 2, h }), 0.3f, 4, c);
        DrawRectangleRounded(ToRectangle(Recti{ x + s - w + 2, y + s - h, w - 2, h }), 0.3f, 4, c);
        const int mid = x + s / 2, top = y + h, bar = y + s / 2;
        DrawLine(mid, top, mid, bar, c);
        DrawLine(x + (w - 2) / 2, bar, x + s - (w - 2) / 2, bar, c);
        DrawLine(x + (w - 2) / 2, bar, x + (w - 2) / 2, y + s - h, c);
        DrawLine(x + s - (w - 2) / 2, bar, x + s - (w - 2) / 2, y + s - h, c);
    }

    // Start-screen edits rewrite project.json; "Last opened" must not change for them.
    class KeepOpenedTime
    {
    public:
        explicit KeepOpenedTime(fs::path projectFile) : m_file(std::move(projectFile))
        {
            m_time = fs::last_write_time(m_file, m_ec);
        }
        void MoveTo(fs::path projectFile) { m_file = std::move(projectFile); }
        ~KeepOpenedTime()
        {
            if (!m_ec)
            {
                std::error_code ec;
                fs::last_write_time(m_file, m_time, ec);
            }
        }
        KeepOpenedTime(const KeepOpenedTime&) = delete;
        KeepOpenedTime& operator=(const KeepOpenedTime&) = delete;

    private:
        fs::path m_file;
        fs::file_time_type m_time{};
        std::error_code m_ec;
    };

    std::string KeyOf(const fs::path& folder) { return ProjectList::ToUtf8(ProjectList::Normal(folder)); }

    bool LeftPressed() { return IsMouseButtonPressed(MOUSE_BUTTON_LEFT); }
    bool RightPressed() { return IsMouseButtonPressed(MOUSE_BUTTON_RIGHT); }
}

// ------------------------------------------------------------------------------------------------
// Data
// ------------------------------------------------------------------------------------------------

StartScene::StartScene()
{
    RefreshProjects();
    // The last opened project comes first (it was written last); prefer the remembered one if it is listed.
    const std::string last = KeyOf(ProjectList::LastProject());
    const ProjectRow* row = ProjectList::LastProject().empty() ? nullptr : FindRow(last);
    m_selectedProject = row ? row->key : (m_projects.empty() ? std::string{} : m_projects.front().key);
    RefreshCharts();
}

void StartScene::RefreshProjects()
{
    m_projects.clear();
    std::error_code ec;
    for (const fs::path& folder : ProjectList::Projects())
    {
        ProjectRow row;
        row.folder = folder;
        row.key = KeyOf(folder);
        row.name = ProjectList::ToUtf8(folder.filename());
        row.missing = !fs::is_directory(folder, ec);
        if (!row.missing)
        {
            row.charts = static_cast<int>(Project::ListCharts(folder).size());
            row.opened = FileTime(folder / FileConstants::kProjectFileName);
            if (row.opened == 0)
                row.opened = FileTime(folder);
        }
        m_projects.push_back(std::move(row));
    }
    // Last opened first; missing ones at the end (by name).
    std::stable_sort(m_projects.begin(), m_projects.end(), [](const ProjectRow& a, const ProjectRow& b) {
        if (a.missing != b.missing)
            return !a.missing;
        if (a.missing)
            return Lower(a.name) < Lower(b.name);
        return a.opened > b.opened;
    });
    KeepSelectionVisible();
}

void StartScene::RefreshCharts()
{
    m_charts.clear();
    m_chartScroll = 0;
    const ProjectRow* row = FindRow(m_selectedProject);
    if (!row || row->missing)
        return;
    for (const std::string& name : Project::ListCharts(row->folder))
        m_charts.push_back({ name, FileTime(row->folder / (name + FileConstants::kChartExtension)) });
    if (std::none_of(m_charts.begin(), m_charts.end(), [&](const ChartRow& c) { return c.name == m_selectedChart; }))
        m_selectedChart.clear();
}

const StartScene::ProjectRow* StartScene::FindRow(const std::string& key) const
{
    for (const ProjectRow& row : m_projects)
        if (row.key == key)
            return &row;
    return nullptr;
}

std::vector<int> StartScene::VisibleProjects() const
{
    const std::string filter = Lower(NameRules::Trim(m_search.Text()));
    std::vector<int> rows;
    for (int i = 0; i < static_cast<int>(m_projects.size()); ++i)
        if (filter.empty() || Lower(m_projects[static_cast<size_t>(i)].name).find(filter) != std::string::npos)
            rows.push_back(i);
    return rows;
}

std::vector<std::string> StartScene::VisibleProjectKeys() const
{
    std::vector<std::string> keys;
    for (int i : VisibleProjects())
        keys.push_back(m_projects[static_cast<size_t>(i)].key);
    return keys;
}

std::vector<std::string> StartScene::VisibleProjectNames() const
{
    std::vector<std::string> names;
    for (int i : VisibleProjects())
        names.push_back(m_projects[static_cast<size_t>(i)].name);
    return names;
}

std::string StartScene::SelectedProjectName() const
{
    const ProjectRow* row = FindRow(m_selectedProject);
    return row ? row->name : std::string{};
}

std::vector<std::string> StartScene::ChartNames() const
{
    std::vector<std::string> names;
    for (const ChartRow& c : m_charts)
        names.push_back(c.name);
    return names;
}

// The selection stays on a project the list shows (search filter, deleted, renamed).
void StartScene::KeepSelectionVisible()
{
    const std::vector<std::string> keys = VisibleProjectKeys();
    if (std::find(keys.begin(), keys.end(), m_selectedProject) != keys.end())
        return;
    const std::string before = m_selectedProject;
    m_selectedProject = keys.empty() ? std::string{} : keys.front();
    if (m_selectedProject != before)
        RefreshCharts();
}

void StartScene::SelectProject(const std::string& key)
{
    if (key == m_selectedProject)
        return;
    m_selectedProject = key;
    m_selectedChart.clear();
    RefreshCharts();
}

void StartScene::SetMessage(std::string text, bool error)
{
    m_message = std::move(text);
    m_messageIsError = error;
}

// Cut from the start so the folder's own name stays visible: "...\Documents\FlowChart Projects\Plan".
std::string StartScene::ShortPath(const fs::path& folder, int size, int width) const
{
    const std::string full = ProjectList::ToUtf8(fs::path(folder).make_preferred());
    if (TextW(full, size) <= width)
        return full;
    std::string shown = full;
    while (shown.size() > 1 && TextW("..." + shown, size) > width)
    {
        shown.erase(0, 1);
        while (!shown.empty() && (static_cast<unsigned char>(shown[0]) & 0xC0) == 0x80) // UTF-8 continuation
            shown.erase(0, 1);
    }
    return "..." + shown;
}

// ------------------------------------------------------------------------------------------------
// Layout
// ------------------------------------------------------------------------------------------------

StartScene::Layout StartScene::ComputeLayout() const
{
    Layout l;
    const int w = GetScreenWidth(), h = GetScreenHeight();
    const int chartsW = std::min(kStartChartsWidth, std::max(0, (w - kStartSidebarWidth) / 2));
    l.sidebar = { 0, 0, kStartSidebarWidth, h };
    l.charts = { w - chartsW, 0, chartsW, h };
    l.main = { kStartSidebarWidth, 0, std::max(0, w - kStartSidebarWidth - chartsW), h };

    // Sidebar
    const int sw = kStartSidebarWidth - 2 * kStartPad;
    int y = kStartHeaderH + 4;
    l.newButton = { kStartPad, y, sw, kStartButtonH };
    y += kStartButtonH + 8;
    l.importButton = { kStartPad, y, sw, kStartButtonH };
    y += kStartButtonH + 8;
    l.scanButton = { kStartPad, y, sw, kStartButtonH };
    l.settingsFooter = { 0, h - kStartFolderFooterH, kStartSidebarWidth - 1, kStartFolderFooterH };

    // Your projects
    l.search = { l.main.Right() - kStartPad - kStartSearchWidth, (kStartHeaderH - kStartInputH) / 2, kStartSearchWidth,
                 kStartInputH };
    const int listTop = kStartHeaderH + kStartColumnHeadH;
    const int messageH = kStartMetaSize + 2 * kStartPad;
    l.projectList = { l.main.x, listTop, l.main.width, std::max(0, h - listTop - messageH) };

    // Charts
    const int openW = 80;
    l.openButton = { l.charts.Right() - kStartPad - openW, (kStartHeaderH - kStartButtonH) / 2, openW, kStartButtonH };
    l.chartList = { l.charts.x, listTop, l.charts.width, std::max(0, h - listTop - messageH) };

    // New project dialog (centred)
    if (m_newOpen)
    {
        const int dw = std::min(kNewDialogWidth, w - 40);
        const int pad = kStartPad + 4;
        const int rowGap = 12;
        const int dh = pad + kStartHeadingSize + 18 + 2 * (kStartInputH + rowGap) + kStartMetaSize + 10 +
                       kStartMetaSize + 14 + kStartButtonH + pad;
        l.dialog = { (w - dw) / 2, std::max(10, (h - dh) / 2), dw, dh };
        const int x = l.dialog.x + pad, right = l.dialog.Right() - pad;
        int dy = l.dialog.y + pad + kStartHeadingSize + 18;
        l.nameInput = { x + kNewDialogLabelW, dy, right - x - kNewDialogLabelW, kStartInputH };
        dy += kStartInputH + rowGap;
        const int browseW = TextW("Browse...", kStartTextSize) + 28;
        l.browseButton = { right - browseW, dy - 2, browseW, kStartInputH + 4 };
        l.locationBox = { x + kNewDialogLabelW, dy, l.browseButton.x - 8 - x - kNewDialogLabelW, kStartInputH };
        dy += kStartInputH + rowGap;
        l.createsY = dy;
        dy += kStartMetaSize + 10;
        l.errorY = dy;
        const int bw = 100;
        l.createButton = { right - bw, l.dialog.Bottom() - pad - kStartButtonH, bw, kStartButtonH };
        l.cancelButton = { l.createButton.x - 8 - bw, l.createButton.y, bw, kStartButtonH };
    }
    return l;
}

Recti StartScene::ProjectRowRect(const Layout& l, int row) const
{
    return { l.projectList.x, l.projectList.y + row * kStartProjectRowH - m_projectScroll, l.projectList.width,
             kStartProjectRowH };
}

Recti StartScene::ChartRowRect(const Layout& l, int row) const
{
    return { l.chartList.x, l.chartList.y + row * kStartChartRowH - m_chartScroll, l.chartList.width, kStartChartRowH };
}

Recti StartScene::RemoveRect(const Layout& l, int row) const
{
    const Recti r = ProjectRowRect(l, row);
    return { r.Right() - kStartPad - kStartRowButtonW, r.y + (r.height - kStartRowButtonH) / 2, kStartRowButtonW,
             kStartRowButtonH };
}

Recti StartScene::LocateRect(const Layout& l, int row) const
{
    const Recti rm = RemoveRect(l, row);
    return { rm.x - 8 - kStartRowButtonW, rm.y, kStartRowButtonW, kStartRowButtonH };
}

Recti StartScene::RenameRect(const Layout& l) const
{
    const int indent = kStartPad + kStartIconSize + 10;
    if (m_renaming == Target::Project)
    {
        const std::vector<std::string> keys = VisibleProjectKeys();
        const auto it = std::find(keys.begin(), keys.end(), m_renameOriginal);
        if (it == keys.end())
            return {};
        const Recti row = ProjectRowRect(l, static_cast<int>(it - keys.begin()));
        return { row.x + indent - 6, row.y + 4, std::max(80, row.width - indent - 140), kStartInputH - 4 };
    }
    if (m_renaming == Target::Chart)
        for (int i = 0; i < static_cast<int>(m_charts.size()); ++i)
            if (m_charts[static_cast<size_t>(i)].name == m_renameOriginal)
            {
                const Recti row = ChartRowRect(l, i);
                return { row.x + indent - 6, row.y + (row.height - (kStartInputH - 4)) / 2,
                         std::max(80, row.width - indent - 110), kStartInputH - 4 };
            }
    return {};
}

// ------------------------------------------------------------------------------------------------
// Actions
// ------------------------------------------------------------------------------------------------

void StartScene::OpenProject(const std::string& key)
{
    const ProjectRow* row = FindRow(key);
    if (!row)
        return;
    if (row->missing)
    {
        SetMessage("\"" + row->name + "\" wasn't found. Locate it, or remove it from the list.", true);
        return;
    }
    if (std::string error = Workspace::GetInstance().OpenProject(row->folder); !error.empty())
        SetMessage(error, true);
    else
        SceneManager::GetInstance().RequestScene(SceneId::Editor);
}

void StartScene::OpenChart(const std::string& chartName)
{
    const ProjectRow* row = FindRow(m_selectedProject);
    if (!row || row->missing)
        return;
    if (std::string error = Workspace::GetInstance().OpenChart(row->folder, chartName); !error.empty())
        SetMessage(error, true);
    else
        SceneManager::GetInstance().RequestScene(SceneId::Editor);
}

void StartScene::OpenNewDialog()
{
    m_newOpen = true;
    m_newName.Clear();
    m_newError.clear();
    m_newLocation = ProjectList::DefaultLocation();
    m_focus = Focus::NewName;
    CancelRename();
}

void StartScene::CreateProject()
{
    m_newError = Workspace::GetInstance().NewProject(m_newLocation, m_newName.Text());
    if (!m_newError.empty())
        return;
    CloseNewProject();
    SceneManager::GetInstance().RequestScene(SceneId::Editor);
}

void StartScene::CloseNewProject()
{
    m_newOpen = false;
    m_newError.clear();
    m_newName.Clear();
    m_focus = Focus::Search;
}

void StartScene::ImportProject()
{
    fs::path chosen;
    if (!SystemShell::PickFolder(GetWindowHandle(), ProjectList::DefaultLocation(), chosen))
        return;
    const bool known = ProjectList::Contains(chosen);
    if (std::string error = ProjectList::Import(chosen); !error.empty())
    {
        SetMessage(error, true);
        return;
    }
    RefreshProjects();
    SelectProject(KeyOf(chosen));
    KeepSelectionVisible();
    SetMessage(known ? "\"" + SelectedProjectName() + "\" is already in the list."
                     : "Added \"" + SelectedProjectName() + "\".",
               false);
}

void StartScene::ScanFolder()
{
    fs::path chosen;
    if (!SystemShell::PickFolder(GetWindowHandle(), ProjectList::DefaultLocation(), chosen))
        return;
    const int added = ProjectList::Scan(chosen);
    RefreshProjects();
    if (added == 0)
        SetMessage("No new projects found in that folder.", false);
    else
        SetMessage("Added " + std::to_string(added) + (added == 1 ? " project." : " projects."), false);
}

void StartScene::LocateProject(const std::string& key)
{
    const ProjectRow* row = FindRow(key);
    if (!row)
        return;
    const fs::path old = row->folder;
    fs::path chosen;
    if (!SystemShell::PickFolder(GetWindowHandle(), old.parent_path(), chosen))
        return;
    if (!ProjectList::IsProjectFolder(chosen))
    {
        SetMessage("That folder isn't a FlowChart project (no project.json in it).", true);
        return;
    }
    ProjectList::Replace(old, chosen);
    RefreshProjects();
    SelectProject(KeyOf(chosen));
    SetMessage("Found \"" + SelectedProjectName() + "\".", false);
}

void StartScene::ExportProject(const std::string& key)
{
    const ProjectRow* row = FindRow(key);
    if (!row || row->missing)
        return;
    const std::string name = row->name;
    const fs::path folder = row->folder;
    fs::path zip;
    if (!SystemShell::PickSaveZip(GetWindowHandle(), SystemShell::DocumentsFolder(), name + ".zip", zip))
        return;
    if (std::string error = ProjectExport::ToZip(folder, zip); !error.empty())
        SetMessage(error, true);
    else
        SetMessage("Exported \"" + name + "\" to " + ProjectList::ToUtf8(zip.filename()) + ".", false);
}

void StartScene::RemoveFromList(const std::string& key)
{
    const ProjectRow* row = FindRow(key);
    if (!row)
        return;
    const std::string name = row->name;
    ProjectList::Remove(row->folder);
    RefreshProjects();
    SetMessage("Removed \"" + name + "\" from the list (its files are still there).", false);
}

void StartScene::StartRename(Target target, const std::string& name)
{
    m_renaming = target;
    m_renameOriginal = name;
    if (target == Target::Project)
    {
        const ProjectRow* row = FindRow(name);
        m_renameInput.SetText(row ? row->name : std::string{});
    }
    else
        m_renameInput.SetText(name);
    m_focus = Focus::Rename;
    SetMessage({}, false);
}

void StartScene::CancelRename()
{
    m_renaming = Target::None;
    m_focus = Focus::Search;
}

void StartScene::CommitRename()
{
    const std::string newName = NameRules::Trim(m_renameInput.Text());
    std::string error;
    if (m_renaming == Target::Project)
    {
        const ProjectRow* row = FindRow(m_renameOriginal);
        if (!row)
        {
            CancelRename();
            return;
        }
        const fs::path folder = row->folder;
        fs::path newFolder = folder;
        {
            KeepOpenedTime keep(folder / FileConstants::kProjectFileName);
            error = Project::RenameProject(folder, newName, newFolder);
            if (error.empty())
                keep.MoveTo(newFolder / FileConstants::kProjectFileName);
        }
        if (error.empty())
        {
            m_selectedProject = KeyOf(newFolder);
            RefreshProjects();
            RefreshCharts();
        }
    }
    else if (m_renaming == Target::Chart)
    {
        const ProjectRow* row = FindRow(m_selectedProject);
        if (row && !row->missing)
        {
            KeepOpenedTime keep(row->folder / FileConstants::kProjectFileName);
            Project project;
            error = Project::Load(row->folder, project);
            if (error.empty())
                error = project.RenameChart(m_renameOriginal, newName);
        }
        if (error.empty())
        {
            m_selectedChart = newName;
            RefreshCharts();
        }
    }
    if (!error.empty())
    {
        SetMessage(error, true); // stays in the name box: fix it, or Esc
        return;
    }
    SetMessage({}, false);
    CancelRename();
}

void StartScene::DeleteChart(const std::string& chartName)
{
    const ProjectRow* row = FindRow(m_selectedProject);
    if (!row || row->missing)
        return;
    std::string error;
    {
        KeepOpenedTime keep(row->folder / FileConstants::kProjectFileName);
        Project project;
        error = Project::Load(row->folder, project);
        if (error.empty())
            error = project.DeleteChart(chartName);
    }
    if (!error.empty())
    {
        SetMessage(error, true);
        return;
    }
    SetMessage("\"" + chartName + "\" moved to the project's Bin.", false);
    RefreshCharts();
    RefreshProjects(); // chart count
}

void StartScene::DeleteProject(const std::string& key)
{
    const ProjectRow* row = FindRow(key);
    if (!row)
        return;
    const std::string name = row->name;
    if (std::string error = Project::DeleteProject(row->folder); !error.empty())
    {
        SetMessage(error, true);
        return;
    }
    SetMessage("\"" + name + "\" moved to the Recycle Bin.", false); // (also off the list and "last project")
    RefreshProjects();
}

void StartScene::ChooseMenu(int choice)
{
    const std::string target = m_menuTarget;
    if (m_menuFor == Target::Project && m_menuMissing)
    {
        if (choice == kMmLocate)
            LocateProject(target);
        else if (choice == kMmRemove)
            RemoveFromList(target);
    }
    else if (m_menuFor == Target::Project)
    {
        const ProjectRow* row = FindRow(target);
        switch (choice)
        {
        case kPmOpen: OpenProject(target); break;
        case kPmRename: StartRename(Target::Project, target); break;
        case kPmExplorer:
            if (row)
                SystemShell::ShowInExplorer(row->folder);
            break;
        case kPmExport: ExportProject(target); break;
        case kPmRemove: RemoveFromList(target); break;
        case kPmDelete:
            if (row)
            {
                m_deleteTarget = target;
                m_confirmFor = Confirm::DeleteProject;
                m_confirm.Open("Delete project?",
                               "\"" + row->name + "\" and all its charts go to the Recycle Bin.\nYou can restore it from there.",
                               { "Delete", "Cancel" }, 1);
            }
            break;
        default: break;
        }
    }
    else if (m_menuFor == Target::Chart)
    {
        switch (choice)
        {
        case kCmOpen: OpenChart(target); break;
        case kCmRename: StartRename(Target::Chart, target); break;
        case kCmDelete: DeleteChart(target); break;
        default: break;
        }
    }
    m_menuFor = Target::None;
}

// ------------------------------------------------------------------------------------------------
// Input
// ------------------------------------------------------------------------------------------------

bool StartScene::DoubleClicked(Target target, const std::string& name)
{
    const Vec2i mouse = MouseScreenPosition();
    const bool twice = target == m_lastClickTarget && name == m_lastClickName &&
                       m_frame - m_lastClickFrame <= TextConstants::kDoubleClickFrames &&
                       std::abs(mouse.x - m_lastClickPos.x) <= TextConstants::kDoubleClickMaxMove &&
                       std::abs(mouse.y - m_lastClickPos.y) <= TextConstants::kDoubleClickMaxMove;
    m_lastClickTarget = twice ? Target::None : target; // a third click is not another double-click
    m_lastClickName = name;
    m_lastClickFrame = m_frame;
    m_lastClickPos = mouse;
    return twice;
}

void StartScene::Update()
{
    ++m_frame;

    if (m_settings.IsOpen())
    {
        m_settings.Update();
        return;
    }

    // Back in the app (projects may have been moved / deleted in Explorer): read the list again.
    const bool focused = IsWindowFocused();
    if (focused && !m_wasFocused)
    {
        RefreshProjects();
        KeepSelectionVisible();
        RefreshCharts();
    }
    m_wasFocused = focused;

    if (m_confirm.IsOpen())
    {
        const int button = m_confirm.Update();
        if (button >= 0)
        {
            const Confirm what = m_confirmFor;
            m_confirmFor = Confirm::None;
            if (what == Confirm::DeleteProject && button == 0)
                DeleteProject(m_deleteTarget);
        }
        return;
    }
    if (m_menu.IsOpen())
    {
        if (const int choice = m_menu.Update(); choice >= 0)
            ChooseMenu(choice);
        return; // the click that closed the menu does nothing else
    }
    if (m_newOpen)
    {
        if (m_newName.Update(FileConstants::kMaxNameLength))
            m_newError.clear();
        UpdateNewDialog(ComputeLayout());
        return;
    }

    switch (m_focus) // typing goes to the focused box only
    {
    case Focus::Search:
        if (m_search.Update(FileConstants::kMaxNameLength))
        {
            m_projectScroll = 0;
            KeepSelectionVisible();
        }
        break;
    case Focus::NewName:
        break;
    case Focus::Rename:
        m_renameInput.Update(FileConstants::kMaxNameLength);
        break;
    }

    UpdateKeys();
    UpdateMouse(ComputeLayout());
}

void StartScene::UpdateNewDialog(const Layout& l)
{
    if (IsKeyPressed(KEY_ESCAPE))
    {
        CloseNewProject();
        return;
    }
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))
    {
        CreateProject();
        return;
    }
    if (!LeftPressed())
        return;
    const Vec2i mouse = MouseScreenPosition();
    if (l.createButton.Contains(mouse))
        CreateProject();
    else if (l.cancelButton.Contains(mouse))
        CloseNewProject();
    else if (l.browseButton.Contains(mouse) || l.locationBox.Contains(mouse))
    {
        fs::path chosen;
        if (SystemShell::PickFolder(GetWindowHandle(), m_newLocation, chosen))
        {
            m_newLocation = ProjectList::Normal(chosen);
            m_newError.clear();
        }
    }
}

void StartScene::UpdateKeys()
{
    if (IsKeyPressed(KEY_COMMA) && (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) && m_focus != Focus::Rename)
    {
        m_settings.OpenApp(); // Ctrl+, (as in the editor)
        return;
    }
    const bool enter = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    if (IsKeyPressed(KEY_ESCAPE))
    {
        if (m_focus == Focus::Rename)
            CancelRename();
        else if (!m_search.Text().empty())
        {
            m_search.Clear();
            KeepSelectionVisible();
        }
        SetMessage({}, false);
        return;
    }
    if (enter)
    {
        if (m_focus == Focus::Rename)
            CommitRename();
        else
            OpenProject(m_selectedProject);
        return;
    }

    // Up / Down: move through the projects.
    if (m_focus == Focus::Search && (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_DOWN)))
    {
        const std::vector<std::string> keys = VisibleProjectKeys();
        if (keys.empty())
            return;
        int i = static_cast<int>(std::find(keys.begin(), keys.end(), m_selectedProject) - keys.begin());
        i = IsKeyPressed(KEY_UP) ? std::max(0, i - 1) : std::min(static_cast<int>(keys.size()) - 1, i + 1);
        SelectProject(keys[static_cast<size_t>(i)]);
        // keep it in view
        const Layout l = ComputeLayout();
        const int top = i * kStartProjectRowH, bottom = top + kStartProjectRowH;
        if (top < m_projectScroll)
            m_projectScroll = top;
        else if (bottom > m_projectScroll + l.projectList.height)
            m_projectScroll = bottom - l.projectList.height;
    }
}

void StartScene::UpdateMouse(const Layout& l)
{
    const Vec2i mouse = MouseScreenPosition();

    // Wheel: the list under the mouse.
    if (const float wheel = GetMouseWheelMove(); wheel != 0.0f) // raylib boundary: sign only
    {
        const int dir = wheel > 0.0f ? -1 : 1;
        if (l.projectList.Contains(mouse))
        {
            const int content = static_cast<int>(VisibleProjects().size()) * kStartProjectRowH;
            m_projectScroll = std::clamp(m_projectScroll + dir * kStartWheelRows * kStartProjectRowH, 0,
                                         std::max(0, content - l.projectList.height));
        }
        else if (l.chartList.Contains(mouse))
        {
            const int content = static_cast<int>(m_charts.size()) * kStartChartRowH;
            m_chartScroll = std::clamp(m_chartScroll + dir * kStartWheelRows * kStartChartRowH, 0,
                                       std::max(0, content - l.chartList.height));
        }
    }

    const bool left = LeftPressed(), right = RightPressed();
    if (!left && !right)
        return;

    // A click outside the name being edited saves it (like Explorer).
    if (m_renaming != Target::None)
    {
        if (left && RenameRect(l).Contains(mouse))
            return;
        CommitRename();
        if (m_renaming != Target::None)
            return; // the name was refused: stay there
    }

    if (left)
    {
        if (l.newButton.Contains(mouse))
        {
            OpenNewDialog();
            return;
        }
        if (l.importButton.Contains(mouse))
        {
            ImportProject();
            return;
        }
        if (l.scanButton.Contains(mouse))
        {
            ScanFolder();
            return;
        }
        if (l.settingsFooter.Contains(mouse))
        {
            m_settings.OpenApp();
            return;
        }
        if (l.search.Contains(mouse))
        {
            m_focus = Focus::Search;
            return;
        }
        if (!m_selectedProject.empty() && l.openButton.Contains(mouse))
        {
            OpenProject(m_selectedProject);
            return;
        }
    }

    // Project rows
    if (l.projectList.Contains(mouse))
    {
        const std::vector<std::string> keys = VisibleProjectKeys();
        const int row = (mouse.y - l.projectList.y + m_projectScroll) / kStartProjectRowH;
        if (row < 0 || row >= static_cast<int>(keys.size()))
            return;
        const std::string& key = keys[static_cast<size_t>(row)];
        const ProjectRow* p = FindRow(key);
        const bool missing = p && p->missing;
        if (left && missing && LocateRect(l, row).Contains(mouse))
        {
            LocateProject(key);
            return;
        }
        if (left && missing && RemoveRect(l, row).Contains(mouse))
        {
            RemoveFromList(key);
            return;
        }
        SelectProject(key);
        m_focus = Focus::Search;
        SetMessage({}, false);
        if (left && DoubleClicked(Target::Project, key))
            OpenProject(key);
        if (right)
        {
            m_menuFor = Target::Project;
            m_menuTarget = key;
            m_menuMissing = missing;
            if (missing)
                m_menu.Open({ mouse.x, mouse.y, 1, 1 }, { "Locate...", "Remove from list" }, -1, PopupMenu::Direction::Below);
            else
                m_menu.Open({ mouse.x, mouse.y, 1, 1 },
                            { "Open", "Rename", "Show in Explorer", "Export project...", "", "Remove from list", "Delete" }, -1,
                            PopupMenu::Direction::Below);
        }
        return;
    }

    // Chart rows
    if (l.chartList.Contains(mouse))
    {
        const int row = (mouse.y - l.chartList.y + m_chartScroll) / kStartChartRowH;
        if (row < 0 || row >= static_cast<int>(m_charts.size()))
            return;
        const std::string name = m_charts[static_cast<size_t>(row)].name;
        m_selectedChart = name;
        SetMessage({}, false);
        if (left && DoubleClicked(Target::Chart, name))
            OpenChart(name);
        if (right)
        {
            m_menuFor = Target::Chart;
            m_menuTarget = name;
            m_menuMissing = false;
            m_menu.Open({ mouse.x, mouse.y, 1, 1 }, { "Open", "Rename", "Delete" }, -1, PopupMenu::Direction::Below);
        }
    }
}

// ------------------------------------------------------------------------------------------------
// Drawing
// ------------------------------------------------------------------------------------------------

void StartScene::Draw()
{
    ClearBackground(cc::kCanvasBackground);
    const Layout l = ComputeLayout();
    DrawSidebar(l);
    DrawProjects(l);
    DrawCharts(l);
    if (m_newOpen)
        DrawNewDialog(l);
    if (m_menu.IsOpen())
        m_menu.Draw();
    if (m_confirm.IsOpen())
        m_confirm.Draw();
    m_settings.Draw();
}

void StartScene::DrawSidebar(const Layout& l) const
{
    Fill(l.sidebar, cc::kMenuBarBackground);
    DrawLine(l.sidebar.Right() - 1, 0, l.sidebar.Right() - 1, l.sidebar.height, cc::kMenuBarBottomLine);

    Logo(kStartPad, (kStartHeaderH - kStartLogoSize) / 2, kStartLogoSize, cc::kMenuAccentText);
    Text(WindowConstants::kTitle, kStartPad + kStartLogoSize + 10, (kStartHeaderH - kStartTitleSize) / 2 - 1,
         kStartTitleSize, cc::kMenuText, FontFace::Bold);

    Button(l.newButton, "+  New project...", true);
    Button(l.importButton, "Import project...", false);
    Button(l.scanButton, "Scan folder...", false);
    DrawSettingsFooter(l);
}

void StartScene::DrawProjects(const Layout& l) const
{
    const Recti& m = l.main;
    Text("Your projects", m.x + kStartPad, (kStartHeaderH - kStartHeadingSize) / 2 - 1, kStartHeadingSize,
         cc::kMenuText, FontFace::Bold);
    m_search.Draw(l.search, kStartTextSize, m_focus == Focus::Search && !m_newOpen, "Search");

    const int headY = kStartHeaderH + (kStartColumnHeadH - kStartMetaSize) / 2;
    Text("Name and location", m.x + kStartPad, headY, kStartMetaSize, cc::kMenuShortcutText);
    const std::string lastOpened = "Last opened";
    Text(lastOpened, m.Right() - kStartPad - TextW(lastOpened, kStartMetaSize), headY, kStartMetaSize,
         cc::kMenuShortcutText);
    DrawLine(m.x, l.projectList.y - 1, m.Right(), l.projectList.y - 1, cc::kMenuSeparator);

    const std::vector<int> rows = VisibleProjects();
    BeginScissorMode(l.projectList.x, l.projectList.y, l.projectList.width, l.projectList.height);
    if (m_projects.empty())
    {
        Text("Start your first project", m.x + kStartPad, l.projectList.y + kStartPad, kStartTextSize, cc::kMenuText);
        Text("Use New project on the left, or Import / Scan to add projects you already have.", m.x + kStartPad,
             l.projectList.y + kStartPad + kStartTextSize + 8, kStartMetaSize, cc::kMenuShortcutText);
    }
    else if (rows.empty())
        Text("No projects match \"" + NameRules::Trim(m_search.Text()) + "\".", m.x + kStartPad,
             l.projectList.y + kStartPad, kStartTextSize, cc::kMenuShortcutText);

    const Vec2i mouse = MouseScreenPosition();
    const bool modal = m_menu.IsOpen() || m_confirm.IsOpen() || m_newOpen || m_settings.IsOpen();
    for (int i = 0; i < static_cast<int>(rows.size()); ++i)
    {
        const ProjectRow& p = m_projects[static_cast<size_t>(rows[static_cast<size_t>(i)])];
        const Recti r = ProjectRowRect(l, i);
        if (r.Bottom() < l.projectList.y || r.y > l.projectList.Bottom())
            continue;
        const bool selected = p.key == m_selectedProject;
        if (selected)
            Fill(r, cc::kMenuAccentFill);
        else if (!modal && r.Contains(mouse) && l.projectList.Contains(mouse))
            Fill(r, cc::kStartRowHover);
        DrawLine(r.x, r.Bottom() - 1, r.Right(), r.Bottom() - 1, cc::kMenuSeparator);

        const Color nameColour = p.missing ? cc::kMenuDisabledText : cc::kMenuText;
        const int iconY = r.y + (r.height - kStartIconSize) / 2;
        FolderIcon(r.x + kStartPad, iconY, kStartIconSize,
                   p.missing ? cc::kMenuDisabledText : selected ? cc::kMenuAccentText : cc::kToolIcon);
        const int tx = r.x + kStartPad + kStartIconSize + 10;
        const int textTop = r.y + (r.height - kStartTextSize - 4 - kStartMetaSize) / 2;
        int rightEdge = r.Right() - kStartPad;
        if (p.missing)
        {
            const Recti loc = LocateRect(l, i), rem = RemoveRect(l, i);
            Button(loc, "Locate...", false);
            Button(rem, "Remove", false);
            rightEdge = loc.x - 12;
        }
        else
        {
            const std::string when = When(p.opened);
            const std::string count = std::to_string(p.charts) + (p.charts == 1 ? " chart" : " charts");
            const int colW = std::max(TextW(when, kStartMetaSize), TextW(count, kStartMetaSize));
            Text(when, r.Right() - kStartPad - TextW(when, kStartMetaSize), textTop + 2, kStartMetaSize,
                 cc::kMenuShortcutText);
            Text(count, r.Right() - kStartPad - TextW(count, kStartMetaSize), textTop + kStartTextSize + 4,
                 kStartMetaSize, cc::kMenuShortcutText);
            rightEdge -= colW + 16;
        }
        if (!(m_renaming == Target::Project && m_renameOriginal == p.key))
        {
            const std::string suffix = p.missing ? "  (not found)" : "";
            const int suffixW = TextW(suffix, kStartMetaSize);
            const std::string shown = Fit(p.name, kStartTextSize, rightEdge - tx - suffixW);
            Text(shown, tx, textTop, kStartTextSize, nameColour);
            if (p.missing)
                Text(suffix, tx + TextW(shown, kStartTextSize), textTop + 3, kStartMetaSize, cc::kErrorText);
        }
        Text(ShortPath(p.folder, kStartMetaSize, rightEdge - tx), tx, textTop + kStartTextSize + 4, kStartMetaSize,
             cc::kMenuShortcutText);
    }
    if (m_renaming == Target::Project)
        m_renameInput.Draw(RenameRect(l), kStartTextSize, true);
    EndScissorMode();

    // Message line (errors red, info grey).
    if (!m_message.empty())
        Text(Fit(m_message, kStartMetaSize, m.width - 2 * kStartPad), m.x + kStartPad,
             l.projectList.Bottom() + kStartPad, kStartMetaSize, m_messageIsError ? cc::kErrorText : cc::kMenuShortcutText);
}

void StartScene::DrawCharts(const Layout& l) const
{
    const Recti& c = l.charts;
    if (c.width <= 0)
        return;
    Fill(c, cc::kMenuBarBackground);
    DrawLine(c.x, 0, c.x, c.height, cc::kMenuBarBottomLine);

    const ProjectRow* row = FindRow(m_selectedProject);
    if (!row)
    {
        Text("Select a project to see its charts.", c.x + kStartPad, kStartHeaderH + kStartPad, kStartMetaSize,
             cc::kMenuShortcutText);
        return;
    }

    Text(Fit(row->name, kStartHeadingSize, l.openButton.x - c.x - 2 * kStartPad, FontFace::Bold), c.x + kStartPad,
         (kStartHeaderH - kStartHeadingSize) / 2 - 1, kStartHeadingSize, cc::kMenuText, FontFace::Bold);
    if (row->missing)
    {
        Text("This project's folder wasn't found.", c.x + kStartPad, kStartHeaderH + kStartPad, kStartMetaSize,
             cc::kErrorText);
        Text("Locate it, or remove it from the list.", c.x + kStartPad, kStartHeaderH + kStartPad + kStartMetaSize + 6,
             kStartMetaSize, cc::kMenuShortcutText);
        return;
    }
    Button(l.openButton, "Open", true);

    const int headY = kStartHeaderH + (kStartColumnHeadH - kStartMetaSize) / 2;
    Text("Charts", c.x + kStartPad, headY, kStartMetaSize, cc::kMenuShortcutText);
    const std::string edited = "Edited";
    Text(edited, c.Right() - kStartPad - TextW(edited, kStartMetaSize), headY, kStartMetaSize, cc::kMenuShortcutText);
    DrawLine(c.x, l.chartList.y - 1, c.Right(), l.chartList.y - 1, cc::kMenuSeparator);

    BeginScissorMode(l.chartList.x, l.chartList.y, l.chartList.width, l.chartList.height);
    if (m_charts.empty())
        Text("This project has no charts yet.", c.x + kStartPad, l.chartList.y + kStartPad, kStartMetaSize,
             cc::kMenuShortcutText);
    const Vec2i mouse = MouseScreenPosition();
    const bool modal = m_menu.IsOpen() || m_confirm.IsOpen() || m_newOpen || m_settings.IsOpen();
    for (int i = 0; i < static_cast<int>(m_charts.size()); ++i)
    {
        const ChartRow& ch = m_charts[static_cast<size_t>(i)];
        const Recti r = ChartRowRect(l, i);
        if (r.Bottom() < l.chartList.y || r.y > l.chartList.Bottom())
            continue;
        const bool selected = ch.name == m_selectedChart;
        if (selected)
            Fill(r, cc::kMenuAccentFill);
        else if (!modal && r.Contains(mouse) && l.chartList.Contains(mouse))
            Fill(r, cc::kStartRowHover);
        DrawLine(r.x, r.Bottom() - 1, r.Right(), r.Bottom() - 1, cc::kMenuSeparator);

        ChartIcon(r.x + kStartPad, r.y + (r.height - kStartIconSize + 4) / 2, kStartIconSize - 4,
                  selected ? cc::kMenuAccentText : cc::kToolIcon);
        const int tx = r.x + kStartPad + kStartIconSize + 10;
        const std::string when = When(ch.edited);
        const int whenW = TextW(when, kStartMetaSize);
        if (!(m_renaming == Target::Chart && m_renameOriginal == ch.name))
            Text(Fit(ch.name, kStartTextSize, r.Right() - kStartPad - whenW - 16 - tx), tx,
                 r.y + (r.height - kStartTextSize) / 2 - 1, kStartTextSize, cc::kMenuText);
        Text(when, r.Right() - kStartPad - whenW, r.y + (r.height - kStartMetaSize) / 2, kStartMetaSize,
             cc::kMenuShortcutText);
    }
    if (m_renaming == Target::Chart)
        m_renameInput.Draw(RenameRect(l), kStartTextSize, true);
    EndScissorMode();

    if (!m_charts.empty())
        Text("Double-click a chart to open it", c.x + kStartPad, l.chartList.Bottom() + kStartPad, kStartMetaSize,
             cc::kMenuShortcutText);
}

void StartScene::DrawSettingsFooter(const Layout& l) const
{
    const Recti& r = l.settingsFooter;
    const bool hot = !m_confirm.IsOpen() && !m_settings.IsOpen() && !m_menu.IsOpen() && r.Contains(MouseScreenPosition());
    DrawLine(r.x, r.y, r.Right(), r.y, cc::kMenuBarBottomLine);
    if (hot)
        Fill({ r.x, r.y + 1, r.width, r.height - 1 }, cc::kMenuSeparator);
    // Gear: a ring with eight teeth.
    const int s = kStartIconSize;
    const Vector2 c{ static_cast<float>(kStartPad + s / 2), static_cast<float>(r.y + r.height / 2) };
    const float outer = static_cast<float>(s) / 2.0f - 1.0f, inner = outer - 3.0f;
    DrawRing(c, inner - 2.0f, inner, 0.0f, 360.0f, 24, cc::kToolIcon);
    for (int i = 0; i < 8; ++i)
    {
        const float a = static_cast<float>(i) * 0.785398f;
        DrawLineEx({ c.x + std::cos(a) * (inner - 1.0f), c.y + std::sin(a) * (inner - 1.0f) },
                   { c.x + std::cos(a) * (outer + 1.0f), c.y + std::sin(a) * (outer + 1.0f) }, 2.5f, cc::kToolIcon);
    }
    const int ty = r.y + (r.height - kStartTextSize) / 2 - 1;
    Text("Settings", kStartPad + s + 10, ty, kStartTextSize, cc::kMenuText);
    const std::string keys = "Ctrl+,";
    Text(keys, r.Right() - kStartPad - TextW(keys, kStartMetaSize), r.y + (r.height - kStartMetaSize) / 2 - 1,
         kStartMetaSize, cc::kMenuShortcutText);
}

void StartScene::DrawNewDialog(const Layout& l) const
{
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), cc::kModalOverlay);
    const Recti& d = l.dialog;
    DrawRectangleRounded(ToRectangle(Recti{ d.x - 1, d.y - 1, d.width + 2, d.height + 2 }), 0.03f, 6, cc::kMenuBorder);
    DrawRectangleRounded(ToRectangle(d), 0.03f, 6, cc::kMenuBackground);
    const int pad = kStartPad + 4;
    const int x = d.x + pad;
    Text("New project", x, d.y + pad, kStartHeadingSize, cc::kMenuText, FontFace::Bold);

    const auto label = [&](const char* t, const Recti& r) {
        Text(t, x, r.y + (r.height - kStartTextSize) / 2 - 1, kStartTextSize, cc::kMenuShortcutText);
    };
    label("Name", l.nameInput);
    m_newName.Draw(l.nameInput, kStartTextSize, true, "My flowchart");
    label("Location", l.locationBox);
    const Recti& b = l.locationBox;
    Fill(b, cc::kMenuBorder);
    Fill({ b.x + 1, b.y + 1, b.width - 2, b.height - 2 }, cc::kMenuBarBackground);
    Text(ShortPath(m_newLocation, kStartMetaSize, b.width - 16), b.x + 8, b.y + (b.height - kStartMetaSize) / 2 - 1,
         kStartMetaSize, cc::kMenuText);
    Button(l.browseButton, "Browse...", false);

    const std::string name = NameRules::Trim(m_newName.Text());
    if (!name.empty())
        Text(Fit("Creates: " + ProjectList::ToUtf8((m_newLocation / ProjectList::FromUtf8(name)).make_preferred()),
                 kStartMetaSize, d.width - 2 * pad - kNewDialogLabelW),
             x + kNewDialogLabelW, l.createsY, kStartMetaSize, cc::kMenuShortcutText);
    if (!m_newError.empty())
        Text(Fit(m_newError, kStartMetaSize, d.width - 2 * pad), x, l.errorY, kStartMetaSize, cc::kErrorText);
    Button(l.cancelButton, "Cancel", false);
    Button(l.createButton, "Create", true);
}

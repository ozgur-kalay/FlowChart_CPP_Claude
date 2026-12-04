#include "document/project_list.hpp"

#include "constants/file_constants.hpp"
#include "document/name_rules.hpp"
#include "platform/shell.hpp"
#include "settings.hpp"

#include <algorithm>

namespace fs = std::filesystem;

namespace ProjectList
{
    std::string ToUtf8(const fs::path& path)
    {
        const std::u8string s = path.u8string();
        return std::string(s.begin(), s.end());
    }

    fs::path FromUtf8(const std::string& text) { return fs::path(std::u8string(text.begin(), text.end())); }

    fs::path Normal(const fs::path& p)
    {
        if (p.empty())
            return p;
        std::error_code ec;
        fs::path full = fs::absolute(p, ec);
        if (ec)
            full = p;
        full = full.lexically_normal();
        if (!full.has_filename() && full.has_parent_path() && full != full.root_path())
            full = full.parent_path(); // drop a trailing separator
        return full.make_preferred();
    }

    bool Same(const fs::path& a, const fs::path& b)
    {
        return NameRules::EqualsIgnoreCase(ToUtf8(Normal(a)), ToUtf8(Normal(b)));
    }

    fs::path DefaultLocation()
    {
        if (const std::string& chosen = Settings::App().defaultProjectLocation; !chosen.empty())
            return Normal(FromUtf8(chosen));
#ifdef FLOWCHART_DEFAULT_PROJECTS_DIR // tests
        return Normal(fs::path(FLOWCHART_DEFAULT_PROJECTS_DIR));
#else
        return Normal(SystemShell::DocumentsFolder() / FileConstants::kDefaultProjectsFolderName);
#endif
    }

    void SetDefaultLocation(const fs::path& folder)
    {
        Settings::App().defaultProjectLocation = folder.empty() ? std::string{} : ToUtf8(Normal(folder));
        Settings::SaveApp();
    }

    bool IsBuiltInDefault() { return Settings::App().defaultProjectLocation.empty(); }

    std::vector<fs::path> Projects()
    {
        std::vector<fs::path> list;
        for (const std::string& p : Settings::App().projects)
            list.push_back(Normal(FromUtf8(p)));
        return list;
    }

    bool Contains(const fs::path& folder)
    {
        const std::vector<fs::path> list = Projects();
        return std::any_of(list.begin(), list.end(), [&](const fs::path& p) { return Same(p, folder); });
    }

    namespace
    {
        bool AddNoSave(const fs::path& folder) // true = added
        {
            if (folder.empty() || Contains(folder))
                return false;
            Settings::App().projects.push_back(ToUtf8(Normal(folder)));
            return true;
        }
    }

    void Add(const fs::path& folder)
    {
        if (AddNoSave(folder))
            Settings::SaveApp();
    }

    void Remove(const fs::path& folder)
    {
        std::vector<std::string>& list = Settings::App().projects;
        const auto before = list.size();
        list.erase(std::remove_if(list.begin(), list.end(), [&](const std::string& p) { return Same(FromUtf8(p), folder); }),
                   list.end());
        if (Same(LastProject(), folder))
            Settings::App().lastProject.clear();
        if (list.size() != before)
            Settings::SaveApp();
    }

    void Replace(const fs::path& from, const fs::path& to)
    {
        std::vector<std::string>& list = Settings::App().projects;
        const bool wasLast = Same(LastProject(), from);
        bool found = false;
        for (std::string& p : list)
            if (!found && Same(FromUtf8(p), from))
            {
                p = ToUtf8(Normal(to));
                found = true;
            }
        if (!found)
            AddNoSave(to);
        // The new path may now be listed twice (it was imported separately): keep the first.
        std::vector<std::string> unique;
        for (const std::string& p : list)
            if (std::none_of(unique.begin(), unique.end(), [&](const std::string& u) { return Same(FromUtf8(u), FromUtf8(p)); }))
                unique.push_back(p);
        list = std::move(unique);
        if (wasLast)
            Settings::App().lastProject = ToUtf8(Normal(to));
        Settings::SaveApp();
    }

    bool IsProjectFolder(const fs::path& folder)
    {
        std::error_code ec;
        return fs::is_regular_file(folder / FileConstants::kProjectFileName, ec);
    }

    std::string Import(const fs::path& folder)
    {
        std::error_code ec;
        if (!fs::is_directory(folder, ec))
            return "That folder wasn't found.";
        if (!IsProjectFolder(folder))
            return "That folder isn't a FlowChart project (no project.json in it).";
        Add(folder);
        return {};
    }

    int Scan(const fs::path& folder)
    {
        int added = 0;
        std::error_code ec;
        if (IsProjectFolder(folder) && AddNoSave(folder))
            ++added;
        for (const fs::directory_entry& entry : fs::directory_iterator(folder, ec))
            if (entry.is_directory(ec) && IsProjectFolder(entry.path()) && AddNoSave(entry.path()))
                ++added;
        if (added > 0)
            Settings::SaveApp();
        return added;
    }

    fs::path LastProject()
    {
        const std::string& last = Settings::App().lastProject;
        return last.empty() ? fs::path{} : Normal(FromUtf8(last));
    }

    void SetLastProject(const fs::path& folder)
    {
        Settings::App().lastProject = folder.empty() ? std::string{} : ToUtf8(Normal(folder));
        Settings::SaveApp();
    }

    void Init()
    {
        AppSettings& app = Settings::App();
        std::error_code ec;
        if (!app.hasProjectList) // first start of the list model: bring in what the old model showed
        {
            std::vector<fs::path> folders = { DefaultLocation() };
            for (const std::string& old : app.legacyProjectFolders)
                folders.push_back(FromUtf8(old));
            if (const fs::path dev = FileConstants::kDevProjectsDir; !dev.empty())
                folders.push_back(dev);
            for (const fs::path& f : folders)
                if (fs::is_directory(f, ec))
                    for (const fs::directory_entry& entry : fs::directory_iterator(f, ec))
                        if (entry.is_directory(ec) && IsProjectFolder(entry.path()))
                            AddNoSave(entry.path());
            // "lastProject" used to be a name inside the projects folder.
            if (!app.lastProject.empty() && !FromUtf8(app.lastProject).has_parent_path())
            {
                const std::string name = app.lastProject;
                app.lastProject.clear();
                for (const fs::path& p : Projects())
                    if (NameRules::EqualsIgnoreCase(ToUtf8(p.filename()), name))
                    {
                        app.lastProject = ToUtf8(p);
                        break;
                    }
            }
            app.hasProjectList = true;
            app.legacyProjectFolders.clear();
            Settings::SaveApp();
        }
        fs::create_directories(DefaultLocation(), ec);
    }
}

#include "platform/app_paths.hpp"

#include "constants/file_constants.hpp"
#include "platform/shell.hpp"

namespace fs = std::filesystem;

namespace AppPaths
{
    bool IsInstalledBuild()
    {
#ifdef FLOWCHART_INSTALLED
        return true;
#else
        return false;
#endif
    }

    fs::path SettingsFile()
    {
#ifdef FLOWCHART_INSTALLED
        return SystemShell::AppDataFolder() / FileConstants::kAppDataFolderName / FileConstants::kAppSettingsFileName;
#else
        return fs::path(FileConstants::kAppSettingsFile);
#endif
    }

    fs::path ImportedFontsDir()
    {
#ifdef FLOWCHART_INSTALLED
        const fs::path dir = SystemShell::AppDataFolder() / FileConstants::kAppDataFolderName /
                             FileConstants::kImportedFontsFolderName;
#else
        const fs::path dir = fs::path(FileConstants::kImportedFontsDir);
#endif
        std::error_code ec;
        fs::create_directories(dir, ec);
        return dir;
    }
}

#pragma once

#include <filesystem>
#include <string>

// Small OS helpers.
namespace SystemShell // not "Shell": the Windows SDK has a global class Shell
{
    // Opens a folder in Windows Explorer (creates it first if missing). No-op on other systems.
    void ShowInExplorer(const std::filesystem::path& folder);

    // Moves a file or folder to the Recycle Bin (no Windows prompt). Other systems: deletes it.
    // Returns false if it could not be moved (a file in it open?).
    bool MoveToRecycleBin(const std::filesystem::path& path);

    // The user's Documents folder (Windows: the Known Folder, even if moved; elsewhere: ~/Documents).
    std::filesystem::path DocumentsFolder();

    // Windows folder picker (modal). `owner`: the app window handle (raylib GetWindowHandle()), or null.
    // Starts in `start` if it exists. Returns false if cancelled (or not on Windows).
    // %APPDATA% (Roaming): where an installed build keeps its settings and imported fonts.
    std::filesystem::path AppDataFolder();

    bool PickFolder(void* owner, const std::filesystem::path& start, std::filesystem::path& chosen);

    // Windows Save dialog for a .zip (asks before overwriting). Starts in `startFolder` with `fileName`.
    // Returns false if cancelled (or not on Windows).
    bool PickSaveZip(void* owner, const std::filesystem::path& startFolder, const std::string& fileName,
                     std::filesystem::path& chosen);
}

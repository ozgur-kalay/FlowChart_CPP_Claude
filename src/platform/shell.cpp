#include "platform/shell.hpp"

// No raylib in this file, so <windows.h> is safe here (raylib's names clash with it).
// Our namespace is SystemShell, not Shell: <shlobj.h> declares a global `class Shell`.
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <string>
#else
#include <cstdlib>
#endif

namespace fs = std::filesystem;

namespace SystemShell
{
    void ShowInExplorer(const fs::path& folder)
    {
        std::error_code ec;
        fs::create_directories(folder, ec);
#ifdef _WIN32
        const fs::path full = fs::absolute(folder, ec).make_preferred();
        ShellExecuteW(nullptr, L"open", full.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#endif
    }

    bool MoveToRecycleBin(const fs::path& path)
    {
        std::error_code ec;
        if (!fs::exists(path, ec))
            return false;
#ifdef _WIN32
        std::wstring from = fs::absolute(path, ec).make_preferred().wstring();
        from.push_back(L'\0'); // the list ends with two nulls
        SHFILEOPSTRUCTW op{};
        op.wFunc = FO_DELETE;
        op.pFrom = from.c_str();
        op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
        const int result = SHFileOperationW(&op);
        return result == 0 && !op.fAnyOperationsAborted && !fs::exists(path, ec);
#else
        fs::remove_all(path, ec);
        return !ec && !fs::exists(path, ec);
#endif
    }

    fs::path DocumentsFolder()
    {
#ifdef _WIN32
        PWSTR path = nullptr;
        fs::path result;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, KF_FLAG_CREATE, nullptr, &path)) && path)
            result = fs::path(path);
        CoTaskMemFree(path);
        if (!result.empty())
            return result;
        if (const wchar_t* profile = _wgetenv(L"USERPROFILE"))
            return fs::path(profile) / L"Documents";
        return fs::current_path();
#else
        const char* home = std::getenv("HOME");
        return home ? fs::path(home) / "Documents" : fs::current_path();
#endif
    }

    fs::path AppDataFolder()
    {
#ifdef _WIN32
        PWSTR path = nullptr;
        fs::path result;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, KF_FLAG_CREATE, nullptr, &path)) && path)
            result = fs::path(path);
        CoTaskMemFree(path);
        if (!result.empty())
            return result;
        if (const wchar_t* appData = _wgetenv(L"APPDATA"))
            return fs::path(appData);
        return fs::current_path();
#else
        if (const char* config = std::getenv("XDG_CONFIG_HOME"); config && *config)
            return fs::path(config);
        const char* home = std::getenv("HOME");
        return home ? fs::path(home) / ".config" : fs::current_path();
#endif
    }

    bool PickFolder(void* owner, const fs::path& start, fs::path& chosen)
    {
#ifdef _WIN32
        const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        bool picked = false;
        IFileOpenDialog* dialog = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))))
        {
            DWORD options = 0;
            dialog->GetOptions(&options);
            dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
            dialog->SetTitle(L"Choose the projects folder");
            std::error_code ec;
            if (!start.empty() && fs::is_directory(start, ec))
            {
                const fs::path full = fs::absolute(start, ec).make_preferred();
                IShellItem* folder = nullptr;
                if (SUCCEEDED(SHCreateItemFromParsingName(full.c_str(), nullptr, IID_PPV_ARGS(&folder))))
                {
                    dialog->SetFolder(folder);
                    folder->Release();
                }
            }
            if (SUCCEEDED(dialog->Show(static_cast<HWND>(owner))))
            {
                IShellItem* item = nullptr;
                if (SUCCEEDED(dialog->GetResult(&item)))
                {
                    PWSTR path = nullptr;
                    if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path)
                    {
                        chosen = fs::path(path);
                        picked = true;
                    }
                    CoTaskMemFree(path);
                    item->Release();
                }
            }
            dialog->Release();
        }
        if (SUCCEEDED(init))
            CoUninitialize();
        return picked;
#else
        (void)owner;
        (void)start;
        (void)chosen;
        return false;
#endif
    }

    bool PickSaveZip(void* owner, const fs::path& startFolder, const std::string& fileName, fs::path& chosen)
    {
#ifdef _WIN32
        const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        bool picked = false;
        IFileSaveDialog* dialog = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))))
        {
            DWORD options = 0;
            dialog->GetOptions(&options);
            dialog->SetOptions(options | FOS_OVERWRITEPROMPT | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
            const COMDLG_FILTERSPEC types[] = { { L"Zip archive (*.zip)", L"*.zip" } };
            dialog->SetFileTypes(1, types);
            dialog->SetDefaultExtension(L"zip");
            dialog->SetTitle(L"Export project");
            const std::u8string name8(fileName.begin(), fileName.end());
            dialog->SetFileName(fs::path(name8).c_str());
            std::error_code ec;
            if (!startFolder.empty() && fs::is_directory(startFolder, ec))
            {
                const fs::path full = fs::absolute(startFolder, ec).make_preferred();
                IShellItem* folder = nullptr;
                if (SUCCEEDED(SHCreateItemFromParsingName(full.c_str(), nullptr, IID_PPV_ARGS(&folder))))
                {
                    dialog->SetFolder(folder);
                    folder->Release();
                }
            }
            if (SUCCEEDED(dialog->Show(static_cast<HWND>(owner))))
            {
                IShellItem* item = nullptr;
                if (SUCCEEDED(dialog->GetResult(&item)))
                {
                    PWSTR path = nullptr;
                    if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path)
                    {
                        chosen = fs::path(path);
                        picked = true;
                    }
                    CoTaskMemFree(path);
                    item->Release();
                }
            }
            dialog->Release();
        }
        if (SUCCEEDED(init))
            CoUninitialize();
        return picked;
#else
        (void)owner;
        (void)startFolder;
        (void)fileName;
        (void)chosen;
        return false;
#endif
    }
}

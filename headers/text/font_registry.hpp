#pragma once

#include <array>
#include <atomic>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

// Font families the user can pick (11c-3): the fonts installed in Windows plus the ImportedFonts folder.
// Scanned once at startup on a background thread; only each file's header is read (family name + style),
// so files are grouped by their real family name whatever they are called.
struct FontFamily
{
    std::string name;
    std::array<std::string, 4> files; // by FontFace: regular, bold, italic, bold italic ("" = missing)
    bool imported = false;            // from the ImportedFonts folder
    bool symbol = false;              // symbol font (Wingdings etc.): its name is shown in the default font
};

// What one font file says about itself.
struct FontFileInfo
{
    std::string family; // legacy family name (name ID 1): style-linked groups of up to 4 faces
    bool bold = false;
    bool italic = false;
    bool symbol = false;
};

class FontRegistry
{
public:
    static FontRegistry& GetInstance();

    FontRegistry(const FontRegistry&) = delete;
    FontRegistry& operator=(const FontRegistry&) = delete;
    ~FontRegistry();

    void StartScan(); // background scan of the system + imported folders (once)
    void Shutdown();  // waits for the scan (call before exit)
    bool Ready() const { return m_ready.load(); }

    // Sorted: system fonts A-Z, then imported fonts A-Z. Empty until the scan is done.
    std::vector<FontFamily> Families() const;
    // Face files of a family (system first, then imported). nullopt: unknown (or not scanned yet).
    std::optional<std::array<std::string, 4>> Files(const std::string& family) const;

    // Reads a .ttf / .otf header. nullopt: not a usable font (collections, broken, non-ASCII name).
    static std::optional<FontFileInfo> ReadFontFile(const std::filesystem::path& path);
    // Scan now on this thread (tests, and the background job).
    void ScanFolders(const std::vector<std::filesystem::path>& systemDirs,
                     const std::vector<std::filesystem::path>& importedDirs);

private:
    FontRegistry() = default;

    mutable std::mutex m_mutex;
    std::vector<FontFamily> m_families;
    std::atomic<bool> m_ready{ false };
    std::thread m_thread;
    bool m_started = false;
};

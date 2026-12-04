#pragma once

#include "colour_picker.hpp"
#include "confirm_dialog.hpp"
#include "font_picker.hpp"
#include "math_types.hpp"
#include "menu.hpp"
#include "settings.hpp"

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

// Settings (11d-3; unified 2026-12-03). One window, two groups in the sidebar:
//  - This project: Canvas, Objects, Text, Connectors. Preview live, kept with Save; Close with unsaved
//    changes asks first. Import from project... shows another project's settings; Save then asks whether
//    to overwrite that project's file or save them as this project's. Reset to defaults = built-in defaults.
//  - App: General (where new projects go, imported fonts folder, startup) and New projects (your own
//    defaults). The projects themselves are managed on the start screen (document/project_list.hpp).
//    App options apply and save straight away.
// From the start screen (OpenApp) there is no project: its pages are greyed out.
class SettingsWindow
{
public:
    void Open(const std::filesystem::path& projectFolder, const std::string& projectName);
    void OpenApp(); // no project open (start screen): App pages only
    bool IsOpen() const { return m_open; }

    void Update();
    void Draw() const;
    std::string TakeMessage(); // status bar text after a save ("" = none)

private:
    enum class Section { Canvas, Objects, Text, Connectors, General, NewProjects };
    static constexpr int kSectionCount = 6;
    static bool IsAppSection(Section s) { return s >= Section::General; }
    enum class Kind { Toggle, Number, Colour, Font };
    struct Field
    {
        Section section = Section::Canvas;
        const char* label = "";
        Kind kind = Kind::Toggle;
        bool* flag = nullptr;
        int* number = nullptr;
        Color* colour = nullptr;
        std::string* font = nullptr;
        std::vector<int> choices; // Number: allowed values (stepped through with - / +)
        bool app = false;         // an app option: applied and saved straight away
        const char* unit = "";
        // The built-in default (per-item reset)
        bool defFlag = false;
        int defNumber = 0;
        Color defColour{ 0, 0, 0, 255 };
        std::string defFont;
    };
    enum class Prompt { None, SaveWhere, CloseUnsaved };
    struct AppLayout // rects of the App pages
    {
        int y0 = 0, x0 = 0, right = 0;
        Recti locationPath, browse, resetLocation, fontsPath, fontsExplorer, reopenRow, reopenBox;
        Recti useThis, useBuiltIn;
    };
    enum Button { kImport, kReset, kSave, kClose, kButtonCount };

    std::vector<Field> Fields();               // pointers into m_working / the app settings
    Recti Box() const;
    Recti SectionRect(int index) const;
    Recti FieldRow(int index) const;           // row of the n-th field of the current section
    int   FirstRow() const { return 0; }
    Recti ControlRect(const Field& f, const Recti& row) const;
    Recti ButtonRect(Button b) const;
    Recti ResetRect(const Field& f, const Recti& row) const; // the item's reset arrow (left of its control)
    static bool IsDefault(const Field& f);
    static void ResetField(Field& f);
    Recti HeaderRect() const;
    Recti GroupHeaderRect(bool app) const;     // "This project" / "App" in the sidebar
    AppLayout ComputeAppLayout() const;
    void UpdateApp(const Vec2i& mouse);
    void DrawApp(bool popup) const;
    void BrowseLocation(); // folder picker: where new projects go

    bool  Dirty() const { return !(m_working == m_sourceSaved); }
    bool  Imported() const { return m_sourceFolder != m_projectFolder; }
    void  Changed();                           // working copy edited: live preview
    void  Save();                              // may ask where (imported)
    void  CloseWindow();                       // back to this project's saved settings

    bool m_open = false;
    bool m_hasProject = false;                 // false: opened from the start screen
    std::string m_appNote;                     // footer text on the App pages

    std::filesystem::path m_projectFolder, m_sourceFolder;
    std::string m_projectName, m_sourceName;
    ProjectSettings m_saved{};                 // this project's saved settings
    ProjectSettings m_working{};               // shown + previewed
    ProjectSettings m_sourceSaved{};           // saved state of the file the working copy came from
    Section m_section = Section::Canvas;

    ColourPicker m_colourPicker;
    FontPicker m_fontPicker;
    MenuPanels m_importMenu;
    std::vector<std::filesystem::path> m_importFolders; // "Import from project..." menu entries
    ConfirmDialog m_prompt;
    Prompt m_promptKind = Prompt::None;
    bool m_closeAfterSave = false;
    Color* m_editingColour = nullptr;
    std::string* m_editingFont = nullptr;
    std::string m_message;
    bool m_dragging = false;  // moving the window by its title bar
    Vec2i m_dragOffset{};
};

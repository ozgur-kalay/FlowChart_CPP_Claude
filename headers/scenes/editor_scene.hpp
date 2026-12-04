#pragma once

#include "bin_window.hpp"
#include "chart_tree_panel.hpp"
#include "canvas/grid.hpp"
#include "canvas/node_editor.hpp"
#include "canvas/text_editor.hpp"
#include "confirm_dialog.hpp"
#include "menu.hpp"
#include "panel_dock.hpp"
#include "popup_menu.hpp"
#include "scenes/scene.hpp"
#include "settings_window.hpp"
#include "status_bar.hpp"
#include "style_toolbar.hpp"
#include "tab_bar.hpp"
#include "help_window.hpp"
#include "text_input.hpp"

#include <string>
#include <vector>

class CanvasCamera;

// Main editing screen: tab bar, canvas of the active chart, status bar, popups and dialogs.
// Input priority each frame: confirm dialog > Bin window > popup menu > tab bar / toolbar / canvas / status bar.
class EditorScene : public Scene
{
public:
    EditorScene();

    void Update() override;
    void Draw() override;

private:
    enum StatusItemId : int // clickable status bar items
    {
        kStatusZoom = 1,
        kStatusSnap = 2, // click: toggle snap (like G)
        kStatusGrid = 3, // click: grid size menu
    };

    // Menu bar + right-click menu actions (11a).
    enum MenuAction : int
    {
        kActNone = 0,
        kActNewProject, kActOpenProject, kActNewChart, kActSaveCopy, kActSave, kActBin, kActCloseProject,
        kActSettings, kActExit, kActDeleteChart, kActRenameChart, kActExportProject,
        kActUndo, kActRedo, kActCut, kActCopy, kActPaste, kActPasteHere, kActDuplicate, kActDelete, kActSelectAll,
        kActGroup, kActUngroup, kActFitGroup, kActRemoveFromGroup, kActTypeNode, kActTypeJunction,
        kActTypeQuestion, kActHelpShortcuts, kActHelpGuide, kActLock, kActToFront, kActForward, kActBackward, kActToBack,
        kActZoomIn, kActZoomOut, kActZoom100, kActZoomFit, kActSnap, kActGroupGrid, kActChartTree,
        kActEditText, kActAddLabel, kActEditLabel, kActDeleteLabel,
        kActAddNode, kActAddJunction, kActAddQuestion, kActAddText, kActAddNote,
        kActReopenChart = 1000, // + index into m_reopenNames
    };

    enum class MenuKind // which menu m_menu is showing
    {
        None,
        Zoom,
        GridSize, // status bar: grid size presets
        Add, // + : New Chart / closed charts / Bin
        Tab, // right-click on a tab
        NodeType, // a new connector released on empty canvas: which node to create there
        Nest,     // a group dropped on a group: "Add to "<title>"" / "Don't add"
    };

    enum class ConfirmKind // what the confirm dialog is asking
    {
        None,
        DeleteChart,
        DeleteFromBin, // permanent
        DeleteGroups,  // Del on groups with children: delete all / keep contents
        HeaderFollow,  // new fill on groups with a custom header: header follows the body again?
        ProjectGone,   // the open project's folder was deleted outside the app: save it again / close
    };

    // Entries of the + menu, parallel to the menu's options.
    struct AddMenuEntry
    {
        enum class Type { NewChart, OpenChart, Bin, Separator } type;
        std::string chartName;
    };

    void UpdateLayout();
    void UpdateStatusBar();
    void ApplyTabAction();
    void HandleMenuChoice(int chosen);
    void HandleConfirm(int button);
    void HandleBinAction(int action);

    void OpenZoomMenu();
    void OpenGridMenu();
    std::string StatusContext(const Document& doc) const; // editing hint / tool hint / selection details
    void OpenAddMenu(const Recti& anchor);
    void OpenTabMenu(int tabIndex);
    void StartTabRename(int tabIndex);
    void UpdateTabRename();          // typing / Enter / Esc / click away while a tab is renamed
    void FinishTabRename(bool save); // save = false: cancel
    void OpenBinWindow();
    void ShowError(const std::string& error);

    std::vector<MenuDef>  BuildMenus();                // rebuilt every frame (enabled / checked states)
    std::vector<MenuItem> BuildChangeTypeItems(const Document& doc) const;
    std::vector<MenuItem> BuildContextMenu(const Document& doc) const;
    void RunAction(int action);
    void ZoomToFitAll();
    void ShowMessage(const std::string& text);
    void SyncSettings();         // grid / group grid from the project settings, panel state to the app settings
    void SaveViewToggles();      // View menu toggles go straight into the project's settings
    void HandleStyleRequest(const StyleToolbar::Request& request);
    StyleToolbar::LockState CurrentLockState();
    NodeEditor::StyleState CurrentStyleState(const Document& doc) const; // + the edited text's character style // status bar, bottom right, for kStatusMessageSeconds

    CanvasCamera* ActiveCamera();

    // TEMP canvas toolbar (left edge) until the full dockable toolbar (Phase 11).
    Recti ToolButtonRect(int index) const;
    void  UpdateToolbar();
    void  DrawToolbar() const;

    StyleToolbar m_styleBar;
    Recti        m_styleBarBounds{};
    Color        m_pendingFill{};                // fill waiting for the header question
    MenuBar      m_menuBar;
    Recti        m_menuBarBounds{};
    MenuPanels   m_contextMenu;                  // right-click menu
    NodeEditor::MenuTarget m_contextTarget;
    Vec2i        m_contextScreen{};
    std::vector<std::string> m_reopenNames;      // File > Reopen chart entries
    std::vector<MenuDef> m_lastMenus;            // as built this frame (drawn by Draw)
    bool         m_requestBackToStart = false;   // File > New / Open / Close project (applied next Update)
    int          m_folderCheckFrames = 0;         // the project folder is checked every ~second (deleted outside?)
    void         CheckProjectFolder();
    std::string  m_message;                      // status bar system message
    int          m_messageFrames = 0;

    GridSettings m_grid;
    bool         m_showGroupGrid = true; // View > Show group grid (project setting, 11d-3)
    StatusBar    m_statusBar;
    Recti        m_statusBarBounds{};
    Recti        m_tabBarBounds{};
    Recti        m_canvasBounds{};
    Recti        m_toolbarBounds{};
    SettingsWindow m_settings;     // File > Settings... (11d-3)
    PanelDock    m_panelDock;      // right edge (11d-1)
    ChartTreePanel m_chartTree;
    Recti        m_panelBounds{};

    NodeEditor   m_nodeEditor;
    TextEditor   m_textEditor;
    CanvasTool   m_tool = CanvasTool::Select;
    int          m_cursor = 0; // current raylib mouse cursor

    PopupMenu    m_menu;
    MenuKind     m_menuKind = MenuKind::None;
    std::vector<AddMenuEntry> m_addEntries;
    int          m_tabMenuTarget = -1;
    int          m_renameTab = -1;      // tab whose name is being edited (-1 = none)
    TextInput    m_renameInput;
    HelpWindow   m_help;
    Recti        m_renameBox{};         // where its name box was drawn (click outside = save)

    ConfirmDialog m_confirm;
    ConfirmKind   m_confirmKind = ConfirmKind::None;
    int           m_confirmTab = -1;

    BinWindow    m_bin;
    std::vector<std::string> m_binDeleteNames; // charts waiting for the permanent-delete confirmation

    bool         m_uiHadInput = false;  // a popup/dialog had input this frame -> other UI ignores clicks
    TabBarAction m_pendingTabAction;    // collected while drawing, applied at the start of the next Update
};

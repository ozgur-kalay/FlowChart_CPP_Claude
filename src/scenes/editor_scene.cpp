#include "scenes/editor_scene.hpp"

#include "canvas/canvas_camera.hpp"
#include "constants/canvas_constants.hpp"
#include "constants/colour_constants.hpp"
#include "constants/file_constants.hpp"
#include "shortcuts.hpp"
#include "constants/style_constants.hpp"
#include "constants/ui_constants.hpp"
#include "constants/window_constants.hpp"
#include "app_window.hpp"
#include "canvas/style.hpp"
#include "canvas/connector_geometry.hpp"
#include "document/project_list.hpp"
#include "platform/shell.hpp"
#include "document/project_export.hpp"
#include "document/workspace.hpp"
#include "raylib_convert.hpp"
#include "scenes/scene_manager.hpp"
#include "text/font_cache.hpp"

#include <raylib.h>

#include <cctype>
#include <map>

EditorScene::EditorScene()
    : m_grid(GridSettings::Default())
{
    m_panelDock.Add(&m_chartTree);

    // Settings (11d-3): this project's settings; the panel as it was left; remember the project.
    Workspace& ws = Workspace::GetInstance();
    if (const Project* project = ws.GetProject())
    {
        Settings::Current() = Settings::LoadProject(project->Folder());
        Settings::App().lastProject = ProjectList::ToUtf8(ProjectList::Normal(project->Folder()));
        Settings::SaveApp();
    }
    const AppSettings& app = Settings::App();
    m_panelDock.SetVisible(app.treeOpen);
    m_panelDock.SetWidth(app.treeWidth);
    SyncSettings();
    UpdateLayout();

    // Project just opened: if its Bin has charts, ask what to do with them.
    if (!Workspace::GetInstance().BinCharts().empty())
        OpenBinWindow();
}

CanvasCamera* EditorScene::ActiveCamera()
{
    Document* doc = Workspace::GetInstance().ActiveDocument();
    return doc ? &doc->Camera() : nullptr;
}

void EditorScene::UpdateLayout()
{
    const int screenW = GetScreenWidth();
    const int screenH = GetScreenHeight();
    m_menuBarBounds = MenuBar::BoundsFor(screenW);
    m_tabBarBounds = TabBar::BoundsFor(screenW);
    m_styleBarBounds = StyleToolbar::BoundsFor(screenW, m_menuBarBounds.Bottom()); // style bar under it (11b)
    m_tabBarBounds.y += m_styleBarBounds.Bottom(); // menu bar is always at the very top
    m_statusBarBounds = StatusBar::BoundsFor(screenW, screenH);
    const int middleTop = m_tabBarBounds.Bottom();
    const int middleHeight = m_statusBarBounds.Top() - middleTop;
    m_toolbarBounds = { 0, middleTop, UiConstants::kToolbarWidth, middleHeight };
    // Panel dock on the right (when shown); the canvas gets the rest.
    m_panelBounds = m_panelDock.BoundsIn({ m_toolbarBounds.Right(), middleTop, screenW - m_toolbarBounds.Right(), middleHeight });
    m_canvasBounds = { m_toolbarBounds.Right(), middleTop, m_panelBounds.x - m_toolbarBounds.Right(), middleHeight };

    if (CanvasCamera* camera = ActiveCamera())
        camera->SetViewport(m_canvasBounds);
}

void EditorScene::SyncSettings()
{
    const ProjectSettings& settings = Settings::Current();
    m_grid.cellSize = settings.gridSize;
    m_grid.snapEnabled = settings.snap;
    m_showGroupGrid = settings.groupGrid;
    m_nodeEditor.SetShowGroupGrid(m_showGroupGrid);
    AppSettings& app = Settings::App(); // saved on exit
    app.treeOpen = m_panelDock.IsVisible();
    app.treeWidth = m_panelDock.Width();
}

void EditorScene::SaveViewToggles()
{
    SyncSettings();
    if (const Project* project = Workspace::GetInstance().GetProject())
    {
        // Only the toggle changes: the file keeps everything else as saved.
        ProjectSettings saved = Settings::LoadProject(project->Folder());
        saved.snap = Settings::Current().snap;
        saved.groupGrid = Settings::Current().groupGrid;
        saved.gridSize = Settings::Current().gridSize; // status bar grid menu
        Settings::SaveProject(project->Folder(), saved);
    }
}

void EditorScene::ShowError(const std::string& error)
{
    if (error.empty())
        return;
    m_confirm.Open("Something went wrong", error, { "OK" }, 0);
    m_confirmKind = ConfirmKind::None;
}

// ---------------------------------------------------------------------------------------------
// Update
// ---------------------------------------------------------------------------------------------

void EditorScene::Update()
{
    if (m_messageFrames > 0) // status bar message countdown (once per frame)
        --m_messageFrames;
    ApplyTabAction();
    SyncSettings();
    UpdateLayout(); // window is resizable; also sets the viewport of the (possibly new) active camera
    UpdateStatusBar();

    CanvasCamera* camera = ActiveCamera();
    Workspace& ws = Workspace::GetInstance();
    const bool wasEditingText = m_textEditor.IsActive(); // the Enter that finishes typing must not start it again

    m_uiHadInput = m_renameTab >= 0 || m_help.IsOpen() || m_confirm.IsOpen() || m_settings.IsOpen() || m_bin.IsOpen() || m_menu.IsOpen() || m_menuBar.IsOpen() ||
                   m_contextMenu.IsOpen() || m_styleBar.IsPopupOpen();
    if (m_uiHadInput && !m_styleBar.IsPopupOpen())
        m_textEditor.Finish(); // a menu/dialog opened: stop typing (the style bar's popups style the text instead)

    // Undo / redo (Ctrl+Z / Ctrl+Y) — not while a dialog/menu is open, a drag is in progress or text is being
    // edited (the text editor has its own Ctrl+Z inside the editing session).
    const bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
    if (!m_uiHadInput && !m_nodeEditor.IsBusy() && !m_textEditor.IsActive() && !m_chartTree.HasKeyboardFocus() && ctrl &&
        (IsKeyPressed(KEY_Z) || IsKeyPressed(KEY_Y)))
    {
        if (IsKeyPressed(KEY_Z))
            ws.Undo();
        else
            ws.Redo();
        m_nodeEditor.Cancel();
        UpdateLayout(); // undo may have switched / opened / closed tabs
        camera = ActiveCamera();
    }

    if (m_renameTab >= 0)
    {
        UpdateTabRename();
    }
    else if (m_confirm.IsOpen())
    {
        if (const int button = m_confirm.Update(); button >= 0)
            HandleConfirm(button);
    }
    else if (m_help.IsOpen())
    {
        m_help.Update();
    }
    else if (m_settings.IsOpen())
    {
        m_settings.Update();
        if (const std::string message = m_settings.TakeMessage(); !message.empty())
            ShowMessage(message);
    }
    else if (m_bin.IsOpen())
    {
        HandleBinAction(static_cast<int>(m_bin.Update()));
    }
    else if (m_contextMenu.IsOpen())
    {
        if (Document* doc = ws.ActiveDocument())
            m_contextMenu.SetItems(BuildContextMenu(*doc));
        bool outside = false;
        if (const int action = m_contextMenu.Update(outside); action > 0)
            RunAction(action);
    }
    else if (m_styleBar.IsPopupOpen())
    {
        if (Document* doc = ws.ActiveDocument())
            if (const auto request = m_styleBar.Update(m_styleBarBounds, CurrentStyleState(*doc),
                                                       CurrentLockState(), true))
                HandleStyleRequest(*request);
    }
    else if (m_menuBar.IsOpen())
    {
        if (const int action = m_menuBar.Update(m_menuBarBounds, BuildMenus(), true); action > 0)
            RunAction(action);
    }
    else if (m_menu.IsOpen())
    {
        if (const int chosen = m_menu.Update(); chosen >= 0)
            HandleMenuChoice(chosen);
        else if (!m_menu.IsOpen() && m_menuKind == MenuKind::NodeType) // dismissed: keep the free end
        {
            m_menuKind = MenuKind::None;
            if (Document* doc = ws.ActiveDocument())
                m_nodeEditor.ResolveNodePopup(*doc, std::nullopt);
        }
        else if (!m_menu.IsOpen() && m_menuKind == MenuKind::Nest) // dismissed = Don't add
        {
            m_menuKind = MenuKind::None;
            if (Document* doc = ws.ActiveDocument())
                m_nodeEditor.ResolveNest(*doc, false);
        }
    }
    else if (m_menuBar.Update(m_menuBarBounds, BuildMenus(), true); m_menuBar.IsOpen())
    {
        m_textEditor.Finish(); // a menu opened: stop typing
    }
    else if (const auto request = ws.ActiveDocument()
                                      ? m_styleBar.Update(m_styleBarBounds, CurrentStyleState(*ws.ActiveDocument()),
                                                          CurrentLockState(), true)
                                      : std::nullopt;
             request || m_styleBar.IsPopupOpen())
    {
        if (request)
            HandleStyleRequest(*request); // text styles go to the edited text; others finish the edit first
    }
    else if (!m_nodeEditor.IsBusy() && m_panelDock.WantsInput(m_panelBounds))
    {
        // The panel dock (mouse over it, resizing, or typing in a panel). A click there ends text editing.
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            m_textEditor.Finish();
        m_panelDock.Update(m_panelBounds);
    }
    else
    {
        UpdateToolbar();

        if (camera)
            camera->HandleInput();

        // Right click (no drag) on the canvas: the menu for what is under the mouse.
        if (Vec2i at; camera && camera->ConsumeRightClick(at))
            if (Document* doc = ws.ActiveDocument(); doc && !m_textEditor.IsActive() && !m_nodeEditor.IsBusy())
            {
                m_contextTarget = m_nodeEditor.PrepareContextMenu(*doc, *camera, at);
                m_contextScreen = at;
                m_contextMenu.Open(at, BuildContextMenu(*doc));
            }

        if (Document* doc = ws.ActiveDocument(); doc && camera)
        {
            if (m_textEditor.IsActive())
            {
                m_textEditor.Update(*doc, *camera);
            }
            else
            {
                m_nodeEditor.Update(*doc, *camera, m_grid, m_tool, /*inputAllowed*/ true);
                if (const auto request = m_nodeEditor.TakeEditRequest())
                {
                    if (request->connectorId >= 0)
                        m_textEditor.BeginLabel(*doc, request->connectorId, request->labelIndex, *camera,
                                                request->screenPoint, request->before, request->newLabel);
                    else
                        m_textEditor.Begin(*doc, request->nodeId, request->section, *camera, request->screenPoint);
                }
                if (const auto del = m_nodeEditor.TakeDeleteGroupsRequest())
                {
                    const std::string what = del->groups == 1 ? "group \"" + del->firstName + "\""
                                                              : std::to_string(del->groups) + " groups";
                    m_confirmKind = ConfirmKind::DeleteGroups;
                    m_confirm.Open("Delete " + what + "?",
                                   "It contains " + std::to_string(del->children) + " object(s).\n"
                                   "Keep contents: only the group goes; its contents stay where they are.",
                                   { "Delete all", "Keep contents", "Cancel" }, 2);
                }
                if (const auto at = m_nodeEditor.TakeNodePopupRequest())
                {
                    // Groups are not offered: they are created deliberately (decided 2026-11-26).
                    m_menu.Open({ at->x, at->y, 0, 0 }, { "Node", "Junction", "Question" }, -1,
                                PopupMenu::Direction::Below);
                    m_menuKind = MenuKind::NodeType;
                }
                if (const auto nest = m_nodeEditor.TakeNestRequest())
                {
                    const std::string add = nest->items == 1
                                                ? "Add to \"" + nest->target + "\""
                                                : "Add " + std::to_string(nest->items) + " items to \"" + nest->target + "\"";
                    m_menu.Open({ nest->at.x, nest->at.y, 0, 0 }, { add, "Don't add" }, -1, PopupMenu::Direction::Below);
                    m_menuKind = MenuKind::Nest;
                }
            }
        }

        if (camera && IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
        {
            const int item = m_statusBar.HitTest(m_statusBarBounds, MouseScreenPosition());
            if (item == kStatusZoom)
                OpenZoomMenu();
            else if (item == kStatusSnap)
            {
                Settings::Current().snap = !Settings::Current().snap;
                SaveViewToggles();
            }
            else if (item == kStatusGrid)
                OpenGridMenu();
        }

        // TEMP: G toggles snap until the style toolbar exists (Phase 11). Not while typing.
        if (IsKeyPressed(KEY_G) && !ctrl && !m_textEditor.IsActive()) // Ctrl+G = group
        {
            Settings::Current().snap = !Settings::Current().snap;
            SaveViewToggles();
        }
        if (!m_textEditor.IsActive() && !m_nodeEditor.IsBusy())
        {
            if (ctrl && IsKeyPressed(KEY_S))
                RunAction(kActSave);
            // 12c shortcuts (labels in shortcuts.hpp)
            if (IsKeyPressed(KEY_F1))
                RunAction(kActHelpShortcuts);
            if (IsKeyPressed(KEY_F2) && ws.ActiveDocument())
                RunAction(kActRenameChart);
            if (ctrl && IsKeyPressed(KEY_N) && ws.HasProject())
                RunAction(kActNewChart);
            if (ctrl && IsKeyPressed(KEY_COMMA) && ws.HasProject())
                RunAction(kActSettings);
            if (ctrl && (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD)) && ws.ActiveDocument())
                RunAction(kActZoomIn);
            if (ctrl && (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT)) && ws.ActiveDocument())
                RunAction(kActZoomOut);
            if (ctrl && (IsKeyPressed(KEY_ZERO) || IsKeyPressed(KEY_KP_0)) && ws.ActiveDocument())
                RunAction(kActZoom100);
            if (!ctrl && !wasEditingText && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) &&
                !m_chartTree.HasKeyboardFocus())
                if (Document* doc = ws.ActiveDocument(); doc && doc->Selection().size() == 1)
                    if (const Node* n = doc->FindNode(doc->Selection()[0]); n && !n->locked && camera)
                        m_nodeEditor.ActionEditText(*doc, n->id, *camera);
            if (!ctrl && IsKeyPressed(KEY_F))
                RunAction(kActZoomFit);
            // Ctrl+B / I / U on selected objects (while editing, the text editor handles them).
            if (Document* doc = ws.ActiveDocument(); doc && ctrl && (IsKeyPressed(KEY_B) || IsKeyPressed(KEY_I) || IsKeyPressed(KEY_U)))
            {
                const NodeEditor::StyleState st = m_nodeEditor.QueryStyle(*doc);
                using P = NodeEditor::StyleProp;
                const P prop = IsKeyPressed(KEY_B) ? P::Bold : IsKeyPressed(KEY_I) ? P::Italic : P::Underline;
                const std::optional<bool> now = prop == P::Bold ? st.bold : prop == P::Italic ? st.italic : st.underline;
                if (st.text)
                    m_nodeEditor.ApplyStyle(*doc, prop, {}, now == true ? 0 : 1);
            }
            // Ctrl+Shift+W / E / R / T: align the selected objects' text left / centre / right / justify.
            if (Document* doc = ws.ActiveDocument(); doc && ctrl && (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)))
            {
                std::optional<HAlign> a;
                if (IsKeyPressed(KEY_W)) a = HAlign::Left;
                if (IsKeyPressed(KEY_E)) a = HAlign::Centre;
                if (IsKeyPressed(KEY_R)) a = HAlign::Right;
                if (IsKeyPressed(KEY_T)) a = HAlign::Justify;
                if (a && m_nodeEditor.QueryStyle(*doc).text)
                    m_nodeEditor.ApplyStyle(*doc, NodeEditor::StyleProp::HAlign, {}, static_cast<int>(*a));
            }
        }
    }

    // A dialog/menu is open: let the node editor finish any gesture cleanly.
    if (m_uiHadInput)
        if (Document* doc = ws.ActiveDocument(); doc && camera)
            m_nodeEditor.Update(*doc, *camera, m_grid, m_tool, /*inputAllowed*/ false);

    // Mouse cursor (resize over a divider, text beam while editing).
    int wantedCursor = MOUSE_CURSOR_DEFAULT;
    if (const Document* doc = ws.ActiveDocument(); doc && !m_uiHadInput)
    {
        if (m_textEditor.IsActive())
        {
            if (const CanvasCamera* active = ActiveCamera())
                wantedCursor = m_textEditor.WantedCursor(*doc, *active);
        }
        else
        {
            wantedCursor = m_nodeEditor.WantedCursor();
        }
        if (const int dockCursor = m_panelDock.WantedCursor(m_panelBounds); dockCursor != MOUSE_CURSOR_DEFAULT)
            wantedCursor = dockCursor;
    }
    if (wantedCursor != m_cursor)
    {
        SetMouseCursor(wantedCursor);
        m_cursor = wantedCursor;
    }

    // Autosave: camera moved (pan finished) or zoom changed. (Re-read: the active tab may have changed.)
    if (CanvasCamera* active = ActiveCamera(); active && active->ConsumeChanged())
        ws.SaveActiveDocument();
    CheckProjectFolder();

    UpdateStatusBar(); // reflect any change this frame
}

void EditorScene::ApplyTabAction()
{
    Workspace& ws = Workspace::GetInstance();
    TabBarAction action = m_pendingTabAction;
    m_pendingTabAction = {};
    if (m_requestBackToStart) // from the menu (the tab bar's action is rebuilt every frame, so not kept there)
    {
        action.backToStart = true;
        m_requestBackToStart = false;
    }

    if (action.closeTab >= 0 || action.selectTab >= 0 || action.backToStart || action.tabMenuTab >= 0 ||
        action.openAddMenu)
    {
        m_textEditor.Finish(); // records the text edit before the tab changes
        m_nodeEditor.Cancel();
    }

    if (action.backToStart)
    {
        ws.CloseProject(); // saves everything
        SceneManager::GetInstance().RequestScene(SceneId::Start);
        return;
    }
    if (action.closeTab >= 0)
        ws.CloseTab(action.closeTab);
    else if (action.selectTab >= 0)
        ws.SetActiveTab(action.selectTab);
    else if (action.tabMenuTab >= 0)
        OpenTabMenu(action.tabMenuTab);
    else if (action.openAddMenu)
        OpenAddMenu(action.addButton);
}

// ---------------------------------------------------------------------------------------------
// Menus
// ---------------------------------------------------------------------------------------------

void EditorScene::OpenGridMenu()
{
    const auto anchor = m_statusBar.ItemBounds(m_statusBarBounds, kStatusGrid);
    if (!anchor)
        return;
    std::vector<std::string> options;
    int current = -1;
    for (size_t i = 0; i < StyleConstants::kGridSizeChoices.size(); ++i)
    {
        const int size = StyleConstants::kGridSizeChoices[i];
        options.push_back(std::to_string(size) + " px");
        if (size == m_grid.cellSize)
            current = static_cast<int>(i);
    }
    m_menu.Open(*anchor, std::move(options), current, PopupMenu::Direction::Above);
    m_menuKind = MenuKind::GridSize;
}

std::string EditorScene::StatusContext(const Document& doc) const
{
    if (m_textEditor.IsActive())
        return "Editing text (Enter / Esc to finish)";

    // A build tool: what it does.
    switch (m_tool)
    {
    case CanvasTool::Node: return "Node tool: click to place - hold Ctrl to place several";
    case CanvasTool::Junction: return "Junction tool: click to place - hold Ctrl to place several";
    case CanvasTool::Question: return "Question tool: click to place - hold Ctrl to place several";
    case CanvasTool::Group: return "Group tool: drag a box (or click) - it takes in what it touches";
    case CanvasTool::Text: return "Text tool: click to place and type";
    case CanvasTool::Note: return "Note tool: click to place and type";
    case CanvasTool::Select: break;
    }

    // Selection: one object = where and how big; several = a count by type.
    const auto& nodes = doc.Selection();
    const auto& connectors = doc.SelectedConnectors();
    if (nodes.empty() && connectors.empty())
        return "Nothing selected";
    if (nodes.size() == 1 && connectors.empty())
        if (const Node* n = doc.FindNode(nodes.front()))
            return ChartTreePanel::TypeName(n->shape) + std::string("  X ") + std::to_string(n->rect.x) + "  Y " +
                   std::to_string(n->rect.y) + "  " + std::to_string(n->rect.width) + " x " +
                   std::to_string(n->rect.height);
    std::map<std::string, int> counts;
    for (int id : nodes)
        if (const Node* n = doc.FindNode(id))
            ++counts[ChartTreePanel::TypeName(n->shape)];
    std::string text;
    const auto add = [&](const std::string& name, int count) {
        if (count <= 0)
            return;
        if (!text.empty())
            text += ", ";
        std::string lower = name;
        lower[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(lower[0])));
        text += std::to_string(count) + " " + lower + (count == 1 ? "" : "s");
    };
    for (const auto& [name, count] : counts)
        add(name, count);
    add("Connector", static_cast<int>(connectors.size()));
    return text;
}

void EditorScene::OpenZoomMenu()
{
    const CanvasCamera* camera = ActiveCamera();
    const auto anchor = m_statusBar.ItemBounds(m_statusBarBounds, kStatusZoom);
    if (!anchor || !camera)
        return;

    std::vector<std::string> options;
    int current = -1;
    for (size_t i = 0; i < CanvasConstants::kZoomPresetsPercent.size(); ++i)
    {
        const int percent = CanvasConstants::kZoomPresetsPercent[i];
        std::string label = std::to_string(percent) + "%";
        if (percent == CanvasConstants::kZoomDefaultPercent)
            label += " (Default)";
        options.push_back(std::move(label));
        if (percent == camera->ZoomPercent())
            current = static_cast<int>(i);
    }
    m_menu.Open(*anchor, std::move(options), current, PopupMenu::Direction::Above);
    m_menuKind = MenuKind::Zoom;
}

void EditorScene::OpenAddMenu(const Recti& anchor)
{
    Workspace& ws = Workspace::GetInstance();
    using Type = AddMenuEntry::Type;

    m_addEntries.clear();
    m_addEntries.push_back({ Type::NewChart, {} });

    const std::vector<std::string> closed = ws.ClosedCharts();
    if (!closed.empty())
    {
        m_addEntries.push_back({ Type::Separator, {} });
        for (const std::string& name : closed)
            m_addEntries.push_back({ Type::OpenChart, name });
    }

    const size_t binCount = ws.BinCharts().size();
    if (binCount > 0)
    {
        m_addEntries.push_back({ Type::Separator, {} });
        m_addEntries.push_back({ Type::Bin, {} });
    }

    std::vector<std::string> options;
    for (const AddMenuEntry& entry : m_addEntries)
    {
        switch (entry.type)
        {
        case Type::NewChart:  options.push_back("New Chart"); break;
        case Type::OpenChart: options.push_back(entry.chartName); break;
        case Type::Bin:       options.push_back("Bin (" + std::to_string(binCount) + ")..."); break;
        case Type::Separator: options.push_back(""); break;
        }
    }

    m_menu.Open(anchor, std::move(options), -1, PopupMenu::Direction::Below);
    m_menuKind = MenuKind::Add;
}

void EditorScene::OpenTabMenu(int tabIndex)
{
    const Vec2i mouse = MouseScreenPosition();
    m_tabMenuTarget = tabIndex;
    m_menu.Open({ mouse.x, mouse.y, 0, 0 }, { "Rename", "Delete chart..." }, -1, PopupMenu::Direction::Below);
    m_menuKind = MenuKind::Tab;
}

void EditorScene::StartTabRename(int tabIndex)
{
    Workspace& ws = Workspace::GetInstance();
    if (tabIndex < 0 || tabIndex >= ws.TabCount())
        return;
    m_textEditor.Finish();
    m_nodeEditor.Cancel();
    m_renameTab = tabIndex;
    m_renameInput.SetText(ws.TabDocument(tabIndex).Name());
    m_renameBox = {};
}

void EditorScene::FinishTabRename(bool save)
{
    Workspace& ws = Workspace::GetInstance();
    if (save && m_renameTab < ws.TabCount())
        if (std::string error = ws.RenameChart(m_renameTab, m_renameInput.Text()); !error.empty())
        {
            ShowMessage(error); // stays open: fix the name, or Esc
            return;
        }
    m_renameTab = -1;
}

void EditorScene::UpdateTabRename()
{
    if (m_renameTab >= Workspace::GetInstance().TabCount())
    {
        m_renameTab = -1; // the tab went away (undo)
        return;
    }
    m_renameInput.Update(FileConstants::kMaxNameLength);
    if (IsKeyPressed(KEY_ESCAPE))
        FinishTabRename(false);
    else if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))
        FinishTabRename(true);
    else if ((IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) &&
             !m_renameBox.Contains(MouseScreenPosition()))
        FinishTabRename(true); // click away = save (the click does nothing else)
}

void EditorScene::HandleMenuChoice(int chosen)
{
    Workspace& ws = Workspace::GetInstance();
    const MenuKind kind = m_menuKind;
    m_menuKind = MenuKind::None;

    switch (kind)
    {
    case MenuKind::Zoom:
        if (CanvasCamera* camera = ActiveCamera())
            camera->SetZoomCentered(CanvasConstants::kZoomPresetsPercent[static_cast<size_t>(chosen)]);
        break;

    case MenuKind::GridSize:
        Settings::Current().gridSize = StyleConstants::kGridSizeChoices[static_cast<size_t>(chosen)];
        SaveViewToggles();
        break;

    case MenuKind::Add:
    {
        const AddMenuEntry entry = m_addEntries[static_cast<size_t>(chosen)];
        if (entry.type == AddMenuEntry::Type::NewChart)
            ShowError(ws.AddNewChart());
        else if (entry.type == AddMenuEntry::Type::OpenChart)
            ShowError(ws.OpenClosedChart(entry.chartName));
        else if (entry.type == AddMenuEntry::Type::Bin)
            OpenBinWindow();
        break;
    }

    case MenuKind::Tab:
        if (chosen == 0)
            StartTabRename(m_tabMenuTarget);
        else if (chosen == 1 && m_tabMenuTarget >= 0 && m_tabMenuTarget < ws.TabCount())
        {
            const std::string name = ws.TabDocument(m_tabMenuTarget).Name();
            m_confirmTab = m_tabMenuTarget;
            m_confirmKind = ConfirmKind::DeleteChart;
            m_confirm.Open("Delete chart?",
                           "\"" + name + "\" will be moved to the project's Bin.\n"
                           "You can restore it later from + > Bin.",
                           { "Delete", "Cancel" }, 1);
        }
        break;

    case MenuKind::NodeType:
        if (Document* doc = ws.ActiveDocument())
        {
            constexpr ObjectKind kShapes[] = { ObjectKind::Node, ObjectKind::Junction, ObjectKind::Question };
            m_nodeEditor.ResolveNodePopup(*doc, kShapes[static_cast<size_t>(chosen)]);
        }
        break;

    case MenuKind::Nest:
        if (Document* doc = ws.ActiveDocument())
            m_nodeEditor.ResolveNest(*doc, chosen == 0);
        break;

    case MenuKind::None:
        break;
    }
}

// ---------------------------------------------------------------------------------------------
// Dialogs
// ---------------------------------------------------------------------------------------------

void EditorScene::OpenBinWindow()
{
    m_bin.Open(Workspace::GetInstance().BinCharts());
}

void EditorScene::HandleConfirm(int button)
{
    Workspace& ws = Workspace::GetInstance();
    const ConfirmKind kind = m_confirmKind;
    m_confirmKind = ConfirmKind::None;

    if (kind == ConfirmKind::HeaderFollow)
    {
        if (Document* doc = ws.ActiveDocument(); doc && (button == 0 || button == 1))
            m_nodeEditor.ApplyStyle(*doc, NodeEditor::StyleProp::Fill, m_pendingFill, 0, /*resetCustomHeaders*/ button == 0);
        return;
    }
    if (kind == ConfirmKind::ProjectGone)
    {
        if (button == 0)
        {
            const std::string error = ws.RestoreProjectFolder();
            if (error.empty())
                ShowMessage("Project saved again");
            else
                ShowError(error);
        }
        else if (button == 1)
            m_requestBackToStart = true; // closing saves into the missing folder: nothing is written
        return;
    }
    if (kind == ConfirmKind::DeleteGroups)
    {
        if (Document* doc = ws.ActiveDocument(); doc && (button == 0 || button == 1))
            m_nodeEditor.ResolveDeleteGroups(*doc, button == 1);
        return;
    }
    if (kind == ConfirmKind::DeleteChart && button == 0)
    {
        ShowError(ws.DeleteChart(m_confirmTab));
    }
    else if (kind == ConfirmKind::DeleteFromBin)
    {
        if (button == 0)
        {
            const std::string error = ws.DeleteFromBin(m_binDeleteNames);
            const std::vector<std::string> remaining = ws.BinCharts();
            if (remaining.empty())
                m_bin.Close();
            else
                m_bin.Open(remaining); // refresh the list
            ShowError(error);
        }
        // Cancel: the Bin window is still open underneath, selection kept.
        m_binDeleteNames.clear();
    }
}

void EditorScene::CheckProjectFolder()
{
    Workspace& ws = Workspace::GetInstance();
    const Project* project = ws.GetProject();
    if (!project || m_confirm.IsOpen())
        return;
    if (!ws.HasSaveError() && ++m_folderCheckFrames < FileConstants::kProjectFolderCheckFrames)
        return;
    m_folderCheckFrames = 0;
    std::error_code ec;
    if (std::filesystem::is_directory(project->Folder(), ec))
        return;
    m_textEditor.Finish();
    m_nodeEditor.Cancel();
    m_confirmKind = ConfirmKind::ProjectGone;
    m_confirm.Open("Project folder deleted",
                   "The folder of \"" + project->Name() + "\" was deleted or moved.\n"
                   "Save it again: creates the folder again with the open charts.\n"
                   "Close project: back to the start screen, nothing is saved.",
                   { "Save it again", "Close project" }, -1);
}

void EditorScene::HandleBinAction(int action)
{
    Workspace& ws = Workspace::GetInstance();

    switch (static_cast<BinWindow::Action>(action))
    {
    case BinWindow::Action::RestoreSelected:
    {
        const std::string error = ws.RestoreFromBin(m_bin.SelectedCharts());
        const std::vector<std::string> remaining = ws.BinCharts();
        if (remaining.empty())
            m_bin.Close();
        else
            m_bin.Open(remaining); // refresh the list
        ShowError(error);
        break;
    }
    case BinWindow::Action::DeleteSelected:
    {
        m_binDeleteNames = m_bin.SelectedCharts();
        m_confirmKind = ConfirmKind::DeleteFromBin;
        m_confirm.Open("Delete permanently?",
                       "This PERMANENTLY deletes " + std::to_string(m_binDeleteNames.size()) + " chart(s).\n"
                       "They are deleted directly, NOT sent to the Windows Recycle Bin.\n"
                       "This cannot be undone.",
                       { "Delete permanently", "Cancel" }, 1);
        break;
    }
    case BinWindow::Action::Close:
        m_bin.Close();
        break;
    case BinWindow::Action::None:
        break;
    }
}

// ---------------------------------------------------------------------------------------------
// Status bar + drawing
// ---------------------------------------------------------------------------------------------

void EditorScene::UpdateStatusBar()
{
    Workspace& ws = Workspace::GetInstance();
    const CanvasCamera* camera = ActiveCamera();

    m_statusBar.Clear();
    m_statusBar.SetMessage(m_messageFrames > 0 ? m_message : std::string{});
    using Style = StatusBar::ItemStyle;
    if (camera)
    {
        const Vec2i mouseWorld = camera->ScreenToWorld(MouseScreenPosition());
        Style zoom;
        zoom.width = UiConstants::kStatusBarZoomWidth;
        zoom.menu = true;
        m_statusBar.AddItem(std::to_string(camera->ZoomPercent()) + "%", kStatusZoom, zoom);
        Style pos;
        pos.width = UiConstants::kStatusBarPositionWidth;
        m_statusBar.AddItem("X " + std::to_string(mouseWorld.x) + "  Y " + std::to_string(mouseWorld.y), StatusBar::kNoId, pos);
    }
    Style snap;
    snap.width = UiConstants::kStatusBarSnapWidth;
    snap.dot = m_grid.snapEnabled ? ColourConstants::kStatusOk : ColourConstants::kStatusOff;
    m_statusBar.AddItem("Snap", kStatusSnap, snap);
    Style grid;
    grid.width = UiConstants::kStatusBarGridWidth;
    grid.menu = true;
    m_statusBar.AddItem("Grid " + std::to_string(m_grid.cellSize), kStatusGrid, grid);
    if (const Document* doc = ws.ActiveDocument())
    {
        Style context;
        context.width = UiConstants::kStatusBarContextWidth;
        context.primary = true;
        m_statusBar.AddItem(StatusContext(*doc), StatusBar::kNoId, context);
    }

    // Right end: saved state, then project / chart.
    if (const Project* project = ws.GetProject())
    {
        Style saved;
        saved.right = true;
        saved.check = !ws.HasSaveError();
        saved.colour = ws.HasSaveError() ? ColourConstants::kStatusError : ColourConstants::kStatusOk;
        m_statusBar.AddItem(ws.HasSaveError() ? "Save error" : "Saved", StatusBar::kNoId, saved);
        const Document* doc = ws.ActiveDocument();
        Style where;
        where.right = true;
        m_statusBar.AddItem(project->Name() + (doc ? " / " + doc->Name() : std::string{}), StatusBar::kNoId, where);
    }
}

void EditorScene::Draw()
{
    using namespace UiConstants;

    Workspace& ws = Workspace::GetInstance();
    ClearBackground(ColourConstants::kCanvasBackground);

    if (const CanvasCamera* camera = ActiveCamera())
    {
        DrawGrid(*camera, m_grid);
        if (const Document* doc = ws.ActiveDocument())
        {
            m_nodeEditor.Draw(*doc, *camera);
            m_textEditor.Draw(*doc, *camera);
        }
    }
    else
    {
        const char* info = "No open charts - press + to create or reopen one";
        const int w = FontCache::GetInstance().MeasureWidth(info, kEditorInfoFontSize);
        FontCache::GetInstance().DrawLine(info, { m_canvasBounds.x + (m_canvasBounds.width - w) / 2,
                                                  m_canvasBounds.y + (m_canvasBounds.height - kEditorInfoFontSize) / 2 },
                                          kEditorInfoFontSize, ColourConstants::kInfoText);
    }

    m_statusBar.Draw(m_statusBarBounds);
    DrawToolbar();
    m_panelDock.Draw(m_panelBounds);

    std::vector<std::string> names;
    for (int i = 0; i < ws.TabCount(); ++i)
        names.push_back(ws.TabDocument(i).Name());
    const bool uiOpen = m_confirm.IsOpen() || m_bin.IsOpen() || m_menu.IsOpen() || m_menuBar.IsOpen() ||
                        m_contextMenu.IsOpen();
    m_pendingTabAction = TabBar::Draw(m_tabBarBounds, names, ws.ActiveTabIndex(),
                                      /*inputEnabled*/ !m_uiHadInput && !uiOpen, m_renameTab, &m_renameInput);
    m_renameBox = m_pendingTabAction.renameBox;

    {
        const Document* doc = ws.ActiveDocument();
        m_styleBar.Draw(m_styleBarBounds, doc ? CurrentStyleState(*doc) : NodeEditor::StyleState{},
                        CurrentLockState());
    }
    // Layers on top: menu bar (+ its dropdown), right-click menu, popup menu, then Bin window, then confirm dialog.
    m_menuBar.Draw(m_menuBarBounds, m_lastMenus);
    m_contextMenu.Draw();
    m_menu.Draw();
    m_bin.Draw();
    m_settings.Draw();
    m_help.Draw();
    m_confirm.Draw();
}

// ---------------------------------------------------------------------------------------------
// TEMP canvas toolbar
// ---------------------------------------------------------------------------------------------

namespace
{
    struct ToolInfo
    {
        CanvasTool tool;
        const char* caption;
    };
    constexpr ToolInfo kTools[] = {
        { CanvasTool::Select, "Select" },
        { CanvasTool::Node, "Node" },
        { CanvasTool::Junction, "Junction" },
        { CanvasTool::Question, "Question" },
        { CanvasTool::Group, "Group" },
        { CanvasTool::Text, "Text" },
        { CanvasTool::Note, "Note" },
    };
    constexpr int kToolCount = static_cast<int>(sizeof(kTools) / sizeof(kTools[0]));
}

Recti EditorScene::ToolButtonRect(int index) const
{
    using namespace UiConstants;
    const int y = m_toolbarBounds.y + kToolbarTopPadding + index * (kToolButtonHeight + kToolButtonGap) +
                  (index >= 1 ? kToolSeparatorGap : 0); // a line between Select and the build tools
    return { m_toolbarBounds.x + (m_toolbarBounds.width - kToolButtonWidth) / 2, y, kToolButtonWidth, kToolButtonHeight };
}

void EditorScene::UpdateToolbar()
{
    if (!IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
        return;
    const Vec2i mouse = MouseScreenPosition();
    for (int i = 0; i < kToolCount; ++i)
        if (ToolButtonRect(i).Contains(mouse))
        {
            m_tool = kTools[i].tool;
            if (m_tool != CanvasTool::Select) // picking a build tool clears the selection (decided 2026-11-26)
                if (Document* doc = Workspace::GetInstance().ActiveDocument())
                    m_nodeEditor.ClearSelection(*doc);
        }
}

void EditorScene::DrawToolbar() const
{
    using namespace UiConstants;
    using namespace ColourConstants;

    const Recti& tb = m_toolbarBounds;
    DrawRectangle(tb.x, tb.y, tb.width, tb.height, kMenuBarBackground);
    DrawRectangle(tb.Right() - 1, tb.y, 1, tb.height, kMenuBarBottomLine);
    // Line between Select and the build tools.
    const Recti first = ToolButtonRect(0);
    DrawRectangle(tb.x + 14, first.Bottom() + (kToolButtonGap + kToolSeparatorGap) / 2, tb.width - 28, 1, kMenuBorder);

    const Vec2i mouse = MouseScreenPosition();
    FontCache& fonts = FontCache::GetInstance();
    for (int i = 0; i < kToolCount; ++i)
    {
        const Recti r = ToolButtonRect(i);
        const bool active = kTools[i].tool == m_tool;
        if (active || r.Contains(mouse)) // rounded highlight
            DrawRectangleRounded(ToRectangle(r), 0.18f, 6, active ? kMenuAccentFill : kMenuSeparator);
        const Color ic = active ? kMenuAccentText : kToolIcon;

        // Icons: thin outlines, centred in the icon area.
        const Vec2i c{ r.x + r.width / 2, r.y + kToolIconAreaH / 2 + 3 };
        const auto box = [&](int x, int y, int w, int h) {
            DrawRectangleLinesEx({ static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h) },
                                 1.5f, ic);
        };
        switch (kTools[i].tool)
        {
        case CanvasTool::Select: // arrow pointer
            DrawTriangle(ToVector2({ c.x - 6, c.y - 10 }), ToVector2({ c.x - 6, c.y + 8 }), ToVector2({ c.x + 7, c.y + 3 }), ic);
            DrawLineEx(ToVector2({ c.x - 1, c.y + 3 }), ToVector2({ c.x + 3, c.y + 10 }), 2.5f, ic);
            break;
        case CanvasTool::Node:
            box(c.x - 12, c.y - 8, 24, 16);
            break;
        case CanvasTool::Junction:
            DrawRing(ToVector2(c), 9.5f, 11.0f, 0.0f, 360.0f, 36, ic);
            break;
        case CanvasTool::Question:
            DrawRing(ToVector2(c), 9.5f, 11.0f, 0.0f, 360.0f, 36, ic);
            fonts.DrawLine("?", { c.x - fonts.MeasureWidth("?", 14, FontFace::Bold) / 2, c.y - 9 }, 14, ic, FontFace::Bold);
            break;
        case CanvasTool::Group:
            box(c.x - 13, c.y - 10, 26, 20);
            DrawRectangle(c.x - 13, c.y - 10, 26, 5, ic); // title bar
            box(c.x - 6, c.y - 1, 10, 7);                 // a child
            break;
        case CanvasTool::Text:
            fonts.DrawLine("T", { c.x - fonts.MeasureWidth("T", 22, FontFace::Bold) / 2, c.y - 13 }, 22, ic, FontFace::Bold);
            break;
        case CanvasTool::Note:
            DrawRectangle(c.x - 10, c.y - 10, 20, 20, kNoteFill);
            box(c.x - 10, c.y - 10, 20, 20);
            DrawRectangle(c.x - 6, c.y - 4, 12, 1, ic); // text lines
            DrawRectangle(c.x - 6, c.y, 12, 1, ic);
            DrawRectangle(c.x - 6, c.y + 4, 8, 1, ic);
            break;
        }

        // Caption under the icon.
        const int w = fonts.MeasureWidth(kTools[i].caption, kToolCaptionSize);
        fonts.DrawLine(kTools[i].caption, { r.x + (r.width - w) / 2, r.y + kToolIconAreaH + 3 }, kToolCaptionSize,
                       active ? kMenuAccentText : kToolIcon);
    }
}

// ---------------------------------------------------------------------------------------------
// Menu bar + right-click menus (Phase 11a)
// ---------------------------------------------------------------------------------------------

namespace
{
    MenuItem Item(const char* label, int action, bool enabled = true, const char* shortcut = "", bool checked = false)
    {
        MenuItem item;
        item.label = label;
        item.action = action;
        item.enabled = enabled;
        item.shortcut = shortcut;
        item.checked = checked;
        return item;
    }

    MenuItem Sub(const char* label, std::vector<MenuItem> items, bool enabled = true)
    {
        MenuItem item;
        item.label = label;
        item.submenu = std::move(items);
        item.enabled = enabled && !item.submenu.empty();
        return item;
    }
}

std::vector<MenuItem> EditorScene::BuildChangeTypeItems(const Document& doc) const
{
    const std::optional<ObjectKind> type = m_nodeEditor.SelectionType(doc);
    return {
        Item("Node", kActTypeNode, true, "", type == ObjectKind::Node),
        Item("Junction", kActTypeJunction, true, "", type == ObjectKind::Junction),
        Item("Question", kActTypeQuestion, true, "", type == ObjectKind::Question),
    };
}

std::vector<MenuDef> EditorScene::BuildMenus()
{
    Workspace& ws = Workspace::GetInstance();
    const Document* doc = ws.ActiveDocument();
    const bool hasChart = doc != nullptr;
    const bool editing = m_textEditor.IsActive();
    const bool selection = doc && (!doc->Selection().empty() || !doc->SelectedConnectors().empty() ||
                                   m_nodeEditor.HasSelectedLabel());
    const bool objects = doc && !doc->Selection().empty();
    const bool groups = doc && m_nodeEditor.SelectionHas(*doc, true, false, false);
    const bool changeable = doc && m_nodeEditor.SelectionHas(*doc, false, true, false);
    const bool inGroup = doc && m_nodeEditor.SelectionHas(*doc, false, false, true);
    const bool allLocked = doc && m_nodeEditor.SelectionAllLocked(*doc);
    const bool canCopy = doc && !editing && m_nodeEditor.CanCopy(*doc);
    const bool canPaste = doc && !editing && m_nodeEditor.CanPaste();

    m_reopenNames = ws.ClosedCharts();
    std::vector<MenuItem> reopen;
    for (size_t i = 0; i < m_reopenNames.size(); ++i)
        reopen.push_back(Item(m_reopenNames[i].c_str(), kActReopenChart + static_cast<int>(i)));

    std::vector<MenuDef> menus;
    menus.push_back({ "File",
                      {
                          Item("New project...", kActNewProject),
                          Item("Open project...", kActOpenProject),
                          Item("Close project", kActCloseProject),
                          MenuItem::Separator(),
                          Item("Save", kActSave, hasChart, Shortcuts::kSave),
                          Item("Export project...", kActExportProject, ws.HasProject()),
                          MenuItem::Separator(),
                          Item("Settings...", kActSettings, ws.HasProject(), Shortcuts::kSettings),
                          Item("Exit", kActExit),
                      } });
    menus.push_back({ "Edit",
                      {
                          Item("Undo", kActUndo, !editing, Shortcuts::kUndo),
                          Item("Redo", kActRedo, !editing, Shortcuts::kRedo),
                          MenuItem::Separator(),
                          Item("Cut", kActCut, canCopy, Shortcuts::kCut),
                          Item("Copy", kActCopy, canCopy, Shortcuts::kCopy),
                          Item("Paste", kActPaste, canPaste, Shortcuts::kPaste),
                          Item("Duplicate", kActDuplicate, canCopy, Shortcuts::kDuplicate),
                          MenuItem::Separator(),
                          Item("Delete", kActDelete, selection, Shortcuts::kDelete),
                          Item("Select all", kActSelectAll, hasChart, Shortcuts::kSelectAll),
                      } });
    menus.push_back({ "Chart",
                      {
                          Item("New chart", kActNewChart, true, Shortcuts::kNewChart),
                          Sub("Reopen chart", std::move(reopen)),
                          Item("Duplicate chart", kActSaveCopy, hasChart),
                          Item("Rename chart", kActRenameChart, hasChart, Shortcuts::kRenameChart),
                          MenuItem::Separator(),
                          Item("Delete chart...", kActDeleteChart, hasChart),
                          Item("Bin...", kActBin, !ws.BinCharts().empty()),
                      } });
    menus.push_back({ "Arrange",
                      {
                          Item("Group", kActGroup, objects, Shortcuts::kGroup),
                          Item("Ungroup (keep contents)", kActUngroup, groups),
                          Item("Fit group to contents", kActFitGroup, groups),
                          Item("Remove from group", kActRemoveFromGroup, inGroup),
                          MenuItem::Separator(),
                          Sub("Change type", doc ? BuildChangeTypeItems(*doc) : std::vector<MenuItem>{}, changeable),
                          Item(allLocked ? "Unlock" : "Lock", kActLock, objects, Shortcuts::kLock),
                          MenuItem::Separator(),
                          Item("Bring to front", kActToFront, objects, Shortcuts::kToFront),
                          Item("Bring forward", kActForward, objects, Shortcuts::kForward),
                          Item("Send backward", kActBackward, objects, Shortcuts::kBackward),
                          Item("Send to back", kActToBack, objects, Shortcuts::kToBack),
                      } });
    menus.push_back({ "View",
                      {
                          Item("Zoom in", kActZoomIn, hasChart, Shortcuts::kZoomIn),
                          Item("Zoom out", kActZoomOut, hasChart, Shortcuts::kZoomOut),
                          Item("Zoom 100%", kActZoom100, hasChart, Shortcuts::kZoom100),
                          Item("Zoom to fit all", kActZoomFit, hasChart, Shortcuts::kZoomFit),
                          MenuItem::Separator(),
                          Item("Snap to grid", kActSnap, true, Shortcuts::kSnap, m_grid.snapEnabled),
                          Item("Show group grid", kActGroupGrid, true, "", m_showGroupGrid),
                          MenuItem::Separator(),
                          Item("Chart tree", kActChartTree, true, "", m_panelDock.IsVisible()),
                      } });
    menus.push_back({ "Help",
                      {
                          Item("Keyboard shortcuts", kActHelpShortcuts, true, Shortcuts::kHelp),
                          Item("How to use", kActHelpGuide),
                      } });
    m_lastMenus = menus;
    return menus;
}

std::vector<MenuItem> EditorScene::BuildContextMenu(const Document& doc) const
{
    using Kind = NodeEditor::MenuTarget::Kind;
    switch (m_contextTarget.kind)
    {
    case Kind::Label:
        return { Item("Edit", kActEditLabel), MenuItem::Separator(), Item("Delete", kActDeleteLabel, true, Shortcuts::kDelete) };
    case Kind::Connector:
        return { Item("Add label", kActAddLabel), MenuItem::Separator(), Item("Cut", kActCut, true, Shortcuts::kCut),
                 Item("Copy", kActCopy, true, Shortcuts::kCopy), Item("Duplicate", kActDuplicate, true, Shortcuts::kDuplicate),
                 MenuItem::Separator(), Item("Delete", kActDelete, true, Shortcuts::kDelete) };
    case Kind::Object:
    {
        const Node* n = doc.FindNode(m_contextTarget.id);
        const bool single = doc.Selection().size() == 1;
        const bool groups = m_nodeEditor.SelectionHas(doc, true, false, false);
        const bool allLocked = m_nodeEditor.SelectionAllLocked(doc);
        return {
            Item("Cut", kActCut, true, Shortcuts::kCut),
            Item("Copy", kActCopy, true, Shortcuts::kCopy),
            Item("Paste here", kActPasteHere, m_nodeEditor.CanPaste()),
            Item("Duplicate", kActDuplicate, true, Shortcuts::kDuplicate),
            MenuItem::Separator(),
            Item("Edit text", kActEditText, single && n && !n->locked, Shortcuts::kEditText),
            Sub("Change type", BuildChangeTypeItems(doc), m_nodeEditor.SelectionHas(doc, false, true, false)),
            Item(allLocked ? "Unlock" : "Lock", kActLock, true, Shortcuts::kLock),
            Sub("Arrange", { Item("Bring to front", kActToFront, true, Shortcuts::kToFront),
                             Item("Bring forward", kActForward, true, Shortcuts::kForward),
                             Item("Send backward", kActBackward, true, Shortcuts::kBackward),
                             Item("Send to back", kActToBack, true, Shortcuts::kToBack) }),
            MenuItem::Separator(),
            Item("Group selection", kActGroup, true, Shortcuts::kGroup),
            Item("Ungroup (keep contents)", kActUngroup, groups),
            Item("Fit group to contents", kActFitGroup, groups),
            Item("Remove from group", kActRemoveFromGroup, m_nodeEditor.SelectionHas(doc, false, false, true)),
            MenuItem::Separator(),
            Item("Delete", kActDelete, true, Shortcuts::kDelete),
        };
    }
    case Kind::Canvas:
        break;
    }
    return {
        Sub("Add here", { Item("Node", kActAddNode), Item("Junction", kActAddJunction), Item("Question", kActAddQuestion),
                          Item("Text", kActAddText), Item("Note", kActAddNote) }),
        MenuItem::Separator(),
        Item("Select all", kActSelectAll, true, Shortcuts::kSelectAll),
        Item("Zoom to fit all", kActZoomFit, true, Shortcuts::kZoomFit),
        MenuItem::Separator(),
        Item("Paste here", kActPasteHere, m_nodeEditor.CanPaste()),
    };
}

NodeEditor::StyleState EditorScene::CurrentStyleState(const Document& doc) const
{
    NodeEditor::StyleState st = m_nodeEditor.QueryStyle(doc);
    m_textEditor.OverrideStyleState(doc, st); // while editing: the characters' style
    return st;
}

StyleToolbar::LockState EditorScene::CurrentLockState()
{
    StyleToolbar::LockState lock;
    if (const Document* doc = Workspace::GetInstance().ActiveDocument(); doc && !doc->Selection().empty())
    {
        lock.enabled = true;
        lock.locked = m_nodeEditor.SelectionAllLocked(*doc);
    }
    return lock;
}

void EditorScene::HandleStyleRequest(const StyleToolbar::Request& request)
{
    Document* doc = Workspace::GetInstance().ActiveDocument();
    if (!doc)
        return;
    using P = NodeEditor::StyleProp;
    const bool textProp = request.prop == P::TextColour || request.prop == P::TextSize || request.prop == P::Bold ||
                          request.prop == P::Italic || request.prop == P::Underline || request.prop == P::Strike;
    if (!request.lockToggle && request.prop == P::Font)
    {
        if (m_textEditor.IsActive())
            m_textEditor.ApplyFont(*doc, request.font); // the text area being edited
        else
            m_nodeEditor.ApplyFont(*doc, request.font);
        return;
    }
    if (!request.lockToggle && (request.prop == P::HAlign || request.prop == P::VAlign) && m_textEditor.IsActive())
    {
        // Editing text: align the text area being edited.
        if (request.prop == P::HAlign)
            m_textEditor.ApplyAlignment(*doc, static_cast<HAlign>(request.value), std::nullopt);
        else
            m_textEditor.ApplyAlignment(*doc, std::nullopt, static_cast<VAlign>(request.value));
        return;
    }
    if (!request.lockToggle && textProp && m_textEditor.IsActive())
    {
        // Editing text: style the selected characters (or what is typed next).
        const StyleToolbar::Request r = request;
        m_textEditor.ApplyCharStyle(*doc, [r](CharStyle& c) {
            switch (r.prop)
            {
            case P::TextColour: c.colour = r.colour; break;
            case P::TextSize: c.size = r.value; break;
            case P::Bold: c.bold = r.value != 0; break;
            case P::Italic: c.italic = r.value != 0; break;
            case P::Underline: c.underline = r.value != 0; break;
            case P::Strike: c.strike = r.value != 0; break;
            default: break;
            }
        });
        return;
    }
    m_textEditor.Finish(); // object styling: the text edit is recorded first
    if (request.lockToggle)
    {
        m_nodeEditor.ActionToggleLock(*doc);
        return;
    }
    // A new fill on groups whose header has its own colour: ask whether the header should follow the body again.
    if (request.prop == NodeEditor::StyleProp::Fill && m_nodeEditor.SelectionHasCustomHeader(*doc))
    {
        Color headerNow = request.colour;
        for (int id : doc->Selection())
            if (const Node* n = doc->FindNode(id); n && IsGroup(n->shape) && n->style.header)
            {
                headerNow = *n->style.header;
                break;
            }
        m_pendingFill = request.colour;
        m_confirmKind = ConfirmKind::HeaderFollow;
        m_confirm.Open("Update the header too?",
                       "The group header has its own colour.\nShould it follow the new body colour again?",
                       { "Yes", "No", "Cancel" }, 2);
        m_confirm.SetSwatches({ { "New body", request.colour },
                                { "Header now", headerNow },
                                { "Header if Yes", Style::Shade(request.colour, ColourConstants::kHeaderShadePercent) } });
        return;
    }
    m_nodeEditor.ApplyStyle(*doc, request.prop, request.colour, request.value);
}

void EditorScene::ShowMessage(const std::string& text)
{
    m_message = text;
    m_messageFrames = UiConstants::kStatusMessageSeconds * WindowConstants::kTargetFps;
}

void EditorScene::ZoomToFitAll()
{
    Document* doc = Workspace::GetInstance().ActiveDocument();
    CanvasCamera* camera = ActiveCamera();
    if (!doc || !camera || (doc->Nodes().empty() && doc->Connectors().empty()))
        return;
    bool first = true;
    Recti box{};
    const auto add = [&](const Recti& r) {
        if (first)
        {
            box = r;
            first = false;
            return;
        }
        const int x0 = std::min(box.Left(), r.Left()), y0 = std::min(box.Top(), r.Top());
        const int x1 = std::max(box.Right(), r.Right()), y1 = std::max(box.Bottom(), r.Bottom());
        box = { x0, y0, x1 - x0, y1 - y0 };
    };
    for (const Node& n : doc->Nodes())
        add(n.rect);
    for (const Connector& c : doc->Connectors())
        for (const Vec2i& p : ConnectorGeometry::Path(*doc, c))
            add({ p.x, p.y, 1, 1 });
    camera->FitWorldRect(box, CanvasConstants::kZoomFitMarginPx);
}

void EditorScene::RunAction(int action)
{
    Workspace& ws = Workspace::GetInstance();
    Document* doc = ws.ActiveDocument();
    CanvasCamera* camera = ActiveCamera();
    m_textEditor.Finish();

    if (action >= kActReopenChart)
    {
        const size_t i = static_cast<size_t>(action - kActReopenChart);
        if (i < m_reopenNames.size())
        {
            m_nodeEditor.Cancel();
            ShowError(ws.OpenClosedChart(m_reopenNames[i]));
        }
        return;
    }

    switch (action)
    {
    // File
    case kActNewProject:
    case kActOpenProject:
    case kActCloseProject:
        m_requestBackToStart = true; // the Start screen has New / Open project (everything is saved first)
        break;
    case kActNewChart:
        m_nodeEditor.Cancel();
        ShowError(ws.AddNewChart());
        break;
    case kActSaveCopy:
        m_nodeEditor.Cancel();
        ShowError(ws.SaveChartCopy());
        break;
    case kActSave:
        ws.SaveActiveDocument();
        ShowMessage(ws.HasSaveError() ? "Save failed" : "Saved");
        break;
    case kActHelpShortcuts:
        m_help.Open(HelpWindow::Tab::Shortcuts);
        break;
    case kActHelpGuide:
        m_help.Open(HelpWindow::Tab::Guide);
        break;
    case kActRenameChart:
        StartTabRename(ws.ActiveTabIndex());
        break;
    case kActDeleteChart:
        if (doc)
        {
            m_nodeEditor.Cancel();
            m_confirmTab = ws.ActiveTabIndex();
            m_confirmKind = ConfirmKind::DeleteChart;
            m_confirm.Open("Delete chart?",
                           "\"" + doc->Name() + "\" will be moved to the project's Bin.\n"
                           "You can restore it later from Chart > Bin.",
                           { "Delete", "Cancel" }, 1);
        }
        break;
    case kActBin:
        OpenBinWindow();
        break;
    case kActExit:
        AppWindow::GetInstance().RequestClose();
        break;

    // Edit
    case kActUndo:
    case kActRedo:
        if (action == kActUndo)
            ws.Undo();
        else
            ws.Redo();
        m_nodeEditor.Cancel();
        UpdateLayout();
        break;
    case kActDelete:
        if (doc)
            m_nodeEditor.ActionDelete(*doc);
        break;
    case kActCut:
        if (doc)
            m_nodeEditor.ActionCut(*doc);
        break;
    case kActCopy:
        if (doc)
            m_nodeEditor.ActionCopy(*doc);
        break;
    case kActPaste:
        if (doc)
            m_nodeEditor.ActionPaste(*doc);
        break;
    case kActPasteHere:
        if (doc)
            m_nodeEditor.ActionPasteAt(*doc, m_contextTarget.world);
        break;
    case kActDuplicate:
        if (doc)
            m_nodeEditor.ActionDuplicate(*doc);
        break;
    case kActSelectAll:
        if (doc)
            m_nodeEditor.ActionSelectAll(*doc);
        break;

    // Arrange
    case kActGroup:
        if (doc)
            m_nodeEditor.ActionGroup(*doc);
        break;
    case kActUngroup:
        if (doc)
            m_nodeEditor.ActionUngroup(*doc);
        break;
    case kActFitGroup:
        if (doc)
            m_nodeEditor.ActionFitGroups(*doc);
        break;
    case kActToFront:
    case kActForward:
    case kActBackward:
    case kActToBack:
        if (doc)
            m_nodeEditor.ActionArrange(*doc, action == kActToFront    ? NodeEditor::ArrangeOp::Front
                                             : action == kActForward  ? NodeEditor::ArrangeOp::Forward
                                             : action == kActBackward ? NodeEditor::ArrangeOp::Backward
                                                                      : NodeEditor::ArrangeOp::Back);
        break;
    case kActRemoveFromGroup:
        if (doc)
            m_nodeEditor.ActionRemoveFromGroup(*doc);
        break;
    case kActTypeNode:
    case kActTypeJunction:
    case kActTypeQuestion:
        if (doc)
            m_nodeEditor.ActionSetType(*doc, action == kActTypeNode       ? ObjectKind::Node
                                             : action == kActTypeJunction ? ObjectKind::Junction
                                                                          : ObjectKind::Question);
        break;
    case kActLock:
        if (doc)
            m_nodeEditor.ActionToggleLock(*doc);
        break;

    // View
    case kActZoomIn:
    case kActZoomOut:
        if (camera)
            camera->ZoomStep(action == kActZoomIn);
        break;
    case kActZoom100:
        if (camera)
            camera->SetZoomCentered(100);
        break;
    case kActZoomFit:
        ZoomToFitAll();
        break;
    case kActExportProject:
        if (const Project* project = Workspace::GetInstance().GetProject())
        {
            m_textEditor.Finish();
            Workspace::GetInstance().SaveAll(); // the zip gets what is on screen
            std::filesystem::path zip;
            if (SystemShell::PickSaveZip(GetWindowHandle(), SystemShell::DocumentsFolder(), project->Name() + ".zip", zip))
            {
                const std::string error = ProjectExport::ToZip(project->Folder(), zip);
                if (error.empty())
                    ShowMessage("Exported to " + ProjectList::ToUtf8(zip.filename()));
                else
                    ShowError(error);
            }
        }
        break;

    case kActSettings:
        if (const Project* project = Workspace::GetInstance().GetProject())
        {
            m_textEditor.Finish();
            m_settings.Open(project->Folder(), project->Name());
        }
        break;
    case kActSnap:
        Settings::Current().snap = !Settings::Current().snap;
        SaveViewToggles();
        break;
    case kActGroupGrid:
        Settings::Current().groupGrid = !Settings::Current().groupGrid;
        SaveViewToggles();
        break;
    case kActChartTree:
        m_panelDock.SetVisible(!m_panelDock.IsVisible());
        UpdateLayout();
        break;

    // Right-click targets
    case kActEditText:
        if (doc && camera)
            m_nodeEditor.ActionEditText(*doc, m_contextTarget.id, *camera);
        break;
    case kActAddLabel:
        if (doc)
            m_nodeEditor.ActionAddLabel(*doc, m_contextTarget.id, m_contextTarget.world, m_contextScreen);
        break;
    case kActEditLabel:
        if (doc)
            m_nodeEditor.ActionEditLabel(*doc, m_contextTarget.id, m_contextTarget.labelIndex, m_contextScreen);
        break;
    case kActDeleteLabel:
        if (doc)
            m_nodeEditor.ActionDeleteLabel(*doc, m_contextTarget.id, m_contextTarget.labelIndex);
        break;
    case kActAddNode:
    case kActAddJunction:
    case kActAddQuestion:
    case kActAddText:
    case kActAddNote:
        if (doc)
            m_nodeEditor.ActionAddNodeAt(*doc, m_grid, m_contextTarget.world, m_contextScreen,
                                         action == kActAddNode       ? ObjectKind::Node
                                         : action == kActAddJunction ? ObjectKind::Junction
                                         : action == kActAddQuestion ? ObjectKind::Question
                                         : action == kActAddText     ? ObjectKind::Text
                                                                     : ObjectKind::Note);
        break;
    default:
        break;
    }

    // Edit requests (Edit text / labels / new Text or Note) start the text editor right away.
    if (Document* active = ws.ActiveDocument(); active && camera)
        if (const auto request = m_nodeEditor.TakeEditRequest())
        {
            if (request->connectorId >= 0)
                m_textEditor.BeginLabel(*active, request->connectorId, request->labelIndex, *camera,
                                        request->screenPoint, request->before, request->newLabel);
            else
                m_textEditor.Begin(*active, request->nodeId, request->section, *camera, request->screenPoint);
        }
}

#include "app_window.hpp"
#include "colour_picker.hpp"
#include "document/project_list.hpp"
#include "document/workspace.hpp"
#include "scenes/scene_manager.hpp"
#include "settings.hpp"
#include "text/font_cache.hpp"
#include "text/font_registry.hpp"

#include <raylib.h>

int main()
{
    Settings::LoadApp(); // window placement, panel, recent colours, last project (11d-3)
    ProjectList::Init(); // first start of the list model: adds the projects of the old projects folder
    AppWindow& window = AppWindow::GetInstance();
    window.Open();
    if (const AppSettings& app = Settings::App(); app.hasWindow && !app.maximized && app.windowW > 0 && app.windowH > 0)
    {
        RestoreWindow(); // the window opens maximised; put it back where it was
        SetWindowSize(app.windowW, app.windowH);
        SetWindowPosition(app.windowX, app.windowY);
    }
    ColourPicker::SetRecentColours(Settings::App().recentColours);
    FontRegistry::GetInstance().StartScan(); // installed + imported fonts, in the background

    SceneManager& scenes = SceneManager::GetInstance();
    // App > General: reopen the last project (falls back to the start screen if it can't be opened).
    const AppSettings& startApp = Settings::App();
    const bool reopen = startApp.openLastProject && !startApp.lastProject.empty() &&
                        Workspace::GetInstance().OpenProject(ProjectList::LastProject()).empty();
    scenes.RequestScene(reopen ? SceneId::Editor : SceneId::Start);
    scenes.ApplyPendingScene();

    while (!window.ShouldClose())
    {
        scenes.Update();

        BeginDrawing();
        scenes.Draw();
        EndDrawing();

        scenes.ApplyPendingScene();
    }

    Workspace::GetInstance().CloseProject(); // save everything on exit

    // Remember the window and the session's recent colours.
    AppSettings& app = Settings::App();
    app.hasWindow = true;
    app.maximized = IsWindowMaximized();
    if (!app.maximized)
    {
        const Vector2 pos = GetWindowPosition();
        app.windowX = static_cast<int>(pos.x);
        app.windowY = static_cast<int>(pos.y);
        app.windowW = GetScreenWidth();
        app.windowH = GetScreenHeight();
    }
    app.recentColours = ColourPicker::RecentColours();
    Settings::SaveApp();
    FontRegistry::GetInstance().Shutdown();  // wait for the font scan (if still running)
    FontCache::GetInstance().UnloadAll();    // fonts need the window (GPU) to still exist
    window.Close();
    return 0;
}

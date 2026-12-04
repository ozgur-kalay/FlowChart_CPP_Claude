#include "app_window.hpp"

#include "constants/window_constants.hpp"

#include <raylib.h>

AppWindow& AppWindow::GetInstance()
{
    static AppWindow instance;
    return instance;
}

AppWindow::~AppWindow()
{
    Close();
}

void AppWindow::Open()
{
    if (m_isOpen)
        return;

    using namespace WindowConstants;

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(kDefaultWidth, kDefaultHeight, kTitle);
    m_isOpen = true;

    SetWindowMinSize(kMinWidth, kMinHeight);
    MaximizeWindow();

    SetExitKey(KEY_NULL); // Esc is reserved for app use (e.g. leaving text edit)
    SetTargetFPS(kTargetFps);
}

void AppWindow::Close()
{
    if (!m_isOpen)
        return;

    CloseWindow();
    m_isOpen = false;
}

bool AppWindow::ShouldClose() const
{
    return m_closeRequested || WindowShouldClose();
}

int AppWindow::Width() const
{
    return GetScreenWidth();
}

int AppWindow::Height() const
{
    return GetScreenHeight();
}

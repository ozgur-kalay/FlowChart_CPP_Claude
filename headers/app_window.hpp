#pragma once

// Singleton that owns the raylib window.
// Normal Windows windowed app: resizable, maximisable, no fullscreen. Opens maximised.
class AppWindow
{
public:
    static AppWindow& GetInstance();

    AppWindow(const AppWindow&) = delete;
    AppWindow& operator=(const AppWindow&) = delete;

    void Open();
    void Close();

    bool ShouldClose() const;
    void RequestClose() { m_closeRequested = true; } // File > Exit
    bool IsOpen() const { return m_isOpen; }

    int Width() const;
    int Height() const;

private:
    AppWindow() = default;
    ~AppWindow();

    bool m_isOpen = false;
    bool m_closeRequested = false;
};

#pragma once

#include "CaptureEngine.h"
#include "DisplayManager.h"
#include "ProjectorWindow.h"
#include "Renderer.h"
#include "WindowManager.h"

#include <windows.h>

#include <string>

class ControlPanel
{
public:
    ControlPanel();
    ~ControlPanel();

    ControlPanel(const ControlPanel&) = delete;
    ControlPanel& operator=(const ControlPanel&) = delete;

    bool create();
    void show();
    void destroy();

    HWND getHandle() const;
    HWND getProjectorHandle() const;

    bool isProjecting() const;
    void renderFrame();

    bool handleHotkey(WPARAM key);

private:
    enum ControlId : int
    {
        ID_DISPLAY_COMBO = 101,
        ID_REFRESH_DISPLAYS = 102,
        ID_WINDOW_LIST = 103,
        ID_REFRESH_WINDOWS = 104,
        ID_PRIVACY_COMBO = 105,
        ID_PRIVACY_BLANK = 106,
        ID_START_BUTTON = 107,
        ID_STOP_BUTTON = 108,
        ID_STATUS_TEXT = 109
    };

    static constexpr UINT WM_APP_PROJECTOR_CLOSED = WM_APP + 1;
    static constexpr UINT WM_APP_START_PROJECTION = WM_APP + 2;
    static constexpr UINT WM_APP_STOP_PROJECTION = WM_APP + 3;
    static constexpr UINT_PTR TIMER_STATUS_ID = 1;

    DisplayManager displayManager;
    WindowManager windowManager;
    CaptureEngine captureEngine;
    Renderer renderer;
    ProjectorWindow projectorWindow;

    HWND windowHandle = nullptr;
    HWND displayCombo = nullptr;
    HWND refreshDisplaysButton = nullptr;
    HWND windowList = nullptr;
    HWND refreshWindowsButton = nullptr;
    HWND privacyCombo = nullptr;
    HWND privacyBlankCheck = nullptr;
    HWND startButton = nullptr;
    HWND stopButton = nullptr;
    HWND statusText = nullptr;
    HFONT uiFont = nullptr;

    bool projecting = false;
    bool loggedFirstFrame = false;
    bool loggedSourceClosed = false;
    bool lastMinimized = false;
    int lastContentWidth = 0;
    int lastContentHeight = 0;

    void createChildControls();
    void refreshDisplays();
    void refreshWindows();
    void startProjection();
    void stopProjection(const wchar_t* reason);
    void applyPrivacySettings();
    void updateControlStates();
    void setStatusText(const std::wstring& text);
    void onStatusTimer();

    LRESULT handleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK windowProcedure(
        HWND window,
        UINT message,
        WPARAM wParam,
        LPARAM lParam
    );
};

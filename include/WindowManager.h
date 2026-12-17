#pragma once

#include <windows.h>

#include <cstddef>
#include <string>
#include <vector>

struct WindowInfo
{
    HWND handle = nullptr;
    std::wstring title;
    DWORD processId = 0;
    std::wstring processName;
    bool isVisible = false;
    bool isMinimized = false;
};

class WindowManager
{
public:
    void detectWindows();
    void printWindows() const;

    bool hasWindows() const;
    size_t getWindowCount() const;
    const std::vector<WindowInfo>& getWindows() const;
    bool selectWindow(size_t index);
    const WindowInfo& getSelectedWindow() const;

private:
    std::vector<WindowInfo> windows;
    size_t selectedWindow = 0;

    static BOOL CALLBACK enumWindowsCallback(HWND window, LPARAM data);
    static bool isRelevantAppWindow(HWND window);
    static std::wstring getWindowTitle(HWND window);
    static std::wstring getProcessName(DWORD processId);
};

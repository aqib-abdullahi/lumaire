#include "WindowManager.h"

#include <dwmapi.h>

#include <iostream>

void WindowManager::detectWindows()
{
    windows.clear();
    selectedWindow = 0;

    EnumWindows(
        WindowManager::enumWindowsCallback,
        reinterpret_cast<LPARAM>(&windows)
    );
}

void WindowManager::printWindows() const
{
    std::wcout << L"Detected application windows: "
               << windows.size()
               << L"\n\n";

    for (size_t i = 0; i < windows.size(); ++i)
    {
        const WindowInfo& info = windows[i];

        std::wcout << L"[" << i << L"] " << info.title << L"\n";
        std::wcout << L"    Process: " << info.processName
                   << L" (PID: " << info.processId << L")\n";
        std::wcout << L"    Visible: " << (info.isVisible ? L"YES" : L"NO")
                   << L" | Minimized: " << (info.isMinimized ? L"YES" : L"NO")
                   << L"\n\n";
    }
}

bool WindowManager::hasWindows() const
{
    return !windows.empty();
}

size_t WindowManager::getWindowCount() const
{
    return windows.size();
}

const std::vector<WindowInfo>& WindowManager::getWindows() const
{
    return windows;
}

bool WindowManager::selectWindow(size_t index)
{
    if (index < windows.size())
    {
        selectedWindow = index;
        return true;
    }
    return false;
}

const WindowInfo& WindowManager::getSelectedWindow() const
{
    return windows.at(selectedWindow);
}

BOOL CALLBACK WindowManager::enumWindowsCallback(HWND window, LPARAM data)
{
    if (!isRelevantAppWindow(window))
    {
        return TRUE;
    }

    std::wstring title = getWindowTitle(window);
    if (title.empty())
    {
        return TRUE;
    }

    DWORD processId = 0;
    GetWindowThreadProcessId(window, &processId);

    WindowInfo info;
    info.handle = window;
    info.title = title;
    info.processId = processId;
    info.processName = getProcessName(processId);
    info.isVisible = (IsWindowVisible(window) != FALSE);
    info.isMinimized = (IsIconic(window) != FALSE);

    auto* windowList = reinterpret_cast<std::vector<WindowInfo>*>(data);
    windowList->push_back(info);

    return TRUE;
}

bool WindowManager::isRelevantAppWindow(HWND window)
{
    if (!IsWindowVisible(window))
    {
        return false;
    }

    if (window == GetConsoleWindow())
    {
        return false;
    }

    DWORD windowProcessId = 0;
    GetWindowThreadProcessId(window, &windowProcessId);
    if (windowProcessId == GetCurrentProcessId())
    {
        return false;
    }

    // Skip Windows 10/11 cloaked UWP/system windows that appear "visible" in Win32.
    BOOL isCloaked = FALSE;
    if (SUCCEEDED(DwmGetWindowAttribute(
            window,
            DWMWA_CLOAKED,
            &isCloaked,
            sizeof(isCloaked))) &&
        isCloaked)
    {
        return false;
    }

    LONG_PTR exStyle = GetWindowLongPtrW(window, GWL_EXSTYLE);
    bool isAppWindow = (exStyle & WS_EX_APPWINDOW) != 0;
    bool isToolWindow = (exStyle & WS_EX_TOOLWINDOW) != 0;

    if (isToolWindow && !isAppWindow)
    {
        return false;
    }

    if (GetWindow(window, GW_OWNER) != nullptr && !isAppWindow)
    {
        return false;
    }

    if (IsIconic(window) == FALSE)
    {
        RECT rect{};
        if (GetWindowRect(window, &rect))
        {
            if (rect.right <= rect.left || rect.bottom <= rect.top)
            {
                return false;
            }
        }
    }

    return true;
}

std::wstring WindowManager::getWindowTitle(HWND window)
{
    int length = GetWindowTextLengthW(window);
    if (length <= 0)
    {
        return L"";
    }

    std::wstring title(static_cast<size_t>(length) + 1, L'\0');
    int copied = GetWindowTextW(window, &title[0], length + 1);
    if (copied <= 0)
    {
        return L"";
    }

    title.resize(static_cast<size_t>(copied));
    return title;
}

std::wstring WindowManager::getProcessName(DWORD processId)
{
    if (processId == 0)
    {
        return L"Unknown";
    }

    HANDLE process = OpenProcess(
        PROCESS_QUERY_LIMITED_INFORMATION,
        FALSE,
        processId
    );
    if (process == nullptr)
    {
        return L"Unknown";
    }

    wchar_t pathBuffer[MAX_PATH]{};
    DWORD bufferSize = MAX_PATH;
    std::wstring result = L"Unknown";

    if (QueryFullProcessImageNameW(process, 0, pathBuffer, &bufferSize))
    {
        std::wstring fullPath(pathBuffer, bufferSize);
        size_t lastSlash = fullPath.find_last_of(L"\\/");
        if (lastSlash != std::wstring::npos)
        {
            result = fullPath.substr(lastSlash + 1);
        }
        else
        {
            result = fullPath;
        }
    }

    CloseHandle(process);
    return result;
}

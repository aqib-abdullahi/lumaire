#include <iostream>
#include <locale>
#include <string>
#include <vector>

#include "CaptureEngine.h"
#include "ProjectorWindow.h"
#include "Renderer.h"
#include "WindowManager.h"
#include <objbase.h>
#include <windows.h>

struct Display
{
    std::wstring name;
    int width;
    int height;
    int x;
    int y;
    bool isPrimary;
};

BOOL CALLBACK MonitorCallback(
    HMONITOR monitor,
    HDC deviceContext,
    LPRECT rectangle,
    LPARAM data
)
{
    auto* displays =
        reinterpret_cast<std::vector<Display>*>(data);

    MONITORINFOEXW info{};

    info.cbSize = sizeof(MONITORINFOEXW);

    if (!GetMonitorInfoW(monitor, &info))
    {
        return TRUE;
    }

    Display display;

    display.name = info.szDevice;

    display.width =
        info.rcMonitor.right - info.rcMonitor.left;

    display.height =
        info.rcMonitor.bottom - info.rcMonitor.top;

    display.x = info.rcMonitor.left;
    display.y = info.rcMonitor.top;

    display.isPrimary =
        (info.dwFlags & MONITORINFOF_PRIMARY) != 0;

    displays->push_back(display);

    return TRUE;
}

class DisplayManager
{
private:
    std::vector<Display> displays;
    size_t selectedDisplay = 0;

public:
    void detectDisplays()
    {
        displays.clear();

        EnumDisplayMonitors(
            nullptr,
            nullptr,
            MonitorCallback,
            reinterpret_cast<LPARAM>(&displays)
        );
    }

    void printDisplays() const
    {
        std::wcout << L"Detected displays: "
                   << displays.size()
                   << L"\n\n";

        for (size_t i = 0; i < displays.size(); ++i)
        {
            const Display& display = displays[i];

            std::wcout << L"[" << i << L"] Monitor: "
                       << display.name << L"\n";

            std::wcout << L"    Resolution: "
                       << display.width << L" x "
                       << display.height << L"\n";

            std::wcout << L"    Position: "
                       << display.x << L", "
                       << display.y << L"\n";

            std::wcout << L"    Primary: "
                       << (display.isPrimary ? L"YES" : L"NO")
                       << L"\n\n";
        }
    }

    bool hasDisplays() const
    {
        return !displays.empty();
    }

    size_t getDisplayCount() const
    {
        return displays.size();
    }

    bool selectDisplay(size_t index)
    {
        if (index < displays.size())
        {
            selectedDisplay = index;
            return true;
        }
        return false;
    }

    const Display& getSelectedDisplay() const
    {
        return displays.at(selectedDisplay);
    }
};

size_t promptForIndex(const wchar_t* itemLabel, size_t count, bool autoSelectSingle)
{
    if (autoSelectSingle && count == 1)
    {
        std::wcout << L"Only 1 " << itemLabel << L" detected. Selecting [0].\n";
        return 0;
    }

    while (true)
    {
        std::wcout << L"Select " << itemLabel << L" index (0-"
                   << (count - 1)
                   << L", Enter for 0): ";

        std::wstring input;
        if (!std::getline(std::wcin, input))
        {
            return 0;
        }

        const size_t first = input.find_first_not_of(L" \t\r\n");
        if (first == std::wstring::npos)
        {
            return 0;
        }
        const size_t last = input.find_last_not_of(L" \t\r\n");
        input = input.substr(first, last - first + 1);

        try
        {
            size_t parsedChars = 0;
            unsigned long index = std::stoul(input, &parsedChars);

            if (parsedChars == input.size() && index < count)
            {
                return static_cast<size_t>(index);
            }
        }
        catch (...)
        {
        }

        std::wcout << L"Invalid selection. Please enter a number between 0 and "
                   << (count - 1) << L".\n";
    }
}

struct ComApartmentGuard
{
    HRESULT result = E_FAIL;

    ComApartmentGuard()
    {
        result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    }

    ~ComApartmentGuard()
    {
        if (SUCCEEDED(result))
        {
            CoUninitialize();
        }
    }
};

int main()
{
    ComApartmentGuard comGuard;

    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    const std::locale consoleLocale(
        std::locale(".UTF-8"),
        std::locale::classic(),
        std::locale::numeric
    );
    std::wcout.imbue(consoleLocale);
    std::wcerr.imbue(consoleLocale);

    DisplayManager displayManager;

    displayManager.detectDisplays();

    if (!displayManager.hasDisplays())
    {
        std::wcerr << L"No displays detected.\n";
        return 1;
    }

    displayManager.printDisplays();

    const size_t chosenDisplayIndex = promptForIndex(
        L"output display",
        displayManager.getDisplayCount(),
        true
    );
    if (!displayManager.selectDisplay(chosenDisplayIndex))
    {
        std::wcerr << L"Failed to select display.\n";
        return 1;
    }

    const Display& display = displayManager.getSelectedDisplay();

    std::wcout << L"\nSelected output:\n";
    std::wcout << L"Monitor: "
               << display.name << L"\n";

    std::wcout << L"Resolution: "
               << display.width
               << L" x "
               << display.height
               << L"\n";

    std::wcout << L"Position: "
               << display.x
               << L", "
               << display.y
               << L"\n\n";

    WindowManager windowManager;
    windowManager.detectWindows();

    CaptureEngine captureEngine;
    bool captureActive = false;

    if (windowManager.hasWindows())
    {
        windowManager.printWindows();

        const size_t chosenWindowIndex = promptForIndex(
            L"source window",
            windowManager.getWindowCount(),
            false
        );
        if (!windowManager.selectWindow(chosenWindowIndex))
        {
            std::wcerr << L"Failed to select source window.\n";
            return 1;
        }

        const WindowInfo& sourceWindow = windowManager.getSelectedWindow();

        std::wcout << L"\nSelected source window:\n";
        std::wcout << L"Title: " << sourceWindow.title << L"\n";
        std::wcout << L"Process: " << sourceWindow.processName
                   << L" (PID: " << sourceWindow.processId << L")\n";
        std::wcout << L"Handle: " << sourceWindow.handle << L"\n\n";

        if (captureEngine.start(sourceWindow.handle))
        {
            captureActive = true;
            std::wcout << L"Window capture started.\n\n";
        }
        else
        {
            std::wcerr << L"Warning: Could not start capture for selected window.\n\n";
        }
    }
    else
    {
        std::wcout << L"No selectable application windows detected.\n\n";
    }

    ProjectorWindow projector;

    if (!projector.create(
        L"Lumaire Projector",
        display.x,
        display.y,
        display.width,
        display.height))
    {
        std::wcerr << L"Failed to create projector window.\n";
        return 1;
    }

    std::wcout << L"Projector window opened. Press Esc or Alt+F4 to close.\n";
    projector.show();

    Renderer renderer;
    bool rendererReady = false;
    if (captureActive)
    {
        rendererReady = renderer.initialize(
            captureEngine.getDevice(),
            projector.getHandle(),
            display.width,
            display.height
        );

        if (rendererReady)
        {
            std::wcout << L"Direct3D projection renderer initialized.\n";
        }
        else
        {
            std::wcerr << L"Warning: Could not initialize Direct3D renderer.\n";
        }
    }

    const UINT_PTR statusTimerId = captureActive ? SetTimer(nullptr, 0, 250, nullptr) : 0;
    bool loggedFirstFrame = false;
    bool loggedClosed = false;
    bool lastMinimized = false;
    int lastWidth = 0;
    int lastHeight = 0;

    auto handleTimerMessage = [&](const MSG& msg)
    {
        if (msg.hwnd == nullptr && msg.message == WM_TIMER && msg.wParam == statusTimerId)
        {
            const CaptureStats stats = captureEngine.getStats();

            if (stats.frameCount > 0 && !loggedFirstFrame)
            {
                std::wcout << L"Receiving captured frames ("
                           << stats.width << L" x " << stats.height << L").\n";
                loggedFirstFrame = true;
                lastWidth = stats.width;
                lastHeight = stats.height;
            }
            else if (loggedFirstFrame && (stats.width != lastWidth || stats.height != lastHeight))
            {
                std::wcout << L"Source window resized: "
                           << stats.width << L" x " << stats.height << L"\n";
                lastWidth = stats.width;
                lastHeight = stats.height;
            }

            if (stats.targetMinimized != lastMinimized)
            {
                std::wcout << (stats.targetMinimized
                    ? L"Source window minimized (projection blacked out).\n"
                    : L"Source window restored.\n");
                lastMinimized = stats.targetMinimized;
            }

            if (stats.targetClosed && !loggedClosed)
            {
                std::wcout << L"Source window was closed.\n";
                loggedClosed = true;
            }
        }
    };

    MSG message{};

    if (rendererReady)
    {
        bool running = true;
        while (running)
        {
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
            {
                if (message.message == WM_QUIT)
                {
                    running = false;
                    break;
                }

                handleTimerMessage(message);
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }

            if (running)
            {
                renderer.renderFrame(captureEngine);
            }
        }
    }
    else
    {
        while (GetMessageW(&message, nullptr, 0, 0) > 0)
        {
            handleTimerMessage(message);
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }

    if (statusTimerId != 0)
    {
        KillTimer(nullptr, statusTimerId);
    }

    renderer.shutdown();

    if (captureActive)
    {
        const CaptureStats finalStats = captureEngine.getStats();
        captureEngine.stop();
        std::wcout << L"Capture stopped. Total frames captured: "
                   << finalStats.frameCount << L"\n";
    }

    return 0;
}
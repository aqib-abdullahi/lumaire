#include <iostream>
#include <string>
#include <vector>

#include "ProjectorWindow.h"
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

    void printDisplays()
    {
        std::wcout << L"Detected displays: "
                   << displays.size()
                   << L"\n\n";

        for (const Display& display : displays)
        {
            std::wcout << L"Monitor: "
                       << display.name << L"\n";

            std::wcout << L"Resolution: "
                       << display.width << L" x "
                       << display.height << L"\n";

            std::wcout << L"Position: "
                       << display.x << L", "
                       << display.y << L"\n";

            std::wcout << L"Primary: "
                       << (display.isPrimary ? L"YES" : L"NO")
                       << L"\n\n";
        }
    }

    // const Display& getDisplay(size_t index) {
    //     return displays.at(index);
    // }
    void selectDisplay(size_t index) {
        if (index < displays.size()) {
            selectedDisplay = index;
        }
    }

    const Display& getSelectedDisplay() const {
        return displays.at(selectedDisplay);
    }
};

int main()
{
    DisplayManager manager;

    manager.detectDisplays();
    manager.printDisplays();
    manager.selectDisplay(0);

    const Display& display = manager.getSelectedDisplay();

    std::wcout << L"Selected output:\n";
    std::wcout << L"Monitor: "
               << display.name << L"\n";

    std::wcout << L"Resolution: "
               << display.width
               << L" x "
               << display.height
               << L"\n";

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

        projector.show();

        MSG message{};

        while (GetMessageW(&message, nullptr, 0, 0) > 0)
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }

    return 0;
}
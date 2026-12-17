#include "DisplayManager.h"

#include <iostream>

void DisplayManager::detectDisplays()
{
    displays.clear();
    selectedDisplay = 0;

    EnumDisplayMonitors(
        nullptr,
        nullptr,
        DisplayManager::monitorCallback,
        reinterpret_cast<LPARAM>(&displays)
    );
}

void DisplayManager::printDisplays() const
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

bool DisplayManager::hasDisplays() const
{
    return !displays.empty();
}

size_t DisplayManager::getDisplayCount() const
{
    return displays.size();
}

const std::vector<Display>& DisplayManager::getDisplays() const
{
    return displays;
}

bool DisplayManager::selectDisplay(size_t index)
{
    if (index < displays.size())
    {
        selectedDisplay = index;
        return true;
    }
    return false;
}

size_t DisplayManager::getSelectedIndex() const
{
    return selectedDisplay;
}

const Display& DisplayManager::getSelectedDisplay() const
{
    return displays.at(selectedDisplay);
}

size_t DisplayManager::getDefaultDisplayIndex() const
{
    for (size_t i = 0; i < displays.size(); ++i)
    {
        if (!displays[i].isPrimary)
        {
            return i;
        }
    }
    return 0;
}

BOOL CALLBACK DisplayManager::monitorCallback(
    HMONITOR monitor,
    HDC,
    LPRECT,
    LPARAM data
)
{
    auto* displayList = reinterpret_cast<std::vector<Display>*>(data);

    MONITORINFOEXW info{};
    info.cbSize = sizeof(MONITORINFOEXW);

    if (!GetMonitorInfoW(monitor, &info))
    {
        return TRUE;
    }

    Display display;
    display.name = info.szDevice;
    display.width = info.rcMonitor.right - info.rcMonitor.left;
    display.height = info.rcMonitor.bottom - info.rcMonitor.top;
    display.x = info.rcMonitor.left;
    display.y = info.rcMonitor.top;
    display.isPrimary = (info.dwFlags & MONITORINFOF_PRIMARY) != 0;

    displayList->push_back(display);
    return TRUE;
}

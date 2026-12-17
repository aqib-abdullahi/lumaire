#pragma once

#include <windows.h>

#include <cstddef>
#include <string>
#include <vector>

struct Display
{
    std::wstring name;
    int width = 0;
    int height = 0;
    int x = 0;
    int y = 0;
    bool isPrimary = false;
};

class DisplayManager
{
public:
    void detectDisplays();
    void printDisplays() const;

    bool hasDisplays() const;
    size_t getDisplayCount() const;
    const std::vector<Display>& getDisplays() const;

    bool selectDisplay(size_t index);
    size_t getSelectedIndex() const;
    const Display& getSelectedDisplay() const;
    size_t getDefaultDisplayIndex() const;

private:
    std::vector<Display> displays;
    size_t selectedDisplay = 0;

    static BOOL CALLBACK monitorCallback(
        HMONITOR monitor,
        HDC deviceContext,
        LPRECT rectangle,
        LPARAM data
    );
};

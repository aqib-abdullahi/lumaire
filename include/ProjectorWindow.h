#pragma once

#include <windows.h>

class ProjectorWindow
{
public:
    ~ProjectorWindow();

    bool create(
        const wchar_t* title,
        int x,
        int y,
        int width,
        int height,
        HWND notifyTarget = nullptr,
        UINT closedMessage = 0
    );

    void show();
    void destroy();
    bool isOpen() const;
    HWND getHandle() const;

private:
    HWND windowHandle = nullptr;
    HWND notifyTarget = nullptr;
    UINT closedMessage = 0;

    static LRESULT CALLBACK windowProcedure(
        HWND window,
        UINT message,
        WPARAM wParam,
        LPARAM lParam
    );
};

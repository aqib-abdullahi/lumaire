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
        int height
    );

    void show();
    void destroy();
    HWND getHandle() const;

private:
    HWND windowHandle = nullptr;

    static LRESULT CALLBACK windowProcedure(
        HWND window,
        UINT message,
        WPARAM wParam,
        LPARAM lParam
    );
};
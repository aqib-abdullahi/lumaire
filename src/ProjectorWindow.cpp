#include "ProjectorWindow.h"

bool ProjectorWindow::create(
    const wchar_t* title,
    int x,
    int y,
    int width,
    int height
)
{
    const wchar_t CLASS_NAME[] = L"LumaireProjectorWindow";

    WNDCLASSW windowClass{};

    windowClass.lpfnWndProc = ProjectorWindow::windowProcedure;
    windowClass.hInstance = GetModuleHandleW(nullptr);
    windowClass.lpszClassName = CLASS_NAME;

    RegisterClassW(&windowClass);

    windowHandle = CreateWindowExW(
        0,
        CLASS_NAME,
        title,
        WS_POPUP,
        x,
        y,
        width,
        height,
        nullptr,
        nullptr,
        windowClass.hInstance,
        nullptr
    );

    return windowHandle != nullptr;
}

void ProjectorWindow::show()
{
    ShowWindow(windowHandle, SW_SHOW);
}

LRESULT CALLBACK ProjectorWindow::windowProcedure(
    HWND window,
    UINT message,
    WPARAM wParam,
    LPARAM lParam
)
{
    switch (message)
    {
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcW(
        window,
        message,
        wParam,
        lParam
    );
}
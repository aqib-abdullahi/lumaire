#include "ProjectorWindow.h"

ProjectorWindow::~ProjectorWindow()
{
    destroy();
}

bool ProjectorWindow::create(
    const wchar_t* title,
    int x,
    int y,
    int width,
    int height
)
{
    const wchar_t CLASS_NAME[] = L"LumaireProjectorWindow";
    HINSTANCE instance = GetModuleHandleW(nullptr);

    WNDCLASSW windowClass{};
    windowClass.lpfnWndProc = ProjectorWindow::windowProcedure;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = CLASS_NAME;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));

    if (!RegisterClassW(&windowClass))
    {
        if (GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        {
            return false;
        }
    }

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
        instance,
        nullptr
    );

    return windowHandle != nullptr;
}

void ProjectorWindow::show()
{
    if (windowHandle != nullptr)
    {
        ShowWindow(windowHandle, SW_SHOW);
        UpdateWindow(windowHandle);
    }
}

void ProjectorWindow::destroy()
{
    if (windowHandle != nullptr)
    {
        if (IsWindow(windowHandle))
        {
            DestroyWindow(windowHandle);
        }
        windowHandle = nullptr;
    }
}

HWND ProjectorWindow::getHandle() const
{
    return windowHandle;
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
        case WM_PAINT:
        {
            PAINTSTRUCT paint{};
            BeginPaint(window, &paint);
            EndPaint(window, &paint);
            return 0;
        }

        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE)
            {
                DestroyWindow(window);
                return 0;
            }
            break;

        case WM_CLOSE:
            DestroyWindow(window);
            return 0;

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
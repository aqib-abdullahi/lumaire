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
    int height,
    HWND ownerNotifyTarget,
    UINT ownerClosedMessage
)
{
    destroy();

    notifyTarget = ownerNotifyTarget;
    closedMessage = ownerClosedMessage;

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
        this
    );

    if (windowHandle == nullptr)
    {
        return false;
    }

    SetWindowPos(
        windowHandle,
        nullptr,
        x,
        y,
        width,
        height,
        SWP_NOZORDER | SWP_NOACTIVATE
    );

    return true;
}

void ProjectorWindow::show()
{
    if (windowHandle != nullptr)
    {
        ShowWindow(windowHandle, SW_SHOWNOACTIVATE);
        UpdateWindow(windowHandle);
    }
}

void ProjectorWindow::destroy()
{
    if (windowHandle != nullptr)
    {
        HWND handleToDestroy = windowHandle;
        windowHandle = nullptr;
        if (IsWindow(handleToDestroy))
        {
            DestroyWindow(handleToDestroy);
        }
    }
}

bool ProjectorWindow::isOpen() const
{
    return windowHandle != nullptr && IsWindow(windowHandle) != FALSE;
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
    if (message == WM_NCCREATE)
    {
        const auto* createStruct = reinterpret_cast<CREATESTRUCTW*>(lParam);
        auto* self = static_cast<ProjectorWindow*>(createStruct->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        return DefWindowProcW(window, message, wParam, lParam);
    }

    auto* self = reinterpret_cast<ProjectorWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));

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
            if (self != nullptr)
            {
                const HWND target = self->notifyTarget;
                const UINT msgId = self->closedMessage;
                self->windowHandle = nullptr;
                if (target != nullptr && msgId != 0 && IsWindow(target))
                {
                    PostMessageW(target, msgId, 0, 0);
                }
            }
            return 0;
    }

    return DefWindowProcW(
        window,
        message,
        wParam,
        lParam
    );
}

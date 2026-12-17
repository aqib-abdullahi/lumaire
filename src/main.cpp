#include "ControlPanel.h"

#include <iostream>
#include <locale>
#include <objbase.h>
#include <windows.h>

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
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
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

    ControlPanel controlPanel;
    if (!controlPanel.create())
    {
        std::wcerr << L"Failed to create Lumaire control panel.\n";
        return 1;
    }

    controlPanel.show();
    std::wcout << L"Lumaire Control Panel opened.\n";

    MSG message{};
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

            const HWND projectorHwnd = controlPanel.getProjectorHandle();
            if (message.message == WM_KEYDOWN &&
                projectorHwnd != nullptr &&
                message.hwnd == projectorHwnd &&
                controlPanel.handleHotkey(message.wParam))
            {
                continue;
            }

            if (message.hwnd != projectorHwnd &&
                IsDialogMessageW(controlPanel.getHandle(), &message))
            {
                continue;
            }

            TranslateMessage(&message);
            DispatchMessageW(&message);
        }

        if (!running)
        {
            break;
        }

        if (controlPanel.isProjecting())
        {
            controlPanel.renderFrame();
        }
        else
        {
            WaitMessage();
        }
    }

    controlPanel.destroy();
    return static_cast<int>(message.wParam);
}

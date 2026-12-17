#include "ControlPanel.h"

#include <sstream>

namespace
{
std::wstring formatDisplayLabel(size_t index, const Display& display)
{
    std::wostringstream oss;
    oss << L"[" << index << L"] " << display.name
        << L" (" << display.width << L" x " << display.height << L")";
    if (display.isPrimary)
    {
        oss << L" [Primary]";
    }
    return oss.str();
}

std::wstring formatWindowLabel(const WindowInfo& info)
{
    std::wostringstream oss;
    oss << info.title << L"  —  " << info.processName;
    if (info.isMinimized)
    {
        oss << L" [Minimized]";
    }
    return oss.str();
}

const wchar_t* privacyModeName(PrivacyMode mode)
{
    switch (mode)
    {
        case PrivacyMode::Blackout:
            return L"Blackout";
        case PrivacyMode::Darkened:
            return L"Darkened";
        case PrivacyMode::BlurredBackdrop:
            return L"Blurred Backdrop";
    }
    return L"Blackout";
}
} // namespace

ControlPanel::ControlPanel() = default;

ControlPanel::~ControlPanel()
{
    destroy();
}

bool ControlPanel::create()
{
    destroy();

    const wchar_t CLASS_NAME[] = L"LumaireControlPanel";
    HINSTANCE instance = GetModuleHandleW(nullptr);

    WNDCLASSW windowClass{};
    windowClass.lpfnWndProc = ControlPanel::windowProcedure;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = CLASS_NAME;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);

    if (!RegisterClassW(&windowClass))
    {
        if (GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        {
            return false;
        }
    }

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT clientRect{ 0, 0, 540, 462 };
    AdjustWindowRectEx(&clientRect, style, FALSE, 0);

    const int windowWidth = clientRect.right - clientRect.left;
    const int windowHeight = clientRect.bottom - clientRect.top;

    windowHandle = CreateWindowExW(
        0,
        CLASS_NAME,
        L"Lumaire — Privacy Firewall",
        style,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        windowWidth,
        windowHeight,
        nullptr,
        nullptr,
        instance,
        this
    );

    return windowHandle != nullptr;
}

void ControlPanel::show()
{
    if (windowHandle != nullptr)
    {
        ShowWindow(windowHandle, SW_SHOW);
        UpdateWindow(windowHandle);
    }
}

void ControlPanel::destroy()
{
    stopProjection(nullptr);

    if (windowHandle != nullptr)
    {
        HWND handleToDestroy = windowHandle;
        windowHandle = nullptr;
        if (IsWindow(handleToDestroy))
        {
            DestroyWindow(handleToDestroy);
        }
    }

    if (uiFont != nullptr)
    {
        DeleteObject(uiFont);
        uiFont = nullptr;
    }
}

HWND ControlPanel::getHandle() const
{
    return windowHandle;
}

HWND ControlPanel::getProjectorHandle() const
{
    return projectorWindow.getHandle();
}

bool ControlPanel::isProjecting() const
{
    return projecting;
}

void ControlPanel::renderFrame()
{
    if (projecting)
    {
        renderer.renderFrame(captureEngine);
    }
}

bool ControlPanel::handleHotkey(WPARAM key)
{
    switch (key)
    {
        case '1':
            SendMessageW(privacyCombo, CB_SETCURSEL, 0, 0);
            applyPrivacySettings();
            return true;

        case '2':
            SendMessageW(privacyCombo, CB_SETCURSEL, 1, 0);
            applyPrivacySettings();
            return true;

        case '3':
            SendMessageW(privacyCombo, CB_SETCURSEL, 2, 0);
            applyPrivacySettings();
            return true;

        case 'B':
        {
            const LRESULT current = SendMessageW(privacyBlankCheck, BM_GETCHECK, 0, 0);
            SendMessageW(
                privacyBlankCheck,
                BM_SETCHECK,
                current == BST_CHECKED ? BST_UNCHECKED : BST_CHECKED,
                0
            );
            applyPrivacySettings();
            return true;
        }

        default:
            return false;
    }
}

void ControlPanel::createChildControls()
{
    HINSTANCE instance = GetModuleHandleW(nullptr);

    uiFont = CreateFontW(
        -15,
        0,
        0,
        0,
        FW_NORMAL,
        FALSE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS,
        L"Segoe UI"
    );

    auto applyFont = [this](HWND control)
    {
        if (control != nullptr && uiFont != nullptr)
        {
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont), TRUE);
        }
    };

    HWND displayLabel = CreateWindowExW(
        0, L"STATIC", L"1. Output Display (Projector)",
        WS_CHILD | WS_VISIBLE,
        16, 14, 412, 20,
        windowHandle, nullptr, instance, nullptr
    );
    applyFont(displayLabel);

    displayCombo = CreateWindowExW(
        0, L"COMBOBOX", nullptr,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        16, 38, 416, 220,
        windowHandle, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_DISPLAY_COMBO)),
        instance, nullptr
    );
    applyFont(displayCombo);

    refreshDisplaysButton = CreateWindowExW(
        0, L"BUTTON", L"Refresh",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        440, 37, 84, 26,
        windowHandle, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_REFRESH_DISPLAYS)),
        instance, nullptr
    );
    applyFont(refreshDisplaysButton);

    HWND windowLabel = CreateWindowExW(
        0, L"STATIC", L"2. Application Window to Project",
        WS_CHILD | WS_VISIBLE,
        16, 76, 412, 20,
        windowHandle, nullptr, instance, nullptr
    );
    applyFont(windowLabel);

    windowList = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"LISTBOX", nullptr,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
        16, 100, 416, 174,
        windowHandle, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_WINDOW_LIST)),
        instance, nullptr
    );
    applyFont(windowList);

    refreshWindowsButton = CreateWindowExW(
        0, L"BUTTON", L"Refresh",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        440, 100, 84, 26,
        windowHandle, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_REFRESH_WINDOWS)),
        instance, nullptr
    );
    applyFont(refreshWindowsButton);

    HWND privacyLabel = CreateWindowExW(
        0, L"STATIC", L"3. Privacy Background Mode",
        WS_CHILD | WS_VISIBLE,
        16, 286, 250, 20,
        windowHandle, nullptr, instance, nullptr
    );
    applyFont(privacyLabel);

    privacyCombo = CreateWindowExW(
        0, L"COMBOBOX", nullptr,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        16, 310, 248, 160,
        windowHandle, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_PRIVACY_COMBO)),
        instance, nullptr
    );
    applyFont(privacyCombo);
    SendMessageW(privacyCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Blackout (Pure Black)"));
    SendMessageW(privacyCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Darkened Backdrop"));
    SendMessageW(privacyCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Blurred Backdrop"));
    SendMessageW(privacyCombo, CB_SETCURSEL, 0, 0);

    privacyBlankCheck = CreateWindowExW(
        0, L"BUTTON", L"Blank Output (Hide All)",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        282, 312, 242, 24,
        windowHandle, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_PRIVACY_BLANK)),
        instance, nullptr
    );
    applyFont(privacyBlankCheck);

    startButton = CreateWindowExW(
        0, L"BUTTON", L"Start Projection",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
        16, 354, 248, 38,
        windowHandle, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_START_BUTTON)),
        instance, nullptr
    );
    applyFont(startButton);

    stopButton = CreateWindowExW(
        0, L"BUTTON", L"Stop Projection",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        276, 354, 248, 38,
        windowHandle, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_STOP_BUTTON)),
        instance, nullptr
    );
    applyFont(stopButton);

    statusText = CreateWindowExW(
        0, L"STATIC", L"Ready.",
        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX,
        16, 404, 508, 44,
        windowHandle, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_STATUS_TEXT)),
        instance, nullptr
    );
    applyFont(statusText);
}

void ControlPanel::refreshDisplays()
{
    displayManager.detectDisplays();
    SendMessageW(displayCombo, CB_RESETCONTENT, 0, 0);

    const auto& displays = displayManager.getDisplays();
    for (size_t i = 0; i < displays.size(); ++i)
    {
        const std::wstring label = formatDisplayLabel(i, displays[i]);
        SendMessageW(displayCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
    }

    if (displayManager.hasDisplays())
    {
        const size_t defaultIndex = displayManager.getDefaultDisplayIndex();
        displayManager.selectDisplay(defaultIndex);
        SendMessageW(displayCombo, CB_SETCURSEL, static_cast<WPARAM>(defaultIndex), 0);
    }

    updateControlStates();
}

void ControlPanel::refreshWindows()
{
    HWND previousHandle = nullptr;
    if (windowManager.hasWindows())
    {
        const LRESULT curSel = SendMessageW(windowList, LB_GETCURSEL, 0, 0);
        if (curSel != LB_ERR && static_cast<size_t>(curSel) < windowManager.getWindowCount())
        {
            previousHandle = windowManager.getWindows()[static_cast<size_t>(curSel)].handle;
        }
    }

    windowManager.detectWindows();
    SendMessageW(windowList, LB_RESETCONTENT, 0, 0);

    const auto& windows = windowManager.getWindows();
    size_t indexToSelect = 0;
    for (size_t i = 0; i < windows.size(); ++i)
    {
        const std::wstring label = formatWindowLabel(windows[i]);
        SendMessageW(windowList, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        if (previousHandle != nullptr && windows[i].handle == previousHandle)
        {
            indexToSelect = i;
        }
    }

    if (windowManager.hasWindows())
    {
        windowManager.selectWindow(indexToSelect);
        SendMessageW(windowList, LB_SETCURSEL, static_cast<WPARAM>(indexToSelect), 0);
    }

    updateControlStates();
}

void ControlPanel::startProjection()
{
    if (projecting)
    {
        stopProjection(nullptr);
    }

    const LRESULT displayIndex = SendMessageW(displayCombo, CB_GETCURSEL, 0, 0);
    if (displayIndex == CB_ERR || !displayManager.selectDisplay(static_cast<size_t>(displayIndex)))
    {
        setStatusText(L"Select a valid output display before starting.");
        return;
    }

    const LRESULT windowIndex = SendMessageW(windowList, LB_GETCURSEL, 0, 0);
    if (windowIndex == CB_ERR || !windowManager.selectWindow(static_cast<size_t>(windowIndex)))
    {
        setStatusText(L"Select an application window to project.");
        return;
    }

    const Display& display = displayManager.getSelectedDisplay();
    const WindowInfo& sourceWindow = windowManager.getSelectedWindow();

    if (!IsWindow(sourceWindow.handle))
    {
        setStatusText(L"Selected window is no longer open. Refreshing window list...");
        refreshWindows();
        return;
    }

    if (!captureEngine.start(sourceWindow.handle))
    {
        setStatusText(L"Failed to start Windows Graphics Capture for the selected window.");
        return;
    }

    if (!projectorWindow.create(
            L"Lumaire Projector",
            display.x,
            display.y,
            display.width,
            display.height,
            windowHandle,
            WM_APP_PROJECTOR_CLOSED))
    {
        captureEngine.stop();
        setStatusText(L"Failed to create projector output window.");
        return;
    }

    if (!renderer.initialize(
            captureEngine.getDevice(),
            projectorWindow.getHandle(),
            display.width,
            display.height))
    {
        projectorWindow.destroy();
        captureEngine.stop();
        setStatusText(L"Failed to initialize Direct3D 11 renderer.");
        return;
    }

    applyPrivacySettings();
    projectorWindow.show();

    projecting = true;
    loggedFirstFrame = false;
    loggedSourceClosed = false;
    lastMinimized = false;
    lastContentWidth = 0;
    lastContentHeight = 0;

    SetTimer(windowHandle, TIMER_STATUS_ID, 250, nullptr);
    updateControlStates();

    std::wostringstream oss;
    oss << L"Projecting \"" << sourceWindow.title << L"\" on " << display.name
        << L" (" << display.width << L" x " << display.height << L").";
    setStatusText(oss.str());
}

void ControlPanel::stopProjection(const wchar_t* reason)
{
    const bool wasProjecting = projecting || projectorWindow.isOpen();
    projecting = false;

    if (windowHandle != nullptr && IsWindow(windowHandle))
    {
        KillTimer(windowHandle, TIMER_STATUS_ID);
    }

    renderer.shutdown();
    projectorWindow.destroy();
    captureEngine.stop();

    if (windowHandle != nullptr && IsWindow(windowHandle))
    {
        updateControlStates();
        if (reason != nullptr)
        {
            setStatusText(reason);
        }
        else if (wasProjecting)
        {
            setStatusText(L"Projection stopped.");
        }
    }
}

void ControlPanel::applyPrivacySettings()
{
    const LRESULT modeIndex = SendMessageW(privacyCombo, CB_GETCURSEL, 0, 0);
    PrivacyMode mode = PrivacyMode::Blackout;
    if (modeIndex == 1)
    {
        mode = PrivacyMode::Darkened;
    }
    else if (modeIndex == 2)
    {
        mode = PrivacyMode::BlurredBackdrop;
    }

    const bool blanked =
        (SendMessageW(privacyBlankCheck, BM_GETCHECK, 0, 0) == BST_CHECKED);

    renderer.setPrivacyMode(mode);
    renderer.setPrivacyBlanked(blanked);

    if (projecting)
    {
        std::wostringstream oss;
        oss << L"Privacy mode: " << privacyModeName(mode);
        if (blanked)
        {
            oss << L" | Output BLANKED";
        }
        setStatusText(oss.str());
    }
}

void ControlPanel::updateControlStates()
{
    const bool canStart =
        !projecting &&
        displayManager.hasDisplays() &&
        windowManager.hasWindows() &&
        SendMessageW(displayCombo, CB_GETCURSEL, 0, 0) != CB_ERR &&
        SendMessageW(windowList, LB_GETCURSEL, 0, 0) != LB_ERR;

    EnableWindow(displayCombo, !projecting ? TRUE : FALSE);
    EnableWindow(refreshDisplaysButton, !projecting ? TRUE : FALSE);
    EnableWindow(windowList, !projecting ? TRUE : FALSE);
    EnableWindow(refreshWindowsButton, !projecting ? TRUE : FALSE);
    EnableWindow(startButton, canStart ? TRUE : FALSE);
    EnableWindow(stopButton, projecting ? TRUE : FALSE);
}

void ControlPanel::setStatusText(const std::wstring& text)
{
    if (statusText != nullptr)
    {
        SetWindowTextW(statusText, text.c_str());
    }
}

void ControlPanel::onStatusTimer()
{
    if (!projecting)
    {
        return;
    }

    if (!projectorWindow.isOpen())
    {
        stopProjection(L"Projection stopped (projector window closed).");
        return;
    }

    const CaptureStats stats = captureEngine.getStats();

    if (stats.targetClosed && !loggedSourceClosed)
    {
        loggedSourceClosed = true;
        setStatusText(L"Source window was closed — projector blacked out. Click Stop Projection to pick another window.");
        return;
    }

    if (stats.targetMinimized != lastMinimized)
    {
        lastMinimized = stats.targetMinimized;
        if (lastMinimized)
        {
            setStatusText(L"Source window minimized — projector blacked out for privacy.");
            return;
        }
    }

    if (!stats.targetMinimized && !stats.targetClosed && stats.frameCount > 0)
    {
        if (!loggedFirstFrame || stats.width != lastContentWidth || stats.height != lastContentHeight)
        {
            loggedFirstFrame = true;
            lastContentWidth = stats.width;
            lastContentHeight = stats.height;

            std::wostringstream oss;
            oss << L"Live projection (" << stats.width << L" x " << stats.height
                << L") — Privacy: " << privacyModeName(renderer.getPrivacyMode());
            if (renderer.isPrivacyBlanked())
            {
                oss << L" (BLANKED)";
            }
            setStatusText(oss.str());
        }
    }
}

LRESULT ControlPanel::handleMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
        case WM_CREATE:
            createChildControls();
            refreshDisplays();
            refreshWindows();
            if (!displayManager.hasDisplays())
            {
                setStatusText(L"No displays detected.");
            }
            else if (!windowManager.hasWindows())
            {
                setStatusText(L"No selectable application windows found. Open an app and click Refresh.");
            }
            else
            {
                setStatusText(L"Ready — Select an output display and source window, then click Start Projection.");
            }
            return 0;

        case WM_CTLCOLORSTATIC:
        {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetBkColor(hdc, GetSysColor(COLOR_WINDOW));
            SetTextColor(hdc, GetSysColor(COLOR_WINDOWTEXT));
            return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
        }

        case WM_COMMAND:
        {
            const int controlId = LOWORD(wParam);
            const int notifyCode = HIWORD(wParam);

            switch (controlId)
            {
                case ID_REFRESH_DISPLAYS:
                    refreshDisplays();
                    return 0;

                case ID_REFRESH_WINDOWS:
                    refreshWindows();
                    return 0;

                case ID_DISPLAY_COMBO:
                case ID_WINDOW_LIST:
                    if (notifyCode == CBN_SELCHANGE || notifyCode == LBN_SELCHANGE)
                    {
                        updateControlStates();
                    }
                    else if (controlId == ID_WINDOW_LIST && notifyCode == LBN_DBLCLK && !projecting)
                    {
                        PostMessageW(windowHandle, WM_APP_START_PROJECTION, 0, 0);
                    }
                    return 0;

                case ID_PRIVACY_COMBO:
                    if (notifyCode == CBN_SELCHANGE)
                    {
                        applyPrivacySettings();
                    }
                    return 0;

                case ID_PRIVACY_BLANK:
                    applyPrivacySettings();
                    return 0;

                case ID_START_BUTTON:
                    PostMessageW(windowHandle, WM_APP_START_PROJECTION, 0, 0);
                    return 0;

                case ID_STOP_BUTTON:
                    PostMessageW(windowHandle, WM_APP_STOP_PROJECTION, 0, 0);
                    return 0;
            }
            break;
        }

        case WM_TIMER:
            if (wParam == TIMER_STATUS_ID)
            {
                onStatusTimer();
                return 0;
            }
            break;

        case WM_APP_PROJECTOR_CLOSED:
            if (projecting)
            {
                stopProjection(L"Projection stopped (projector window closed).");
            }
            return 0;

        case WM_APP_START_PROJECTION:
            startProjection();
            return 0;

        case WM_APP_STOP_PROJECTION:
            stopProjection(L"Projection stopped.");
            return 0;

        case WM_CLOSE:
            DestroyWindow(windowHandle);
            return 0;

        case WM_DESTROY:
            windowHandle = nullptr;
            stopProjection(nullptr);
            if (uiFont != nullptr)
            {
                DeleteObject(uiFont);
                uiFont = nullptr;
            }
            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcW(windowHandle, message, wParam, lParam);
}

LRESULT CALLBACK ControlPanel::windowProcedure(
    HWND window,
    UINT message,
    WPARAM wParam,
    LPARAM lParam
)
{
    if (message == WM_NCCREATE)
    {
        const auto* createStruct = reinterpret_cast<CREATESTRUCTW*>(lParam);
        auto* self = static_cast<ControlPanel*>(createStruct->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        if (self != nullptr)
        {
            self->windowHandle = window;
        }
        return DefWindowProcW(window, message, wParam, lParam);
    }

    auto* self = reinterpret_cast<ControlPanel*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (self != nullptr)
    {
        return self->handleMessage(message, wParam, lParam);
    }

    return DefWindowProcW(window, message, wParam, lParam);
}

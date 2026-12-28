#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <windowsx.h>

#include <cwchar>
#include <string>

#include "filter.h"
#include "grain.h"
#include "settings.h"

namespace {

constexpr UINT kTrayMessage = WM_APP + 1;
constexpr int kHotKey = 1;
enum { kMenuSettings = 100, kMenuExit };

ScreenFilter g_filter;
GrainOverlay g_overlay;
Settings g_settings;
std::filesystem::path g_dir;
bool g_on = false;
HWND g_main, g_dialog, g_warmth, g_grain, g_warmthLabel, g_grainLabel;
UINT g_taskbarCreated;

void tray(DWORD action, const wchar_t* info = nullptr) {
    NOTIFYICONDATAW n{sizeof(n)};
    n.hWnd = g_main;
    n.uID = 1;
    n.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    n.uCallbackMessage = kTrayMessage;
    n.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wcscpy_s(n.szTip, g_on ? L"E-ink: on" : L"E-ink: off");
    if (info) {
        n.uFlags |= NIF_INFO;
        wcscpy_s(n.szInfoTitle, L"E-ink");
        wcscpy_s(n.szInfo, info);
    }
    Shell_NotifyIconW(action, &n);
    if (action == NIM_ADD) {
        n.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &n);
    }
}

// One rule: whenever the colour cannot be set, the filter goes off completely and the user is told.
bool applyColor(int grain) {
    const ApplyResult result = g_filter.apply(buildMatrix(g_settings.warmth, grain));
    if (result == ApplyResult::Ok) return true;
    g_overlay.hide();
    g_filter.restore();  // leaves another program's matrix alone
    g_on = false;
    tray(NIM_MODIFY, result == ApplyResult::Foreign
                         ? L"Another app is changing the screen color. Close it and try again."
                         : L"Could not change the screen color.");
    return false;
}

bool applyFilter() {
    if (!applyColor(g_settings.grain)) return false;
    return g_overlay.show(g_settings.grain) || applyColor(0);  // no grain, so nothing to compensate for
}

void turnOff() {
    if (!g_on) return;
    g_overlay.hide();
    g_on = !g_filter.restore();
    tray(NIM_MODIFY, g_on ? L"Could not change the screen color." : nullptr);
}

void toggle() {
    if (g_on) {
        turnOff();
    } else if (applyFilter()) {
        g_on = true;
        tray(NIM_MODIFY);
    }
}

int trackPos(HWND trackbar) { return static_cast<int>(SendMessageW(trackbar, TBM_GETPOS, 0, 0)); }

void showValues() {
    SetWindowTextW(g_warmthLabel, (L"Warmth: " + std::to_wstring(trackPos(g_warmth))).c_str());
    SetWindowTextW(g_grainLabel, (L"Grain: " + std::to_wstring(trackPos(g_grain))).c_str());
}

LRESULT CALLBACK dialogProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_HSCROLL:
        showValues();
        if (reinterpret_cast<HWND>(lp) == g_warmth) {
            g_settings.warmth = trackPos(g_warmth);
            if (g_on) applyColor(g_overlay.windows().empty() ? 0 : g_settings.grain);
        } else if (LOWORD(wp) != TB_THUMBTRACK && g_settings.grain != trackPos(g_grain)) {
            g_settings.grain = trackPos(g_grain);  // rebuilding the noise is slow, so not while dragging
            if (g_on) applyFilter();
        }
        return 0;
    case WM_CTLCOLORSTATIC:
        SetBkMode(reinterpret_cast<HDC>(wp), TRANSPARENT);
        return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        saveSettings(g_dir, g_settings);
        g_dialog = nullptr;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void openSettings() {
    if (g_dialog) {
        ShowWindow(g_dialog, SW_RESTORE);
        SetForegroundWindow(g_dialog);
        return;
    }
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSW wc{};
    wc.lpfnWndProc = dialogProc;
    wc.hInstance = instance;
    wc.lpszClassName = L"EInkSettings";
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    RegisterClassW(&wc);
    constexpr DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    g_dialog = CreateWindowExW(0, wc.lpszClassName, L"Settings", style, CW_USEDEFAULT, CW_USEDEFAULT, 0, 0, nullptr,
                               nullptr, instance, nullptr);
    if (!g_dialog) return;

    // shortcut: sized for the monitor it opens on; handle WM_DPICHANGED if dragging between scales matters.
    const UINT dpi = GetDpiForWindow(g_dialog);
    auto dp = [dpi](int v) { return MulDiv(v, dpi, 96); };
    RECT rc{0, 0, dp(420), dp(245)};
    AdjustWindowRectExForDpi(&rc, style, FALSE, 0, dpi);
    SetWindowPos(g_dialog, nullptr, 0, 0, rc.right - rc.left, rc.bottom - rc.top, SWP_NOMOVE | SWP_NOZORDER);

    static HFONT font = nullptr;
    if (font) DeleteObject(font);
    font = CreateFontW(-dp(15), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Segoe UI");
    auto child = [&](const wchar_t* cls, const wchar_t* text, DWORD childStyle, int id, int x, int y, int w, int h) {
        HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | childStyle, dp(x), dp(y), dp(w), dp(h),
                                 g_dialog, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance, nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        return c;
    };
    // Each label precedes its trackbar so screen readers name the trackbar after it.
    auto slider = [&](HWND& label, int y, int max, int value) {
        label = child(L"STATIC", L"", 0, 0, 20, y + 6, 95, 22);
        HWND bar = child(TRACKBAR_CLASSW, L"", TBS_HORZ | WS_TABSTOP, 0, 120, y, 280, 34);
        SendMessageW(bar, TBM_SETRANGE, TRUE, MAKELPARAM(0, max));
        SendMessageW(bar, TBM_SETPOS, TRUE, value);
        return bar;
    };
    g_warmth = slider(g_warmthLabel, 15, 100, g_settings.warmth);
    g_grain = slider(g_grainLabel, 60, 24, g_settings.grain);
    showValues();
    child(L"STATIC",
          L"For the closest match to paper, hold an e-reader or a sheet of white paper next to the monitor, then "
          L"lower the monitor's brightness with its own buttons until both look equally bright.",
          0, 0, 20, 110, 380, 85);
    child(L"BUTTON", L"Close", BS_DEFPUSHBUTTON | WS_TABSTOP, IDOK, 300, 202, 100, 30);

    g_settings.guideShown = true;
    ShowWindow(g_dialog, SW_SHOW);
    SetForegroundWindow(g_dialog);
    SetFocus(g_warmth);
}

void showMenu(int x, int y) {
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, kMenuSettings, L"Settings");
    AppendMenuW(menu, MF_STRING, kMenuExit, L"Exit");
    SetForegroundWindow(g_main);  // otherwise the menu does not close on an outside click
    const int chosen = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, x, y, 0, g_main, nullptr);
    PostMessageW(g_main, WM_NULL, 0, 0);
    DestroyMenu(menu);
    if (chosen == kMenuSettings) openSettings();
    if (chosen == kMenuExit) DestroyWindow(g_main);
}

LRESULT CALLBACK mainProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == g_taskbarCreated && g_taskbarCreated) {  // Explorer restarted
        tray(NIM_ADD);
        return 0;
    }
    switch (msg) {
    case kTrayMessage:
        if (LOWORD(lp) == NIN_SELECT || LOWORD(lp) == NIN_KEYSELECT) toggle();
        if (LOWORD(lp) == WM_CONTEXTMENU) showMenu(GET_X_LPARAM(wp), GET_Y_LPARAM(wp));
        return 0;
    case WM_HOTKEY:
        toggle();
        return 0;
    case WM_DISPLAYCHANGE:
        if (g_on) applyFilter();
        return 0;
    case WM_ENDSESSION:
        if (wp) {
            turnOff();
            saveSettings(g_dir, g_settings);
        }
        return 0;
    case WM_DESTROY:
        turnOff();
        saveSettings(g_dir, g_settings);
        tray(NIM_DELETE);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace

int WINAPI wWinMain(_In_ HINSTANCE instance, _In_opt_ HINSTANCE, _In_ PWSTR, _In_ int) {
    // Held until the process ends. Null means an elevated instance owns it.
    if (!CreateMutexW(nullptr, FALSE, L"Local\\EInkFilter") || GetLastError() == ERROR_ALREADY_EXISTS) return 0;

    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_BAR_CLASSES};
    InitCommonControlsEx(&icc);
    wchar_t appData[MAX_PATH]{};
    SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, appData);
    g_dir = std::filesystem::path(appData) / L"EInkFilter";
    g_settings = loadSettings(g_dir);

    if (!g_filter.init()) {
        MessageBoxW(nullptr, L"Could not change the screen color.", L"E-ink", MB_ICONERROR);
        return 1;
    }

    // A hidden top-level window, not HWND_MESSAGE: it has to receive WM_DISPLAYCHANGE.
    WNDCLASSW wc{};
    wc.lpfnWndProc = mainProc;
    wc.hInstance = instance;
    wc.lpszClassName = L"EInkFilter";
    RegisterClassW(&wc);
    g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    g_main = CreateWindowExW(0, wc.lpszClassName, L"E-ink", WS_OVERLAPPED, 0, 0, 0, 0, nullptr, nullptr, instance, nullptr);
    if (!g_main) return 1;

    tray(NIM_ADD);
    if (!RegisterHotKey(g_main, kHotKey, MOD_WIN | MOD_ALT | MOD_NOREPEAT, 'E'))
        tray(NIM_MODIFY, L"Win+Alt+E is used by another app. Click the tray icon to turn the filter on or off.");
    if (!g_settings.guideShown) openSettings();

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (g_dialog && IsDialogMessageW(g_dialog, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

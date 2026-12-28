#include "grain.h"

#include "color.h"

static HWND createWindow(const RECT& rc) {
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSW wc{};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = instance;
    wc.lpszClassName = L"EInkGrain";
    RegisterClassW(&wc);  // fails harmlessly once registered
    const HWND hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
                                wc.lpszClassName, L"", WS_POPUP, rc.left, rc.top, rc.right - rc.left,
                                      rc.bottom - rc.top, nullptr, nullptr, instance, nullptr);
    if (hwnd) SetWindowDisplayAffinity(hwnd, WDA_EXCLUDEFROMCAPTURE);  // optional: screenshots stay clean where supported
    return hwnd;
}

static bool paint(HWND hwnd, const RECT& rc, int grain) {
    const int w = rc.right - rc.left, h = rc.bottom - rc.top;
    BITMAPINFO bi{};
    bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB};
    void* bits = nullptr;
    const HDC screen = GetDC(nullptr);
    const HDC mem = CreateCompatibleDC(screen);
    const HBITMAP bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    BOOL ok = FALSE;
    if (mem && bmp) {
        const HGDIOBJ old = SelectObject(mem, bmp);
        DWORD* pixel = static_cast<DWORD*>(bits);
        for (uint8_t alpha : grainAlpha(w, h, grain, 1)) *pixel++ = static_cast<DWORD>(alpha) << 24;
        POINT position{rc.left, rc.top}, source{};
        SIZE size{w, h};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        ok = UpdateLayeredWindow(hwnd, screen, &position, &size, mem, &source, 0, &blend, ULW_ALPHA);
        SelectObject(mem, old);
    }
    if (bmp) DeleteObject(bmp);
    if (mem) DeleteDC(mem);
    ReleaseDC(nullptr, screen);
    return ok != FALSE;
}

static bool covers(const std::vector<HWND>& windows, const std::vector<RECT>& monitors) {
    if (windows.size() != monitors.size()) return false;
    for (size_t i = 0; i < windows.size(); ++i) {
        RECT rc{};
        if (!GetWindowRect(windows[i], &rc) || !EqualRect(&rc, &monitors[i])) return false;
    }
    return true;
}

bool GrainOverlay::show(int grain) {
    if (grain <= 0) {
        hide();
        return true;
    }
    std::vector<RECT> monitors;
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR, HDC, LPRECT rc, LPARAM list) -> BOOL {
        reinterpret_cast<std::vector<RECT>*>(list)->push_back(*rc);
        return TRUE;
    }, reinterpret_cast<LPARAM>(&monitors));
    // Windows that still fit are repainted in place: recreating them leaves a visible gap without grain.
    const bool reuse = covers(windows_, monitors);
    if (!reuse) hide();
    for (size_t i = 0; i < monitors.size(); ++i) {
        if (!reuse) {
            const HWND hwnd = createWindow(monitors[i]);
            if (!hwnd) {
                hide();
                return false;
            }
            windows_.push_back(hwnd);
        }
        if (!paint(windows_[i], monitors[i], grain)) {
            hide();
            return false;
        }
        if (!reuse) ShowWindow(windows_[i], SW_SHOWNOACTIVATE);
    }
    return !windows_.empty();
}

void GrainOverlay::hide() {
    for (HWND hwnd : windows_) DestroyWindow(hwnd);
    windows_.clear();
}

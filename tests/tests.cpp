#include "../src/color.h"
#include "../src/filter.h"
#include "../src/grain.h"
#include "../src/settings.h"

#include <windows.h>
#include <magnification.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <numeric>

static int failures = 0;

// Variadic so that braced values with commas can be written inline.
#define check(...) ((__VA_ARGS__) ? void() : void((++failures, printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__))))
#define checkNear(...) check(isNear(__VA_ARGS__))

using Color = std::array<float, 3>;

static Color apply(const Matrix& m, float r, float g, float b) {
    Color out{};
    for (int c = 0; c < 3; ++c) out[c] = r * m[0][c] + g * m[1][c] + b * m[2][c] + m[4][c];
    return out;
}

static bool isNear(float a, float b, float eps) { return std::abs(a - b) <= eps; }

static bool isNear(const Color& a, const Color& b, float eps) {
    return isNear(a[0], b[0], eps) && isNear(a[1], b[1], eps) && isNear(a[2], b[2], eps);
}

static double mean(const std::vector<uint8_t>& v) { return std::accumulate(v.begin(), v.end(), 0.0) / v.size(); }

static void testColor() {
    check(paperColor(0) == Rgb{225, 225, 225});
    check(paperColor(50) == Rgb{228, 225, 213});
    check(paperColor(100) == Rgb{232, 224, 200});

    Matrix m = buildMatrix(50, 0);
    checkNear(apply(m, 1, 1, 1), {228 / 255.f, 225 / 255.f, 213 / 255.f}, 1e-4f);
    checkNear(apply(m, 0, 0, 0), {63 / 255.f, 63 / 255.f, 63 / 255.f}, 1e-4f);
    checkNear(apply(m, 1, 0, 0)[0], 63 / 255.f + 0.299f * (228 - 63) / 255.f, 1e-4f);
    checkNear(apply(m, 0, 1, 0)[0], 63 / 255.f + 0.587f * (228 - 63) / 255.f, 1e-4f);
    checkNear(apply(m, 0, 0, 1)[0], 63 / 255.f + 0.114f * (228 - 63) / 255.f, 1e-4f);

    // mean grain does not shift the paper colour; ink is unchanged
    Matrix g = buildMatrix(50, 6);
    float w = 1 - 6 / 255.f;
    checkNear(apply(g, w, w, w), {228 / 255.f, 225 / 255.f, 213 / 255.f}, 1e-4f);
    checkNear(apply(g, 0, 0, 0), {63 / 255.f, 63 / 255.f, 63 / 255.f}, 1e-4f);

    for (int warmth = 0; warmth <= 100; ++warmth)  // no highlight clipping
        for (float c : apply(buildMatrix(warmth, 24), 1, 1, 1)) check(c <= 1.0f);

    auto a = grainAlpha(1920, 1080, 6, 1);
    check(a.size() == 1920u * 1080u);
    check(*std::max_element(a.begin(), a.end()) == 12);
    check(std::abs(mean(a) - 6.0) < 0.05);
    check(a == grainAlpha(1920, 1080, 6, 1));
    check(mean(grainAlpha(64, 64, 0, 1)) == 0);
}

static void write(const std::filesystem::path& file, const char* text) { std::ofstream(file, std::ios::binary) << text; }

static void testSettings(const std::filesystem::path& root) {
    const auto emptyDir = root / "empty", dir = root / "settings";
    std::filesystem::create_directories(emptyDir);

    check(loadSettings(emptyDir) == Settings{});
    check(saveSettings(dir, {30, 0, true}));
    check(loadSettings(dir) == Settings{30, 0, true});
    write(dir / "settings.ini", "[app]\nwarmth=999\ngrain=-4\n");
    check(loadSettings(dir) == Settings{100, 0, false});  // clamped
    write(dir / "settings.ini", "[app]\ngrain=999\n");
    check(loadSettings(dir) == Settings{60, 24, false});
    write(dir / "settings.ini", "\x01\x02 rác");
    check(loadSettings(dir) == Settings{});
}

// ---- everything below changes the screen and only runs with --screen ----

static Matrix current() {
    MAGCOLOREFFECT effect{};
    check(MagGetFullscreenColorEffect(&effect));
    Matrix m;
    std::memcpy(&m, &effect, sizeof(m));
    return m;
}

static void setRaw(const Matrix& m) {
    MAGCOLOREFFECT effect;
    std::memcpy(&effect, &m, sizeof(effect));
    check(MagSetFullscreenColorEffect(&effect));
}

static void testFilter() {
    ScreenFilter f;
    check(f.init());
    if (!sameMatrix(current(), identityMatrix())) {  // someone else's filter: leave it alone
        check(!"screen colour is already changed by another program");
        return;
    }
    const Matrix A = buildMatrix(0, 0), B = buildMatrix(100, 0);
    Matrix X = identityMatrix();
    X[0][0] = X[1][1] = X[2][2] = 0.8f;

    // apply, then restore
    check(f.apply(A) == ApplyResult::Ok);
    check(sameMatrix(current(), A));
    Sleep(1000);
    check(f.apply(B) == ApplyResult::Ok);
    check(sameMatrix(current(), B));
    Sleep(1000);
    check(f.restore() && sameMatrix(current(), identityMatrix()));
    // a foreign matrix is left alone
    if (!sameMatrix(current(), identityMatrix())) return;  // never write over someone else's
    setRaw(X);
    check(f.apply(A) == ApplyResult::Foreign);
    check(f.restore() && sameMatrix(current(), X));
    setRaw(identityMatrix());
    // also when it replaced ours after we applied
    const bool applied = f.apply(A) == ApplyResult::Ok;
    check(applied);
    if (!applied) return;
    setRaw(X);
    check(f.restore() && sameMatrix(current(), X));
    setRaw(identityMatrix());
}

static void testGrain() {
    GrainOverlay g;
    check(g.show(6));
    check(g.windows().size() == static_cast<size_t>(GetSystemMetrics(SM_CMONITORS)));
    Sleep(1000);
    for (HWND h : g.windows()) {
        RECT window{};
        check(GetWindowRect(h, &window));
        MONITORINFO monitor{sizeof(monitor)};
        check(GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONULL), &monitor));
        check(EqualRect(&window, &monitor.rcMonitor));  // physical pixels, full coverage
        const POINT center{(window.left + window.right) / 2, (window.top + window.bottom) / 2};
        check(WindowFromPoint(center) != h);  // click-through
        check(GetForegroundWindow() != h);
    }
    const auto old = g.windows();
    check(g.show(3));
    check(g.windows() == old);  // repainted in place, so no flash
    for (HWND h : old) check(IsWindow(h));
    check(g.show(0) && g.windows().empty());
    for (HWND h : old) check(!IsWindow(h));  // no leftover windows
}

int main(int argc, char** argv) {
    const auto temp = std::filesystem::temp_directory_path() / ("eink-tests-" + std::to_string(GetCurrentProcessId()));
    testColor();
    testSettings(temp);
    std::filesystem::remove_all(temp);
    if (argc > 1 && std::strcmp(argv[1], "--screen") == 0) {
        testFilter();
        testGrain();
    }
    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("all tests passed\n");
    return 0;
}

#include "../src/color.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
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

int main() {
    testColor();
    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("all tests passed\n");
    return 0;
}

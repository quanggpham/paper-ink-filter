#include "color.h"

#include <cmath>
#include <random>

Rgb paperColor(int warmth) {
    auto mix = [warmth](int to) { return 225 + (to - 225) * warmth / 100; };
    return {mix(232), mix(224), mix(200)};
}

Matrix identityMatrix() {
    Matrix m{};
    for (int i = 0; i < 5; ++i) m[i][i] = 1;
    return m;
}

Matrix buildMatrix(int warmth, int grain) {
    const Rgb paper = paperColor(warmth);
    const int target[3] = {paper.r, paper.g, paper.b};
    const float weight[3] = {0.299f, 0.587f, 0.114f};
    const float ink = 63 / 255.f;
    Matrix m{};
    for (int c = 0; c < 3; ++c) {
        // The grain layer sits under the matrix and darkens by grain/255 on average.
        const float scale = (target[c] / 255.f - ink) / (1 - grain / 255.f);
        for (int r = 0; r < 3; ++r) m[r][c] = weight[r] * scale;
        m[4][c] = ink;
    }
    m[3][3] = m[4][4] = 1;
    return m;
}

bool sameMatrix(const Matrix& a, const Matrix& b) {
    for (int r = 0; r < 5; ++r)
        for (int c = 0; c < 5; ++c)
            if (std::abs(a[r][c] - b[r][c]) > 1e-4f) return false;
    return true;
}

std::vector<uint8_t> grainAlpha(int width, int height, int grain, uint32_t seed) {
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> dist(0, 2 * grain);
    std::vector<uint8_t> alpha(static_cast<size_t>(width) * height);
    for (uint8_t& a : alpha) a = static_cast<uint8_t>(dist(rng));
    return alpha;
}

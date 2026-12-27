#pragma once
#include <array>
#include <cstdint>
#include <vector>

struct Rgb {
    int r, g, b;
    bool operator==(const Rgb&) const = default;
};

// [input][output]; row 4 is the constant added to each channel.
using Matrix = std::array<std::array<float, 5>, 5>;

Rgb paperColor(int warmth);
Matrix identityMatrix();
Matrix buildMatrix(int warmth, int grain);
bool sameMatrix(const Matrix& a, const Matrix& b);
std::vector<uint8_t> grainAlpha(int width, int height, int grain, uint32_t seed);

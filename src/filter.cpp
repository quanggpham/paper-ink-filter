#include "filter.h"

#include <windows.h>
#include <magnification.h>

#include <cstring>

static_assert(sizeof(Matrix) == sizeof(MAGCOLOREFFECT));

static bool read(Matrix& m) {
    MAGCOLOREFFECT effect{};
    if (!MagGetFullscreenColorEffect(&effect)) return false;
    std::memcpy(&m, &effect, sizeof(m));
    return true;
}

static bool write(const Matrix& m) {
    MAGCOLOREFFECT effect;
    std::memcpy(&effect, &m, sizeof(effect));
    return MagSetFullscreenColorEffect(&effect) != 0;
}

ScreenFilter::~ScreenFilter() {
    if (!initialized_) return;
    restore();
    MagUninitialize();
}

bool ScreenFilter::init() {
    initialized_ = MagInitialize() != 0;
    return initialized_;
}

ApplyResult ScreenFilter::apply(const Matrix& m) {
    Matrix now;
    if (!read(now)) return ApplyResult::Failed;
    if (!sameMatrix(now, identityMatrix()) && !(applied_ && sameMatrix(now, *applied_))) return ApplyResult::Foreign;
    if (!write(m)) return ApplyResult::Failed;
    applied_ = m;
    return ApplyResult::Ok;
}

bool ScreenFilter::restore() {
    if (!applied_) return true;
    Matrix now;
    if (!read(now)) return false;
    if (sameMatrix(now, *applied_) && !write(identityMatrix())) return false;
    applied_.reset();
    return true;
}

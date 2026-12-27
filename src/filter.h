#pragma once
#include <optional>

#include "color.h"

enum class ApplyResult { Ok, Foreign, Failed };

// The full-screen colour matrix. Never overwrites one set by another program.
class ScreenFilter {
public:
    ~ScreenFilter();
    bool init();
    ApplyResult apply(const Matrix& m);
    bool restore();

private:
    bool initialized_ = false;
    std::optional<Matrix> applied_;
};

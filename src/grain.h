#pragma once
#include <windows.h>

#include <vector>

// One static, click-through window of black grain per monitor.
class GrainOverlay {
public:
    ~GrainOverlay() { hide(); }
    bool show(int grain);
    void hide();
    const std::vector<HWND>& windows() const { return windows_; }

private:
    std::vector<HWND> windows_;
};

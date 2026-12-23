#pragma once

#include <functional>
#include <string>
#include <vector>

namespace tm_linux {

struct MacosMenubarItem {
    std::string label;
    std::string value;
};

// Native macOS menu bar (NSStatusItem) integration.
// On non-Apple platforms all methods are safe no-ops.
class MacosMenubarHelper {
public:
    MacosMenubarHelper();
    ~MacosMenubarHelper();

    MacosMenubarHelper(const MacosMenubarHelper&) = delete;
    MacosMenubarHelper& operator=(const MacosMenubarHelper&) = delete;

    static bool IsSupported();

    void SetVisible(bool visible);
    bool IsVisible() const;

    void UpdateDisplay(const std::vector<MacosMenubarItem>& items, bool horizontal,
                       const std::string& tooltip);

    void SetClickCallback(std::function<void(bool right_click)> callback);

private:
    struct Impl;
    Impl* impl_ = nullptr;
};

}  // namespace tm_linux

#include "platform/macos_menubar_helper.h"

#ifndef __APPLE__

namespace tm_linux {

struct MacosMenubarHelper::Impl {};

MacosMenubarHelper::MacosMenubarHelper() = default;
MacosMenubarHelper::~MacosMenubarHelper() = default;

bool MacosMenubarHelper::IsSupported() {
    return false;
}

void MacosMenubarHelper::SetVisible(bool /*visible*/) {}

bool MacosMenubarHelper::IsVisible() const {
    return false;
}

void MacosMenubarHelper::UpdateDisplay(const std::vector<MacosMenubarItem>& /*items*/,
                                       bool /*horizontal*/, const std::string& /*tooltip*/) {}

void MacosMenubarHelper::SetClickCallback(std::function<void(bool right_click)> /*callback*/) {}

}  // namespace tm_linux

#endif  // !__APPLE__

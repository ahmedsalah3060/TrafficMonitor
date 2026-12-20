#include "platform/hotkey_manager.h"

#ifndef __APPLE__
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QSocketNotifier>
#endif

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <vector>

#ifndef __APPLE__
#include <X11/Xlib.h>
#include <X11/keysym.h>
#endif

namespace tm_linux {

namespace {

std::string Trim(const std::string& s) {
    std::size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    std::size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string ToLower(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return s;
}

bool IsFunctionKeyName(const std::string& low_key) {
    if (low_key.size() < 2 || low_key[0] != 'f') {
        return false;
    }
    for (std::size_t i = 1; i < low_key.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(low_key[i]))) {
            return false;
        }
    }
    try {
        const int num = std::stoi(low_key.substr(1));
        return num >= 1 && num <= 24;
    } catch (...) {
        return false;
    }
}

std::string NormalizeKeyName(const std::string& raw) {
    const std::string t = Trim(raw);
    if (t.empty()) {
        return {};
    }
    if (t.size() == 1 && std::isalnum(static_cast<unsigned char>(t[0]))) {
        return std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(t[0]))));
    }
    const std::string low = ToLower(t);
    if (IsFunctionKeyName(low)) {
        return "F" + low.substr(1);
    }
    if (low == "space") return "space";
    if (low == "tab") return "Tab";
    if (low == "return" || low == "enter") return "Return";
    if (low == "esc" || low == "escape") return "Escape";
    if (low == "home") return "Home";
    if (low == "end") return "End";
    if (low == "pgup" || low == "pageup") return "Prior";
    if (low == "pgdown" || low == "pagedown") return "Next";
    if (low == "insert" || low == "ins") return "Insert";
    if (low == "delete" || low == "del") return "Delete";
    if (low == "up") return "Up";
    if (low == "down") return "Down";
    if (low == "left") return "Left";
    if (low == "right") return "Right";
    return {};
}

#ifndef __APPLE__
bool g_x11_grab_error = false;

int HandleX11GrabError(Display* /*dpy*/, XErrorEvent* /*ev*/) {
    g_x11_grab_error = true;
    return 0;
}

struct X11Binding {
    HotkeyAction action;
    KeyCode keycode = 0;
    unsigned int modifiers = 0;
};
#endif

}  // namespace

bool ParseHotkeySpec(const std::string& spec, ParsedHotkey& out) {
    out = ParsedHotkey{};
    const std::string trimmed = Trim(spec);
    if (trimmed.empty()) {
        return false;
    }

    std::stringstream ss(trimmed);
    std::string token;
    std::vector<std::string> parts;
    while (std::getline(ss, token, '+')) {
        const std::string t = Trim(token);
        if (!t.empty()) {
            parts.push_back(t);
        }
    }
    if (parts.empty()) {
        return false;
    }

    for (std::size_t i = 0; i + 1 < parts.size(); ++i) {
        const std::string low = ToLower(parts[i]);
        if (low == "ctrl" || low == "control") {
            out.ctrl = true;
        } else if (low == "alt") {
            out.alt = true;
        } else if (low == "shift") {
            out.shift = true;
        } else if (low == "meta" || low == "super" || low == "win") {
            out.meta = true;
        } else {
            return false;
        }
    }

    out.key = NormalizeKeyName(parts.back());
    if (out.key.empty()) {
        return false;
    }

    const bool has_mod = out.ctrl || out.alt || out.shift || out.meta;
    if (!has_mod && !IsFunctionKeyName(ToLower(out.key))) {
        return false;
    }
    return true;
}

#ifdef __APPLE__

struct HotkeyManager::Impl {};

HotkeyManager::HotkeyManager(QObject* parent) : QObject(parent), impl_(std::make_unique<Impl>()) {}

HotkeyManager::~HotkeyManager() {
    UnregisterAll();
}

bool HotkeyManager::IsX11Active() const {
    return false;
}

bool HotkeyManager::IsWaylandPortalAvailable() const {
    return false;
}

bool HotkeyManager::RegisterAction(HotkeyAction /*action*/, const std::string& spec) {
    ParsedHotkey parsed;
    if (!ParseHotkeySpec(spec, parsed)) {
        return false;
    }
    return false;
}

void HotkeyManager::UnregisterAll() {}

void HotkeyManager::PollX11Events() {}

#else

struct HotkeyManager::Impl {
    Display* display = nullptr;
    QSocketNotifier* notifier = nullptr;
    std::vector<X11Binding> bindings;
    bool wayland_portal_available = false;

    ~Impl() {
        if (notifier) {
            notifier->setEnabled(false);
            delete notifier;
            notifier = nullptr;
        }
        if (display) {
            XCloseDisplay(display);
            display = nullptr;
        }
    }
};

HotkeyManager::HotkeyManager(QObject* parent) : QObject(parent), impl_(std::make_unique<Impl>()) {
    const char* session_type = std::getenv("XDG_SESSION_TYPE");
    const char* display_env = std::getenv("DISPLAY");
    const bool is_wayland =
        (session_type != nullptr && std::strcmp(session_type, "wayland") == 0);

    if (is_wayland) {
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (bus.isConnected() && bus.interface() &&
            bus.interface()->isServiceRegistered(
                QStringLiteral("org.freedesktop.portal.Desktop"))) {
            impl_->wayland_portal_available = true;
        }
    }

    if (display_env != nullptr && display_env[0] != '\0') {
        impl_->display = XOpenDisplay(nullptr);
        if (impl_->display) {
            const int fd = ConnectionNumber(impl_->display);
            impl_->notifier = new QSocketNotifier(fd, QSocketNotifier::Read);
            connect(impl_->notifier, &QSocketNotifier::activated, this,
                    &HotkeyManager::PollX11Events);
        }
    }
}

HotkeyManager::~HotkeyManager() {
    UnregisterAll();
}

bool HotkeyManager::IsX11Active() const {
    return impl_ && impl_->display != nullptr;
}

bool HotkeyManager::IsWaylandPortalAvailable() const {
    return impl_ && impl_->wayland_portal_available;
}

bool HotkeyManager::RegisterAction(HotkeyAction action, const std::string& spec) {
    ParsedHotkey parsed;
    if (!ParseHotkeySpec(spec, parsed)) {
        return false;
    }
    if (!IsX11Active()) {
        return false;
    }

    const KeySym keysym = XStringToKeysym(parsed.key.c_str());
    if (keysym == NoSymbol) {
        return false;
    }
    const KeyCode keycode = XKeysymToKeycode(impl_->display, keysym);
    if (keycode == 0) {
        return false;
    }

    unsigned int mods = 0;
    if (parsed.ctrl) mods |= ControlMask;
    if (parsed.alt) mods |= Mod1Mask;
    if (parsed.shift) mods |= ShiftMask;
    if (parsed.meta) mods |= Mod4Mask;

    Window root = DefaultRootWindow(impl_->display);
    const unsigned int lock_variants[] = {0u, LockMask, Mod2Mask, LockMask | Mod2Mask};

    g_x11_grab_error = false;
    auto prev_handler = XSetErrorHandler(HandleX11GrabError);
    for (unsigned int lock_mask : lock_variants) {
        XGrabKey(impl_->display, keycode, mods | lock_mask, root, False, GrabModeAsync,
                 GrabModeAsync);
    }
    XSync(impl_->display, False);
    XSetErrorHandler(prev_handler);

    if (g_x11_grab_error) {
        for (unsigned int lock_mask : lock_variants) {
            XUngrabKey(impl_->display, keycode, mods | lock_mask, root);
        }
        XSync(impl_->display, False);
        return false;
    }

    impl_->bindings.push_back(X11Binding{action, keycode, mods});
    return true;
}

void HotkeyManager::UnregisterAll() {
    if (!IsX11Active()) {
        impl_->bindings.clear();
        return;
    }
    Window root = DefaultRootWindow(impl_->display);
    const unsigned int lock_variants[] = {0u, LockMask, Mod2Mask, LockMask | Mod2Mask};
    for (const auto& b : impl_->bindings) {
        for (unsigned int lock_mask : lock_variants) {
            XUngrabKey(impl_->display, b.keycode, b.modifiers | lock_mask, root);
        }
    }
    XSync(impl_->display, False);
    impl_->bindings.clear();
}

void HotkeyManager::PollX11Events() {
    if (!IsX11Active()) {
        return;
    }
    while (XPending(impl_->display) > 0) {
        XEvent ev;
        XNextEvent(impl_->display, &ev);
        if (ev.type == KeyPress) {
            const unsigned int clean_state =
                ev.xkey.state & (ControlMask | Mod1Mask | ShiftMask | Mod4Mask);
            for (const auto& b : impl_->bindings) {
                if (b.keycode == static_cast<KeyCode>(ev.xkey.keycode) &&
                    b.modifiers == clean_state) {
                    emit hotkeyTriggered(b.action);
                    break;
                }
            }
        }
    }
}

#endif  // __APPLE__

}  // namespace tm_linux

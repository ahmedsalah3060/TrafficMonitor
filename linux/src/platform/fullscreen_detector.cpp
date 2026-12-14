#include "platform/fullscreen_detector.h"

#include <X11/Xatom.h>
#include <X11/Xlib.h>

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>

namespace tm_linux {

struct X11FullscreenBackend::Impl {
    Display* display = nullptr;
    Atom atom_active_window = None;
    Atom atom_wm_state = None;
    Atom atom_wm_state_fullscreen = None;

    ~Impl() {
        if (display) {
            XCloseDisplay(display);
            display = nullptr;
        }
    }
};

X11FullscreenBackend::X11FullscreenBackend() : impl_(std::make_unique<Impl>()) {
    const char* session_type = std::getenv("XDG_SESSION_TYPE");
    const char* display_env = std::getenv("DISPLAY");
    const bool is_wayland =
        (session_type != nullptr && std::strcmp(session_type, "wayland") == 0);

    if (is_wayland && (display_env == nullptr || display_env[0] == '\0')) {
        static bool logged_once = false;
        if (!logged_once) {
            logged_once = true;
            std::cerr << "[TrafficMonitor] Wayland session detected: fullscreen auto-hide "
                         "is unavailable without X11.\n";
        }
        return;
    }

    if (display_env == nullptr || display_env[0] == '\0') {
        return;
    }

    impl_->display = XOpenDisplay(nullptr);
    if (!impl_->display) {
        return;
    }

    impl_->atom_active_window = XInternAtom(impl_->display, "_NET_ACTIVE_WINDOW", False);
    impl_->atom_wm_state = XInternAtom(impl_->display, "_NET_WM_STATE", False);
    impl_->atom_wm_state_fullscreen =
        XInternAtom(impl_->display, "_NET_WM_STATE_FULLSCREEN", False);
}

X11FullscreenBackend::~X11FullscreenBackend() = default;

bool X11FullscreenBackend::IsAvailable() const {
    return impl_ && impl_->display != nullptr && impl_->atom_active_window != None &&
           impl_->atom_wm_state != None && impl_->atom_wm_state_fullscreen != None;
}

ActiveWindowInfo X11FullscreenBackend::QueryActiveWindow() {
    ActiveWindowInfo info;
    if (!IsAvailable()) {
        return info;
    }

    Display* dpy = impl_->display;
    Window root = DefaultRootWindow(dpy);

    Atom actual_type = None;
    int actual_format = 0;
    unsigned long nitems = 0;
    unsigned long bytes_after = 0;
    unsigned char* prop = nullptr;

    if (XGetWindowProperty(dpy, root, impl_->atom_active_window, 0, 1, False, XA_WINDOW,
                           &actual_type, &actual_format, &nitems, &bytes_after,
                           &prop) != Success ||
        prop == nullptr || nitems == 0) {
        if (prop) {
            XFree(prop);
        }
        return info;
    }

    Window active = *reinterpret_cast<Window*>(prop);
    XFree(prop);
    prop = nullptr;

    if (active == None) {
        return info;
    }
    info.window_id = static_cast<uint64_t>(active);

    if (XGetWindowProperty(dpy, active, impl_->atom_wm_state, 0, 64, False, XA_ATOM, &actual_type,
                           &actual_format, &nitems, &bytes_after, &prop) == Success &&
        prop != nullptr) {
        const auto* atoms = reinterpret_cast<const Atom*>(prop);
        for (unsigned long i = 0; i < nitems; ++i) {
            if (atoms[i] == impl_->atom_wm_state_fullscreen) {
                info.is_fullscreen = true;
                break;
            }
        }
        XFree(prop);
    }

    return info;
}

FullscreenDetector::FullscreenDetector(std::unique_ptr<IFullscreenBackend> backend)
    : backend_(backend ? std::move(backend) : std::make_unique<X11FullscreenBackend>()) {}

void FullscreenDetector::AddIgnoredWindow(uint64_t window_id) {
    if (window_id != 0) {
        ignored_windows_.insert(window_id);
    }
}

void FullscreenDetector::RemoveIgnoredWindow(uint64_t window_id) {
    ignored_windows_.erase(window_id);
}

bool FullscreenDetector::IsBackendAvailable() const {
    return backend_ && backend_->IsAvailable();
}

bool FullscreenDetector::Poll() {
    if (!IsBackendAvailable()) {
        other_fullscreen_ = false;
        return false;
    }

    const ActiveWindowInfo info = backend_->QueryActiveWindow();
    if (info.window_id == 0 || ignored_windows_.count(info.window_id) > 0) {
        other_fullscreen_ = false;
    } else {
        other_fullscreen_ = info.is_fullscreen;
    }
    return other_fullscreen_;
}

}  // namespace tm_linux

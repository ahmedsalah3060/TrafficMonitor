#include "platform/fullscreen_detector.h"

#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <unistd.h>
#else
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#endif

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>

namespace tm_linux {

#ifdef __APPLE__

struct X11FullscreenBackend::Impl {
    bool available = false;
};

X11FullscreenBackend::X11FullscreenBackend() : impl_(std::make_unique<Impl>()) {
    const CGDirectDisplayID main_display = CGMainDisplayID();
    if (main_display != kCGNullDirectDisplay) {
        const CGRect bounds = CGDisplayBounds(main_display);
        impl_->available = (bounds.size.width > 0.0 && bounds.size.height > 0.0);
    }
}

X11FullscreenBackend::~X11FullscreenBackend() = default;

bool X11FullscreenBackend::IsAvailable() const {
    return impl_ && impl_->available;
}

ActiveWindowInfo X11FullscreenBackend::QueryActiveWindow() {
    ActiveWindowInfo info;
    if (!IsAvailable()) {
        return info;
    }

    CFArrayRef window_list = CGWindowListCopyWindowInfo(
        kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID);
    if (!window_list) {
        return info;
    }

    const int64_t self_pid = static_cast<int64_t>(::getpid());
    const CFIndex count = CFArrayGetCount(window_list);
    for (CFIndex i = 0; i < count; ++i) {
        const CFTypeRef item = CFArrayGetValueAtIndex(window_list, i);
        if (!item || CFGetTypeID(item) != CFDictionaryGetTypeID()) {
            continue;
        }
        const CFDictionaryRef dict = static_cast<CFDictionaryRef>(item);

        // Skip our own process windows (floating/taskbar overlays).
        const CFTypeRef pid_val = CFDictionaryGetValue(dict, kCGWindowOwnerPID);
        if (pid_val && CFGetTypeID(pid_val) == CFNumberGetTypeID()) {
            int64_t owner_pid = 0;
            if (CFNumberGetValue(static_cast<CFNumberRef>(pid_val), kCFNumberSInt64Type,
                                 &owner_pid) &&
                owner_pid == self_pid) {
                continue;
            }
        }

        // Only inspect normal application window layer (layer 0).
        int layer = -1;
        const CFTypeRef layer_val = CFDictionaryGetValue(dict, kCGWindowLayer);
        if (!layer_val || CFGetTypeID(layer_val) != CFNumberGetTypeID() ||
            !CFNumberGetValue(static_cast<CFNumberRef>(layer_val), kCFNumberIntType, &layer) ||
            layer != 0) {
            continue;
        }

        // Skip fully transparent / invisible windows.
        const CFTypeRef alpha_val = CFDictionaryGetValue(dict, kCGWindowAlpha);
        if (alpha_val && CFGetTypeID(alpha_val) == CFNumberGetTypeID()) {
            double alpha = 1.0;
            if (CFNumberGetValue(static_cast<CFNumberRef>(alpha_val), kCFNumberDoubleType,
                                 &alpha) &&
                alpha <= 0.0) {
                continue;
            }
        }

        const CFTypeRef bounds_val = CFDictionaryGetValue(dict, kCGWindowBounds);
        CGRect win_bounds = CGRectZero;
        if (!bounds_val || CFGetTypeID(bounds_val) != CFDictionaryGetTypeID() ||
            !CGRectMakeWithDictionaryRepresentation(static_cast<CFDictionaryRef>(bounds_val),
                                                    &win_bounds)) {
            continue;
        }
        if (win_bounds.size.width < 1.0 || win_bounds.size.height < 1.0) {
            continue;
        }

        int64_t wid = 0;
        const CFTypeRef id_val = CFDictionaryGetValue(dict, kCGWindowNumber);
        if (id_val && CFGetTypeID(id_val) == CFNumberGetTypeID() &&
            CFNumberGetValue(static_cast<CFNumberRef>(id_val), kCFNumberSInt64Type, &wid) &&
            wid > 0) {
            info.window_id = static_cast<uint64_t>(wid);
        }

        // Compare against the display containing this window.
        CGDirectDisplayID target_display = kCGNullDirectDisplay;
        uint32_t display_count = 0;
        const CGPoint center =
            CGPointMake(CGRectGetMidX(win_bounds), CGRectGetMidY(win_bounds));
        if (CGGetDisplaysWithPoint(center, 1, &target_display, &display_count) !=
                kCGErrorSuccess ||
            display_count == 0) {
            if (CGGetDisplaysWithRect(win_bounds, 1, &target_display, &display_count) !=
                    kCGErrorSuccess ||
                display_count == 0) {
                target_display = kCGNullDirectDisplay;
            }
        }
        if (target_display != kCGNullDirectDisplay) {
            const CGRect display_bounds = CGDisplayBounds(target_display);
            if (display_bounds.size.width > 0.0 && display_bounds.size.height > 0.0) {
                info.is_fullscreen =
                    (win_bounds.size.width >= display_bounds.size.width - 1.0 &&
                     win_bounds.size.height >= display_bounds.size.height - 1.0);
            }
        }
        break;
    }

    CFRelease(window_list);
    return info;
}

#else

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

#endif  // __APPLE__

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

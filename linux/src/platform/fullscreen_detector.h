#pragma once

#include <cstdint>
#include <memory>
#include <set>

namespace tm_linux {

struct ActiveWindowInfo {
    uint64_t window_id = 0;
    bool is_fullscreen = false;
};

class IFullscreenBackend {
public:
    virtual ~IFullscreenBackend() = default;
    virtual bool IsAvailable() const = 0;
    virtual ActiveWindowInfo QueryActiveWindow() = 0;
};

// X11 backend using _NET_ACTIVE_WINDOW and _NET_WM_STATE_FULLSCREEN.
// Gracefully disables itself on Wayland or when DISPLAY is unavailable.
class X11FullscreenBackend : public IFullscreenBackend {
public:
    X11FullscreenBackend();
    ~X11FullscreenBackend() override;

    X11FullscreenBackend(const X11FullscreenBackend&) = delete;
    X11FullscreenBackend& operator=(const X11FullscreenBackend&) = delete;

    bool IsAvailable() const override;
    ActiveWindowInfo QueryActiveWindow() override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// Tracks fullscreen state transitions while ignoring TrafficMonitor's own windows.
class FullscreenDetector {
public:
    explicit FullscreenDetector(std::unique_ptr<IFullscreenBackend> backend = nullptr);

    void AddIgnoredWindow(uint64_t window_id);
    void RemoveIgnoredWindow(uint64_t window_id);
    bool IsBackendAvailable() const;

    // Evaluates current active window. Returns true if another app is fullscreen.
    bool Poll();
    bool IsOtherAppFullscreen() const { return other_fullscreen_; }

private:
    std::unique_ptr<IFullscreenBackend> backend_;
    std::set<uint64_t> ignored_windows_;
    bool other_fullscreen_ = false;
};

}  // namespace tm_linux

#pragma once

#include <QObject>

#include <memory>
#include <string>

namespace tm_linux {

enum class HotkeyAction {
    ToggleFloating,
    ToggleTaskbar,
    ToggleMouseThrough,
    ToggleLockPosition,
    OpenOptions,
    OpenHistory,
};

struct ParsedHotkey {
    bool ctrl = false;
    bool alt = false;
    bool shift = false;
    bool meta = false;
    std::string key;
};

// Parses a portable hotkey sequence such as "Ctrl+Alt+T" or "Shift+F9".
// Rejects bare non-function keys without modifiers to prevent hijacking normal typing.
bool ParseHotkeySpec(const std::string& spec, ParsedHotkey& out);

class HotkeyManager : public QObject {
    Q_OBJECT

public:
    explicit HotkeyManager(QObject* parent = nullptr);
    ~HotkeyManager() override;

    HotkeyManager(const HotkeyManager&) = delete;
    HotkeyManager& operator=(const HotkeyManager&) = delete;

    bool RegisterAction(HotkeyAction action, const std::string& spec);
    void UnregisterAll();

    bool IsX11Active() const;
    bool IsWaylandPortalAvailable() const;

signals:
    void hotkeyTriggered(HotkeyAction action);

private:
    void PollX11Events();

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace tm_linux

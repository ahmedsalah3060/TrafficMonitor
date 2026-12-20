#include "core/update_checker.h"
#include "platform/dbus_service.h"
#include "platform/fullscreen_detector.h"
#include "platform/hotkey_manager.h"

#include <iostream>
#include <memory>
#include <string>

namespace {

int g_failures = 0;

void Expect(bool cond, const std::string& msg) {
    if (!cond) {
        std::cerr << "[FAIL] " << msg << "\n";
        ++g_failures;
    }
}

class MockFullscreenBackend : public tm_linux::IFullscreenBackend {
public:
    bool available = true;
    tm_linux::ActiveWindowInfo next_info;

    bool IsAvailable() const override { return available; }
    tm_linux::ActiveWindowInfo QueryActiveWindow() override { return next_info; }
};

void TestFullscreenStateTransitions() {
    auto mock = std::make_unique<MockFullscreenBackend>();
    auto* raw = mock.get();

    tm_linux::FullscreenDetector detector(std::move(mock));
    detector.AddIgnoredWindow(1001);

    Expect(detector.IsBackendAvailable(), "Mock backend should be available");

    // Non-fullscreen foreign window
    raw->next_info = {2002, false};
    Expect(!detector.Poll(), "Non-fullscreen foreign window should not trigger");
    Expect(!detector.IsOtherAppFullscreen(), "State should be false");

    // Fullscreen foreign window
    raw->next_info = {2002, true};
    Expect(detector.Poll(), "Fullscreen foreign window should trigger");
    Expect(detector.IsOtherAppFullscreen(), "State should be true");

    // Own window marked fullscreen should be ignored
    raw->next_info = {1001, true};
    Expect(!detector.Poll(), "Ignored own window should not trigger");
    Expect(!detector.IsOtherAppFullscreen(), "State should reset to false");

    // Backend unavailable
    raw->available = false;
    raw->next_info = {2002, true};
    Expect(!detector.Poll(), "Unavailable backend should return false");
}

void TestHotkeySpecParsing() {
    tm_linux::ParsedHotkey hk;

    Expect(tm_linux::ParseHotkeySpec("Ctrl+Alt+T", hk), "Ctrl+Alt+T should parse");
    Expect(hk.ctrl && hk.alt && !hk.shift && !hk.meta && hk.key == "T",
           "Ctrl+Alt+T fields mismatch");

    Expect(tm_linux::ParseHotkeySpec("super+shift+f12", hk), "super+shift+f12 should parse");
    Expect(!hk.ctrl && !hk.alt && hk.shift && hk.meta && hk.key == "F12",
           "super+shift+f12 fields mismatch");

    Expect(tm_linux::ParseHotkeySpec("F9", hk), "Bare F9 should be allowed");
    Expect(!hk.ctrl && !hk.alt && !hk.shift && !hk.meta && hk.key == "F9",
           "F9 fields mismatch");

    Expect(tm_linux::ParseHotkeySpec("Ctrl+Space", hk), "Ctrl+Space should parse");
    Expect(hk.ctrl && hk.key == "space", "Ctrl+Space fields mismatch");

    // Invalid specs
    Expect(!tm_linux::ParseHotkeySpec("", hk), "Empty spec should fail");
    Expect(!tm_linux::ParseHotkeySpec("A", hk), "Bare letter without modifier should fail");
    Expect(!tm_linux::ParseHotkeySpec("Ctrl+", hk), "Missing key should fail");
    Expect(!tm_linux::ParseHotkeySpec("InvalidMod+A", hk), "Unknown modifier should fail");
}

void TestUpdateCheckerSemVer() {
    Expect(tm_linux::IsNewerVersion("1.85.1", "v1.86.0"), "1.86.0 should be newer than 1.85.1");
    Expect(tm_linux::IsNewerVersion("1.85.1", "2.0.0"), "2.0.0 should be newer than 1.85.1");
    Expect(!tm_linux::IsNewerVersion("1.86.0", "v1.86.0"), "Same version should not be newer");
    Expect(!tm_linux::IsNewerVersion("1.86.0", "1.85.9"), "Older version should not be newer");
    Expect(!tm_linux::IsNewerVersion("1.86.0", "not-a-version"), "Invalid candidate should fail");

    tm_linux::UpdateReleaseInfo info;
    const std::string valid_json =
        R"({"tag_name":"v1.87.0","html_url":"https://github.com/zhongyang219/TrafficMonitor/releases/tag/v1.87.0"})";
    Expect(tm_linux::ParseGitHubReleaseJson(valid_json, "1.86.0", info),
           "Valid GitHub release JSON should parse");
    Expect(info.update_available && info.tag_name == "v1.87.0",
           "Parsed release should indicate update available");

    const std::string unsafe_url_json =
        R"({"tag_name":"v1.87.0","html_url":"http://insecure.example.com/release"})";
    Expect(!tm_linux::ParseGitHubReleaseJson(unsafe_url_json, "1.86.0", info),
           "Non-HTTPS release URL must be rejected");
}

void TestDbusTelemetryService() {
    tm_linux::DbusTelemetryService svc;
    bool clicked = false;
    QObject::connect(&svc, &tm_linux::DbusTelemetryService::PanelClicked,
                     [&clicked]() { clicked = true; });

    QVariantMap m;
    m[QStringLiteral("up_text")] = QStringLiteral("12.3 KB/s");
    m[QStringLiteral("down_text")] = QStringLiteral("45.6 KB/s");
    m[QStringLiteral("summary_text")] = QStringLiteral("↑ 12.3 KB/s  ↓ 45.6 KB/s");
    m[QStringLiteral("panel_markup")] = QStringLiteral("<span>↑ 12.3 KB/s\n↓ 45.6 KB/s</span>");
    m[QStringLiteral("tooltip_text")] = QStringLiteral("UP & DN <live>");
    svc.PublishMetrics(m);

    const QVariantMap out = svc.GetMetrics();
    Expect(out.value(QStringLiteral("up_text")).toString() == QStringLiteral("12.3 KB/s"),
           "DbusTelemetryService up_text mismatch");
    Expect(svc.GetSummary() == QStringLiteral("↑ 12.3 KB/s  ↓ 45.6 KB/s"),
           "DbusTelemetryService GetSummary mismatch");
    Expect(svc.GetPanelMarkup().contains(QStringLiteral("12.3 KB/s")),
           "DbusTelemetryService GetPanelMarkup mismatch");
    const QString genmon = svc.GetGenmonOutput();
    Expect(genmon.contains(QStringLiteral("<txt>")) &&
               genmon.contains(QStringLiteral("UP &amp; DN &lt;live&gt;")) &&
               genmon.contains(QStringLiteral("<txtclick>")),
           "DbusTelemetryService GetGenmonOutput mismatch");
    svc.TriggerPanelClick();
    Expect(clicked, "DbusTelemetryService TriggerPanelClick should emit PanelClicked");
#ifdef __APPLE__
    Expect(!svc.RegisterOnSessionBus(),
           "DbusTelemetryService RegisterOnSessionBus should return false on macOS");
    Expect(!svc.IsRegistered(), "DbusTelemetryService should not be registered on macOS");

    tm_linux::HotkeyManager hk_mgr;
    Expect(!hk_mgr.IsX11Active(), "HotkeyManager IsX11Active should be false on macOS");
    Expect(!hk_mgr.IsWaylandPortalAvailable(),
           "HotkeyManager IsWaylandPortalAvailable should be false on macOS");
    Expect(!hk_mgr.RegisterAction(tm_linux::HotkeyAction::ToggleFloating, "Ctrl+Alt+T"),
           "HotkeyManager RegisterAction stub should return false on macOS");
#endif
}

}  // namespace

int main() {
    TestFullscreenStateTransitions();
    TestHotkeySpecParsing();
    TestUpdateCheckerSemVer();
    TestDbusTelemetryService();

    if (g_failures == 0) {
        std::cout << "All platform unit tests passed.\n";
        return 0;
    }
    std::cerr << g_failures << " platform test(s) failed.\n";
    return 1;
}

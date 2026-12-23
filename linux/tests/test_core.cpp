#include "core/alert_engine.h"
#include "core/app_config.h"
#include "core/app_history_store.h"
#include "core/history_store.h"
#include "core/lang_loader.h"
#include "core/paths.h"
#include "core/skin_loader.h"
#include "core/url_guard.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

#ifndef TM_REPO_ROOT
#define TM_REPO_ROOT "."
#endif

namespace {

int g_failures = 0;

void Expect(bool cond, const std::string& msg) {
    if (!cond) {
        std::cerr << "[FAIL] " << msg << "\n";
        ++g_failures;
    }
}

void TestRealSkins() {
    const std::filesystem::path skins_root =
        std::filesystem::path(TM_REPO_ROOT) / "TrafficMonitor" / "skins";

    // 1. Default INI skin: 0_default
    {
        tm_linux::SkinData skin;
        std::string err;
        const bool ok = tm_linux::LoadSkinFromDirectory(skins_root / "0_default", skin, &err);
        Expect(ok, "Load 0_default failed: " + err);
        Expect(!skin.loaded_from_xml, "0_default should load from skin.ini");
        Expect(skin.author == "zy", "0_default author should be zy");
        Expect(skin.layout_l.width == 232 && skin.layout_l.height == 55,
               "0_default layout_l dimensions mismatch");
        Expect(skin.layout_s.width == 232 && skin.layout_s.height == 40,
               "0_default layout_s dimensions mismatch");
        Expect(skin.layout_l.items.at(tm_linux::DisplayItem::Up).show, "0_default up_l should show");
        Expect(!skin.layout_s.items.at(tm_linux::DisplayItem::Cpu).show,
               "0_default cpu_s should be hidden");
        Expect(std::filesystem::exists(skin.background_s_path), "0_default background.png missing");
        Expect(std::filesystem::exists(skin.background_l_path), "0_default background_l.png missing");
        // text_color=16384 (0x00004000 => R=0, G=64, B=0)
        const auto c = skin.ColorForIndex(0);
        Expect(c.r == 0 && c.g == 64 && c.b == 0, "0_default COLORREF decode mismatch");
    }

    // 2. XML skin: xml_test
    {
        tm_linux::SkinData skin;
        std::string err;
        const bool ok = tm_linux::LoadSkinFromDirectory(skins_root / "xml_test", skin, &err);
        Expect(ok, "Load xml_test failed: " + err);
        Expect(skin.loaded_from_xml, "xml_test should load from skin.xml");
        Expect(skin.specify_each_item_color, "xml_test specify_each_item_color should be true");
        Expect(skin.text_colors.size() == 9, "xml_test should parse 9 text colors");
        Expect(skin.font.name == "Microsoft YaHei" && skin.font.size == 9,
               "xml_test font metadata mismatch");
        Expect(skin.layout_l.width == 232 && skin.layout_l.height == 107,
               "xml_test layout_l dimensions mismatch");
        Expect(skin.layout_l.items.count(tm_linux::DisplayItem::TotalSpeed) == 1,
               "xml_test layout_l should include total_speed");
        Expect(skin.plugin_map.count("time") == 1 && skin.plugin_map.at("time") == "ra1YX2g1",
               "xml_test plugin_map mismatch");
        Expect(std::filesystem::exists(skin.background_s_path), "xml_test background.png missing");
    }

    // 3. Another INI skin: skin01
    {
        tm_linux::SkinData skin;
        std::string err;
        const bool ok = tm_linux::LoadSkinFromDirectory(skins_root / "skin01", skin, &err);
        Expect(ok, "Load skin01 failed: " + err);
        Expect(std::filesystem::exists(skin.background_s_path), "skin01 background missing");
        Expect(std::filesystem::exists(skin.background_l_path), "skin01 background_l missing");
    }

    // 4. Discover all skins and verify every discovered skin loads cleanly
    const auto all_skins = tm_linux::DiscoverSkins({skins_root});
    Expect(all_skins.size() >= 10, "Should discover at least 10 bundled skins");
    for (const auto& dir : all_skins) {
        tm_linux::SkinData skin;
        std::string err;
        Expect(tm_linux::LoadSkinFromDirectory(dir, skin, &err),
               "Failed to load discovered skin " + dir.string() + ": " + err);
    }
}

void TestLanguageLoader() {
    const std::filesystem::path lang_dir =
        std::filesystem::path(TM_REPO_ROOT) / "TrafficMonitor" / "language";
    const auto langs = tm_linux::DiscoverLanguages({lang_dir});
    Expect(!langs.empty(), "Should discover language .ini files");

    tm_linux::LanguagePack en;
    Expect(en.LoadFromFile(lang_dir / "English.ini"), "Failed to load English.ini");
    Expect(en.Meta().bcp_47 == "en-US", "English.ini BCP_47 mismatch");
    Expect(en.Meta().display_name == "English", "English.ini DISPLAY_NAME mismatch");
    Expect(en.Get("IDS_UPLOAD_DISP") == "UP", "IDS_UPLOAD_DISP mismatch");
    Expect(en.Get("IDS_DOWNLOAD_DISP") == "DN", "IDS_DOWNLOAD_DISP mismatch");
    Expect(en.Get("IDS_MEMORY_DISP") == "MEM", "IDS_MEMORY_DISP mismatch");
    Expect(en.Get("IDS_NONEXISTENT_KEY", "fallback_val") == "fallback_val",
           "Fallback value mismatch");
    Expect(en.StringCount() > 50, "English.ini should have >50 strings");
}

void TestHistoryStore() {
    const std::string sample =
        "lines: \"4\"\n"
        "2026/12/14 1024/2048\n"
        "2026/12/13 5000\n"
        "1899/01/01 100/200\n"
        "2026/12/12 0/0\n"
        "bad_line\n";

    tm_linux::HistoryStore store;
    Expect(store.ParseContent(sample), "ParseContent failed");
    Expect(store.Records().size() == 2, "Should keep only 2 valid non-zero records");
    Expect(store.Records()[0].year == 2026 && store.Records()[0].day == 14 &&
               store.Records()[0].up_kib == 1024 && store.Records()[0].down_kib == 2048 &&
               !store.Records()[0].mixed,
           "Standard history record mismatch");
    Expect(store.Records()[1].year == 2026 && store.Records()[1].day == 13 &&
               store.Records()[1].mixed && store.Records()[1].down_kib == 5000,
           "Legacy mixed history record mismatch");

    store.AddTraffic(2026, 12, 14, 100, 200);
    const auto today = store.GetForDate(2026, 12, 14);
    Expect(today.up_kib == 1124 && today.down_kib == 2248, "AddTraffic accumulation mismatch");

    const std::filesystem::path tmp_file =
        std::filesystem::temp_directory_path() / "tm_test_history_traffic.dat";
    Expect(store.SaveToFile(tmp_file), "SaveToFile failed");

    tm_linux::HistoryStore reloaded;
    Expect(reloaded.LoadFromFile(tmp_file), "Reload SaveToFile output failed");
    Expect(reloaded.Records().size() == 2, "Reloaded record count mismatch");
    Expect(reloaded.GetForDate(2026, 12, 14).up_kib == 1124, "Reloaded up_kib mismatch");
    std::error_code ec;
    std::filesystem::remove(tmp_file, ec);
}

void TestUrlGuard() {
    Expect(tm_linux::IsSafeExternalUrl("https://github.com/zhongyang219/TrafficMonitor"),
           "Valid https URL rejected");
    Expect(tm_linux::IsSafeExternalUrl("http://example.com/path?a=1#frag"),
           "Valid http URL rejected");
    Expect(tm_linux::IsSafeExternalUrl("mailto:user@example.com"), "Valid mailto URL rejected");

    Expect(!tm_linux::IsSafeExternalUrl(""), "Empty URL accepted");
    Expect(!tm_linux::IsSafeExternalUrl("file:///etc/passwd"), "file:// URL accepted");
    Expect(!tm_linux::IsSafeExternalUrl("javascript:alert(1)"), "javascript: URL accepted");
    Expect(!tm_linux::IsSafeExternalUrl("https://example.com\n--flag"), "Newline URL accepted");
    Expect(!tm_linux::IsSafeExternalUrl("https://example.com --exec"), "Space URL accepted");
    Expect(!tm_linux::IsSafeExternalUrl("https:///nohost"), "Empty host URL accepted");
    Expect(!tm_linux::IsSafeExternalUrl("mailto:not-an-email"), "Invalid mailto accepted");
}

void TestPaths() {
    const auto paths = tm_linux::ResolveAppPaths();
    Expect(!paths.config_dir.empty(), "config_dir should not be empty");
    Expect(!paths.data_dir.empty(), "data_dir should not be empty");
#ifdef __APPLE__
    Expect(!paths.system_data.empty(), "system_data should not be empty");
    Expect(!paths.autostart_dir.empty(), "autostart_dir should not be empty");
#else
    Expect(paths.system_data == "/usr/share/trafficmonitor", "system_data mismatch");
#endif
}

void TestAppConfig() {
    tm_linux::AppConfig cfg;
    cfg.interface_name = "eth0";
    cfg.skin_name = "xml_test";
    cfg.language_file = "English.ini";
    cfg.check_updates_on_startup = true;
    cfg.show_more_info = false;
    cfg.use_custom_font = true;
    cfg.font_family = "DejaVu Sans";
    cfg.font_size = 999;  // should clamp to 48
    cfg.use_custom_colors = true;
    cfg.bg_color = {10, 20, 30};
    cfg.text_colors[tm_linux::DisplayItem::Up] = {255, 128, 0};
    cfg.text_colors[tm_linux::DisplayItem::Down] = {0, 200, 255};
    cfg.opacity = 0.05;  // should clamp to 0.2
    cfg.unit_mode = tm_linux::SpeedUnitMode::AutoBits;
    cfg.swap_up_down = true;
    cfg.short_unit = true;
    cfg.always_on_top = false;
    cfg.lock_position = true;
    cfg.mouse_through = true;
    cfg.snap_to_edges = false;
    cfg.hide_when_fullscreen = false;
    cfg.has_window_pos = true;
    cfg.window_x = 123;
    cfg.window_y = 456;
    cfg.show_taskbar_window = true;
    cfg.taskbar_position = tm_linux::TaskbarPosition::Bottom;
    cfg.taskbar_theme = tm_linux::TaskbarTheme::Custom;
    cfg.taskbar_bg_color = {1, 2, 3};
    cfg.taskbar_text_color = {250, 251, 252};
    cfg.taskbar_x_offset = -50;  // should clamp to 0
    cfg.visible_items = {"up", "down", "cpu_temperature"};
    cfg.alert_daily_traffic_enabled = true;
    cfg.alert_daily_traffic_mib = 2048;
    cfg.alert_cpu_temp_enabled = true;
    cfg.alert_cpu_temp_c = 500;  // should clamp to 120
    cfg.alert_cooldown_seconds = 1;  // should clamp to 10
    cfg.hotkey_toggle_floating = "Ctrl+Alt+F";
    cfg.hotkey_open_options = "Ctrl+Alt+O";
    cfg.SetPluginDisabled("battery", true);
    cfg.monitoring_interval_ms = 50;  // should clamp to 200
    cfg.show_notify_icon = false;
    cfg.notify_icon_style = 3;
    cfg.hide_unit = true;
    cfg.hide_percent = true;
    cfg.separate_value_unit_with_space = false;
    cfg.memory_display_mode = tm_linux::MemoryDisplayMode::Available;
    cfg.allow_out_of_border = true;
    cfg.show_tool_tip = false;
    cfg.double_click_action = tm_linux::DoubleClickAction::OpenTaskManager;
    cfg.display_text[tm_linux::DisplayItem::Up] = "TX: ";
    cfg.taskbar_horizontal_arrange = true;
    cfg.taskbar_transparent = true;
    cfg.taskbar_show_resource_graph = false;
    cfg.taskbar_show_net_speed_graph = true;
    cfg.taskbar_net_speed_graph_max_kib = 20480;
    cfg.taskbar_graph_mode = tm_linux::GraphDisplayMode::Plot;
    cfg.taskbar_graph_color = {12, 34, 56};
    cfg.taskbar_item_spacing = 12;
    cfg.taskbar_value_right_align = false;
    cfg.taskbar_display_index = 1;
    cfg.taskbar_double_click_action = tm_linux::DoubleClickAction::ChangeSkin;

    const std::filesystem::path tmp_cfg =
        std::filesystem::temp_directory_path() / "tm_test_settings.ini";
    Expect(cfg.SaveToFile(tmp_cfg), "AppConfig SaveToFile failed");

    tm_linux::AppConfig loaded;
    Expect(loaded.LoadFromFile(tmp_cfg), "AppConfig LoadFromFile failed");
    Expect(loaded.interface_name == "eth0", "AppConfig interface_name mismatch");
    Expect(loaded.skin_name == "xml_test", "AppConfig skin_name mismatch");
    Expect(loaded.check_updates_on_startup, "AppConfig check_updates mismatch");
    Expect(!loaded.show_more_info, "AppConfig show_more_info mismatch");
    Expect(loaded.use_custom_font && loaded.font_family == "DejaVu Sans",
           "AppConfig font mismatch");
    Expect(loaded.font_size == 48, "AppConfig font_size clamping mismatch");
    Expect(loaded.use_custom_colors && loaded.bg_color.r == 10 && loaded.bg_color.g == 20 &&
               loaded.bg_color.b == 30,
           "AppConfig bg_color mismatch");
    Expect(loaded.text_colors.count(tm_linux::DisplayItem::Up) == 1 &&
               loaded.text_colors.at(tm_linux::DisplayItem::Up).r == 255 &&
               loaded.text_colors.at(tm_linux::DisplayItem::Up).g == 128,
           "AppConfig text_colors[Up] mismatch");
    Expect(loaded.opacity >= 0.19 && loaded.opacity <= 0.21, "AppConfig opacity clamping mismatch");
    Expect(loaded.unit_mode == tm_linux::SpeedUnitMode::AutoBits, "AppConfig unit_mode mismatch");
    Expect(loaded.swap_up_down && loaded.short_unit, "AppConfig swap/short_unit mismatch");
    Expect(!loaded.always_on_top && loaded.lock_position && loaded.mouse_through &&
               !loaded.snap_to_edges && !loaded.hide_when_fullscreen,
           "AppConfig window behavior flags mismatch");
    Expect(loaded.has_window_pos && loaded.window_x == 123 && loaded.window_y == 456,
           "AppConfig window_pos mismatch");
    Expect(loaded.show_taskbar_window &&
               loaded.taskbar_position == tm_linux::TaskbarPosition::Bottom &&
               loaded.taskbar_theme == tm_linux::TaskbarTheme::Custom &&
               loaded.taskbar_x_offset == 0,
           "AppConfig taskbar mismatch");
    Expect(loaded.visible_items.size() == 3 && loaded.visible_items[2] == "cpu_temperature",
           "AppConfig visible_items mismatch");
    Expect(loaded.alert_daily_traffic_enabled && loaded.alert_daily_traffic_mib == 2048 &&
               loaded.alert_cpu_temp_c == 120 && loaded.alert_cooldown_seconds == 10,
           "AppConfig alerts clamping mismatch");
    Expect(loaded.hotkey_toggle_floating == "Ctrl+Alt+F" &&
               loaded.hotkey_open_options == "Ctrl+Alt+O",
           "AppConfig hotkeys mismatch");
    Expect(loaded.IsPluginDisabled("battery"), "AppConfig disabled_plugins mismatch");
    Expect(loaded.monitoring_interval_ms == 200, "AppConfig monitoring_interval_ms clamp mismatch");
    Expect(!loaded.show_notify_icon && loaded.notify_icon_style == 3,
           "AppConfig notify icon mismatch");
    Expect(loaded.hide_unit && loaded.hide_percent && !loaded.separate_value_unit_with_space &&
               loaded.memory_display_mode == tm_linux::MemoryDisplayMode::Available &&
               loaded.allow_out_of_border && !loaded.show_tool_tip &&
               loaded.double_click_action == tm_linux::DoubleClickAction::OpenTaskManager,
           "AppConfig main window parity fields mismatch");
    Expect(loaded.display_text.count(tm_linux::DisplayItem::Up) == 1 &&
               loaded.display_text.at(tm_linux::DisplayItem::Up) == "TX: ",
           "AppConfig display_text mismatch");
    Expect(loaded.taskbar_horizontal_arrange && loaded.taskbar_transparent &&
               !loaded.taskbar_show_resource_graph && loaded.taskbar_show_net_speed_graph &&
               loaded.taskbar_net_speed_graph_max_kib == 20480 &&
               loaded.taskbar_graph_mode == tm_linux::GraphDisplayMode::Plot &&
               loaded.taskbar_graph_color.r == 12 && loaded.taskbar_item_spacing == 12 &&
               !loaded.taskbar_value_right_align && loaded.taskbar_display_index == 1 &&
               loaded.taskbar_double_click_action == tm_linux::DoubleClickAction::ChangeSkin,
           "AppConfig taskbar parity fields mismatch");

    // Verify LanguagePack parses [menu] and strips '&' via GetClean()
    tm_linux::LanguagePack menu_lang;
    Expect(menu_lang.ParseContent("[menu]\nTXT_OPTIONS = \"&Options...\"\nTXT_AMP = \"A && B\"\n"),
           "LanguagePack [menu] parse failed");
    Expect(menu_lang.Get("TXT_OPTIONS") == "&Options...", "LanguagePack raw [menu] mismatch");
    Expect(menu_lang.GetClean("TXT_OPTIONS") == "Options...", "LanguagePack GetClean mismatch");
    Expect(menu_lang.GetClean("TXT_AMP") == "A & B", "LanguagePack GetClean && mismatch");

    std::error_code ec;
    std::filesystem::remove(tmp_cfg, ec);
}

void TestAlertEngine() {
    tm_linux::AppConfig cfg;
    cfg.alert_daily_traffic_enabled = true;
    cfg.alert_daily_traffic_mib = 500;
    cfg.alert_cpu_temp_enabled = true;
    cfg.alert_cpu_temp_c = 80;
    cfg.alert_cpu_usage_enabled = true;
    cfg.alert_cpu_usage_pct = 90;
    cfg.alert_cooldown_seconds = 300;

    tm_linux::AlertEngine engine;
    tm_linux::AlertMetrics m;
    m.today_total_kib = 500ULL * 1024ULL;
    m.cpu_temp_c = 82.5;
    m.cpu_usage_percent = 95.0;

    // First evaluation should trigger all 3 rules
    auto ev1 = engine.Evaluate(cfg, m, 1000);
    Expect(ev1.size() == 3, "AlertEngine should fire 3 alerts initially");

    // Within cooldown: 0 alerts
    auto ev2 = engine.Evaluate(cfg, m, 1100);
    Expect(ev2.empty(), "AlertEngine should respect cooldown");

    // After cooldown expires: fires again
    auto ev3 = engine.Evaluate(cfg, m, 1301);
    Expect(ev3.size() == 3, "AlertEngine should fire again after cooldown");
}

void TestAppHistoryStore() {
    tm_linux::AppHistoryStore store;
    store.AddAppTraffic(2026, 12, 16, "firefox", 1024, 9000);
    store.AddAppTraffic(2026, 12, 16, "firefox", 500, 1000);
    store.AddAppTraffic(2026, 12, 16, "chrome \"beta\"", 2048, 20000);
    store.AddAppTraffic(2026, 12, 15, "curl", 100, 500);
    store.AddAppTraffic(2026, 12, 15, "", 100, 500);  // ignored

    const auto dates = store.GetDates();
    Expect(dates.size() == 2, "AppHistoryStore should have 2 dates");
    Expect(dates[0].year == 2026 && dates[0].month == 12 && dates[0].day == 16,
           "AppHistoryStore newest date should be 2026-12-16");

    const auto apps16 = store.GetAppsForDate(2026, 12, 16);
    Expect(apps16.size() == 2, "2026-12-16 should have 2 apps");
    Expect(apps16[0].app_name == "chrome \"beta\"" && apps16[0].up_bytes == 2048 &&
               apps16[0].down_bytes == 20000,
           "Top app on 2026-12-16 should be chrome beta sorted by total");
    Expect(apps16[1].app_name == "firefox" && apps16[1].up_bytes == 1524 &&
               apps16[1].down_bytes == 10000,
           "Firefox accumulation mismatch");

    const auto totals16 = store.GetTrackedTotalsForDate(2026, 12, 16);
    Expect(totals16.first == 3572 && totals16.second == 30000,
           "Tracked totals for 2026-12-16 mismatch");

    const std::filesystem::path tmp_file =
        std::filesystem::temp_directory_path() / "tm_test_app_history.json";
    Expect(store.SaveToFile(tmp_file), "AppHistoryStore::SaveToFile failed");

    tm_linux::AppHistoryStore reloaded;
    Expect(reloaded.LoadFromFile(tmp_file), "AppHistoryStore::LoadFromFile failed");
    const auto reloaded_apps16 = reloaded.GetAppsForDate(2026, 12, 16);
    Expect(reloaded_apps16.size() == 2, "Reloaded app count mismatch");
    Expect(reloaded_apps16[0].app_name == "chrome \"beta\"" &&
               reloaded_apps16[0].TotalBytes() == 22048,
           "Reloaded escaped app name mismatch");
    Expect(reloaded_apps16[1].app_name == "firefox" && reloaded_apps16[1].up_bytes == 1524 &&
               reloaded_apps16[1].down_bytes == 10000,
           "Reloaded firefox counters mismatch");

    reloaded.ClearDate(2026, 12, 15);
    Expect(!reloaded.HasDate(2026, 12, 15), "ClearDate failed");
    Expect(reloaded.HasDate(2026, 12, 16), "ClearDate removed wrong date");

    std::error_code ec;
    std::filesystem::remove(tmp_file, ec);
}

}  // namespace

int main() {
    TestRealSkins();
    TestLanguageLoader();
    TestHistoryStore();
    TestUrlGuard();
    TestPaths();
    TestAppConfig();
    TestAlertEngine();
    TestAppHistoryStore();

    if (g_failures == 0) {
        std::cout << "All core unit tests passed.\n";
        return 0;
    }
    std::cerr << g_failures << " core test(s) failed.\n";
    return 1;
}

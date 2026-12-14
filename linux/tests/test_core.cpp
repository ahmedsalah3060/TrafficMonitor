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

    // 1. Default INI skin: 0默认皮肤
    {
        tm_linux::SkinData skin;
        std::string err;
        const bool ok = tm_linux::LoadSkinFromDirectory(skins_root / "0默认皮肤", skin, &err);
        Expect(ok, "Load 0默认皮肤 failed: " + err);
        Expect(!skin.loaded_from_xml, "0默认皮肤 should load from skin.ini");
        Expect(skin.author == "zy", "0默认皮肤 author should be zy");
        Expect(skin.layout_l.width == 232 && skin.layout_l.height == 55,
               "0默认皮肤 layout_l dimensions mismatch");
        Expect(skin.layout_s.width == 232 && skin.layout_s.height == 40,
               "0默认皮肤 layout_s dimensions mismatch");
        Expect(skin.layout_l.items.at(tm_linux::DisplayItem::Up).show, "0默认皮肤 up_l should show");
        Expect(!skin.layout_s.items.at(tm_linux::DisplayItem::Cpu).show,
               "0默认皮肤 cpu_s should be hidden");
        Expect(std::filesystem::exists(skin.background_s_path), "0默认皮肤 background.png missing");
        Expect(std::filesystem::exists(skin.background_l_path), "0默认皮肤 background_l.png missing");
        // text_color=16384 (0x00004000 => R=0, G=64, B=0)
        const auto c = skin.ColorForIndex(0);
        Expect(c.r == 0 && c.g == 64 && c.b == 0, "0默认皮肤 COLORREF decode mismatch");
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

    // 3. Another INI skin: 皮肤01
    {
        tm_linux::SkinData skin;
        std::string err;
        const bool ok = tm_linux::LoadSkinFromDirectory(skins_root / "皮肤01", skin, &err);
        Expect(ok, "Load 皮肤01 failed: " + err);
        Expect(std::filesystem::exists(skin.background_s_path), "皮肤01 background missing");
        Expect(std::filesystem::exists(skin.background_l_path), "皮肤01 background_l missing");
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
    Expect(paths.system_data == "/usr/share/trafficmonitor", "system_data mismatch");
}

}  // namespace

int main() {
    TestRealSkins();
    TestLanguageLoader();
    TestHistoryStore();
    TestUrlGuard();
    TestPaths();

    if (g_failures == 0) {
        std::cout << "All core unit tests passed.\n";
        return 0;
    }
    std::cerr << g_failures << " core test(s) failed.\n";
    return 1;
}

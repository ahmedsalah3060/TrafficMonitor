#include "core/plugin_manager.h"

#include <filesystem>
#include <iostream>
#include <string>

#ifndef TM_PLUGIN_BUILD_DIR
#define TM_PLUGIN_BUILD_DIR "."
#endif

#ifndef TM_BAD_PLUGIN_PATH
#define TM_BAD_PLUGIN_PATH ""
#endif

namespace {

int g_failures = 0;

void Expect(bool cond, const std::string& msg) {
    if (!cond) {
        std::cerr << "[FAIL] " << msg << "\n";
        ++g_failures;
    }
}

void TestLoadReferencePlugins() {
    tm_linux::PluginManager mgr;
    const std::filesystem::path plugin_dir(TM_PLUGIN_BUILD_DIR);
    const std::size_t loaded = mgr.LoadFromDirectories({plugin_dir});
    Expect(loaded == 3, "Expected 3 reference plugins to load, got " + std::to_string(loaded));

    const auto list = mgr.ListPlugins();
    Expect(list.size() == 3, "ListPlugins should return 3 plugins");

    const auto items = mgr.PollEnabledItems();
    Expect(items.size() == 3, "PollEnabledItems should return 3 items");
    for (const auto& it : items) {
        Expect(!it.label.empty() && !it.value.empty(),
               "Plugin item label/value should not be empty for " + it.plugin_id);
    }

    // Disable demo plugin and verify it stops appearing in PollEnabledItems
    mgr.SetPluginEnabled("demo", false);
    Expect(!mgr.IsPluginEnabled("demo"), "demo plugin should be disabled");
    const auto items_after = mgr.PollEnabledItems();
    Expect(items_after.size() == 2, "PollEnabledItems should return 2 items after disabling demo");

    mgr.UnloadAll();
    Expect(mgr.ListPlugins().empty(), "ListPlugins should be empty after UnloadAll");
}

void TestRejectBadAbiPlugin() {
    tm_linux::PluginManager mgr;
    std::string err;
    const bool ok = mgr.LoadLibrary(std::filesystem::path(TM_BAD_PLUGIN_PATH), &err);
    Expect(!ok, "Bad ABI plugin must be rejected");
    Expect(!err.empty(), "Error message should be populated on ABI rejection");
    Expect(mgr.ListPlugins().empty(), "No plugin should remain loaded after rejection");

    // Nonexistent path
#ifdef __APPLE__
    const char* nonexistent_plugin = "/nonexistent/plugin.dylib";
#else
    const char* nonexistent_plugin = "/nonexistent/plugin.so";
#endif
    Expect(!mgr.LoadLibrary(nonexistent_plugin, &err),
           "Nonexistent plugin path must fail cleanly");
}

}  // namespace

int main() {
    TestLoadReferencePlugins();
    TestRejectBadAbiPlugin();

    if (g_failures == 0) {
        std::cout << "All plugin unit tests passed.\n";
        return 0;
    }
    std::cerr << g_failures << " plugin test(s) failed.\n";
    return 1;
}

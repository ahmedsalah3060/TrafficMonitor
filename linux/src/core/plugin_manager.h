#pragma once

#include "tm_plugin_api.h"

#ifndef Q_MOC_RUN
#include <filesystem>
#endif
#include <string>
#include <vector>

namespace tm_linux {

struct LoadedPluginItem {
    std::string plugin_id;
    std::string item_id;
    std::string name;
    std::string label;
    std::string value;
};

struct LoadedPluginInfo {
    std::string id;
    std::string name;
    std::string description;
    std::string author;
    std::string version;
    std::filesystem::path library_path;
    bool enabled = true;
};

class PluginManager {
public:
    PluginManager() = default;
    ~PluginManager();

    PluginManager(const PluginManager&) = delete;
    PluginManager& operator=(const PluginManager&) = delete;

    // Scans directories for *.so plugin libraries and loads valid ABI-compatible ones.
    std::size_t LoadFromDirectories(const std::vector<std::filesystem::path>& dirs);

    // Attempts to load a single .so file. Returns false on invalid/incompatible ABI.
    bool LoadLibrary(const std::filesystem::path& so_path, std::string* error_out = nullptr);

    void UnloadAll();

    void SetPluginEnabled(const std::string& plugin_id, bool enabled);
    bool IsPluginEnabled(const std::string& plugin_id) const;

    // Polls DataRequired() on all enabled plugins and collects their display items.
    std::vector<LoadedPluginItem> PollEnabledItems();

    std::vector<LoadedPluginInfo> ListPlugins() const;

    PluginOptionsResult ShowPluginOptions(const std::string& plugin_id, void* parent_handle);

private:
    struct PluginRecord {
        void* dl_handle = nullptr;
        ITMPlugin* instance = nullptr;
        TMDestroyPluginFn destroy_fn = nullptr;
        LoadedPluginInfo info;
    };

    std::vector<PluginRecord> plugins_;
};

}  // namespace tm_linux

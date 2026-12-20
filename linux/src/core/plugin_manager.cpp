#include "core/plugin_manager.h"

#include <dlfcn.h>

#include <algorithm>
#include <set>

namespace tm_linux {

namespace {

#ifdef __APPLE__
constexpr const char* kPluginExtension = ".dylib";
#else
constexpr const char* kPluginExtension = ".so";
#endif

std::string SafeStr(const char* s) {
    return (s != nullptr) ? std::string(s) : std::string{};
}

}  // namespace

PluginManager::~PluginManager() {
    UnloadAll();
}

std::size_t PluginManager::LoadFromDirectories(const std::vector<std::filesystem::path>& dirs) {
    std::size_t loaded_count = 0;
    std::set<std::string> seen_ids;
    for (const auto& existing : plugins_) {
        seen_ids.insert(existing.info.id);
    }

    for (const auto& dir : dirs) {
        std::error_code ec;
        if (!std::filesystem::is_directory(dir, ec)) {
            continue;
        }
        std::vector<std::filesystem::path> candidates;
        for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
            if (!entry.is_regular_file(ec)) {
                continue;
            }
            if (entry.path().extension() == kPluginExtension) {
                candidates.push_back(entry.path());
            }
        }
        std::sort(candidates.begin(), candidates.end());
        for (const auto& so_path : candidates) {
            if (LoadLibrary(so_path)) {
                ++loaded_count;
            }
        }
    }
    return loaded_count;
}

bool PluginManager::LoadLibrary(const std::filesystem::path& so_path, std::string* error_out) {
    void* handle = ::dlopen(so_path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!handle) {
        if (error_out) {
            const char* err = ::dlerror();
            *error_out = err ? err : "dlopen failed";
        }
        return false;
    }

    auto ver_fn = reinterpret_cast<TMGetPluginApiVersionFn>(
        ::dlsym(handle, "TMGetPluginApiVersion"));
    auto create_fn = reinterpret_cast<TMCreatePluginFn>(::dlsym(handle, "TMCreatePlugin"));
    auto destroy_fn = reinterpret_cast<TMDestroyPluginFn>(::dlsym(handle, "TMDestroyPlugin"));

    if (!ver_fn || !create_fn) {
        if (error_out) {
            *error_out = "Missing TMGetPluginApiVersion or TMCreatePlugin symbol";
        }
        ::dlclose(handle);
        return false;
    }

    const uint32_t api_ver = ver_fn();
    if (api_ver != TM_PLUGIN_API_VERSION) {
        if (error_out) {
            *error_out = "Incompatible plugin ABI version";
        }
        ::dlclose(handle);
        return false;
    }

    ITMPlugin* instance = create_fn();
    if (!instance) {
        if (error_out) {
            *error_out = "TMCreatePlugin returned null";
        }
        ::dlclose(handle);
        return false;
    }

    LoadedPluginInfo info;
    info.library_path = so_path;
    info.id = SafeStr(instance->GetInfo(PluginInfoIndex::Id));
    if (info.id.empty()) {
        info.id = so_path.stem().string();
    }
    info.name = SafeStr(instance->GetInfo(PluginInfoIndex::Name));
    if (info.name.empty()) {
        info.name = info.id;
    }
    info.description = SafeStr(instance->GetInfo(PluginInfoIndex::Description));
    info.author = SafeStr(instance->GetInfo(PluginInfoIndex::Author));
    info.version = SafeStr(instance->GetInfo(PluginInfoIndex::Version));
    info.enabled = true;

    // Avoid duplicate plugin IDs across user and system directories
    for (const auto& existing : plugins_) {
        if (existing.info.id == info.id) {
            if (destroy_fn) {
                destroy_fn(instance);
            } else {
                delete instance;
            }
            ::dlclose(handle);
            return false;
        }
    }

    plugins_.push_back(PluginRecord{handle, instance, destroy_fn, std::move(info)});
    return true;
}

void PluginManager::UnloadAll() {
    for (auto& rec : plugins_) {
        if (rec.instance) {
            if (rec.destroy_fn) {
                rec.destroy_fn(rec.instance);
            } else {
                delete rec.instance;
            }
            rec.instance = nullptr;
        }
        if (rec.dl_handle) {
            ::dlclose(rec.dl_handle);
            rec.dl_handle = nullptr;
        }
    }
    plugins_.clear();
}

void PluginManager::SetPluginEnabled(const std::string& plugin_id, bool enabled) {
    for (auto& rec : plugins_) {
        if (rec.info.id == plugin_id) {
            rec.info.enabled = enabled;
            return;
        }
    }
}

bool PluginManager::IsPluginEnabled(const std::string& plugin_id) const {
    for (const auto& rec : plugins_) {
        if (rec.info.id == plugin_id) {
            return rec.info.enabled;
        }
    }
    return false;
}

std::vector<LoadedPluginItem> PluginManager::PollEnabledItems() {
    std::vector<LoadedPluginItem> items;
    for (auto& rec : plugins_) {
        if (!rec.info.enabled || !rec.instance) {
            continue;
        }
        rec.instance->DataRequired();
        for (int idx = 0; idx < 32; ++idx) {
            IPluginItem* item = rec.instance->GetItem(idx);
            if (!item) {
                break;
            }
            LoadedPluginItem snap;
            snap.plugin_id = rec.info.id;
            snap.item_id = SafeStr(item->GetItemId());
            snap.name = SafeStr(item->GetItemName());
            snap.label = SafeStr(item->GetItemLabelText());
            snap.value = SafeStr(item->GetItemValueText());
            items.push_back(std::move(snap));
        }
    }
    return items;
}

std::vector<LoadedPluginInfo> PluginManager::ListPlugins() const {
    std::vector<LoadedPluginInfo> out;
    out.reserve(plugins_.size());
    for (const auto& rec : plugins_) {
        out.push_back(rec.info);
    }
    return out;
}

PluginOptionsResult PluginManager::ShowPluginOptions(const std::string& plugin_id,
                                                     void* parent_handle) {
    for (auto& rec : plugins_) {
        if (rec.info.id == plugin_id && rec.instance) {
            return rec.instance->ShowOptionsDialog(parent_handle);
        }
    }
    return PluginOptionsResult::NotSupported;
}

}  // namespace tm_linux

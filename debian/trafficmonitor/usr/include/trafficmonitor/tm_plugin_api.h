#pragma once

#include <cstdint>

#define TM_PLUGIN_API_VERSION 1u

#if defined(__GNUC__) || defined(__clang__)
#define TM_PLUGIN_EXPORT __attribute__((visibility("default")))
#else
#define TM_PLUGIN_EXPORT
#endif

namespace tm_linux {

enum class PluginInfoIndex : int {
    Name = 0,
    Description = 1,
    Author = 2,
    Copyright = 3,
    Version = 4,
    Url = 5,
    Id = 6,
};

enum class PluginMouseEvent : int {
    LeftClick = 0,
    RightClick = 1,
    DoubleClick = 2,
};

enum class PluginOptionsResult : int {
    NotSupported = 0,
    Accepted = 1,
    Rejected = 2,
};

class IPluginItem {
public:
    virtual ~IPluginItem() = default;

    virtual const char* GetItemName() const = 0;
    virtual const char* GetItemId() const = 0;
    virtual const char* GetItemLabelText() const = 0;
    virtual const char* GetItemValueText() const = 0;
    virtual const char* GetItemValueSampleText() const = 0;

    virtual bool OnMouseEvent(PluginMouseEvent /*event*/, int /*x*/, int /*y*/) { return false; }
};

class ITMPlugin {
public:
    virtual ~ITMPlugin() = default;

    // Returns the i-th item exposed by this plugin, or nullptr when index is out of range.
    virtual IPluginItem* GetItem(int index) = 0;

    // Called periodically (default 1 Hz) to refresh telemetry data.
    virtual void DataRequired() = 0;

    // Returns UTF-8 metadata string for the requested index (empty string if N/A).
    virtual const char* GetInfo(PluginInfoIndex index) const = 0;

    // Optional configuration dialog hook.
    virtual PluginOptionsResult ShowOptionsDialog(void* /*parent_handle*/) {
        return PluginOptionsResult::NotSupported;
    }
};

}  // namespace tm_linux

extern "C" {
using TMGetPluginApiVersionFn = uint32_t (*)();
using TMCreatePluginFn = tm_linux::ITMPlugin* (*)();
using TMDestroyPluginFn = void (*)(tm_linux::ITMPlugin*);
}

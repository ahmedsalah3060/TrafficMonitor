#include "tm_plugin_api.h"

#include <ctime>
#include <string>

namespace {

class DemoTimeItem : public tm_linux::IPluginItem {
public:
    const char* GetItemName() const override { return "Demo Clock"; }
    const char* GetItemId() const override { return "demo_clock"; }
    const char* GetItemLabelText() const override { return "Time: "; }
    const char* GetItemValueText() const override { return value_.c_str(); }
    const char* GetItemValueSampleText() const override { return "12:34:56"; }

    void Refresh() {
        const std::time_t now = std::time(nullptr);
        std::tm local_tm{};
        localtime_r(&now, &local_tm);
        char buf[16] = {};
        if (std::strftime(buf, sizeof(buf), "%H:%M:%S", &local_tm) > 0) {
            value_ = buf;
        }
    }

private:
    std::string value_ = "00:00:00";
};

class DemoPlugin : public tm_linux::ITMPlugin {
public:
    tm_linux::IPluginItem* GetItem(int index) override {
        return (index == 0) ? &item_ : nullptr;
    }

    void DataRequired() override { item_.Refresh(); }

    const char* GetInfo(tm_linux::PluginInfoIndex index) const override {
        switch (index) {
            case tm_linux::PluginInfoIndex::Name:
                return "Plugin Demo";
            case tm_linux::PluginInfoIndex::Description:
                return "Reference template plugin displaying the current local time.";
            case tm_linux::PluginInfoIndex::Author:
                return "TrafficMonitor Linux";
            case tm_linux::PluginInfoIndex::Version:
                return "1.0.0";
            case tm_linux::PluginInfoIndex::Id:
                return "demo";
            default:
                return "";
        }
    }

private:
    DemoTimeItem item_;
};

}  // namespace

extern "C" {

TM_PLUGIN_EXPORT uint32_t TMGetPluginApiVersion() {
    return TM_PLUGIN_API_VERSION;
}

TM_PLUGIN_EXPORT tm_linux::ITMPlugin* TMCreatePlugin() {
    return new DemoPlugin();
}

TM_PLUGIN_EXPORT void TMDestroyPlugin(tm_linux::ITMPlugin* plugin) {
    delete plugin;
}

}  // extern "C"

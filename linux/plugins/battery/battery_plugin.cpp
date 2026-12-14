#include "tm_plugin_api.h"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <string>

namespace {

std::string ReadTrimmed(const std::filesystem::path& p) {
    std::ifstream ifs(p);
    if (!ifs.is_open()) {
        return {};
    }
    std::string line;
    std::getline(ifs, line);
    while (!line.empty() && std::isspace(static_cast<unsigned char>(line.back()))) {
        line.pop_back();
    }
    return line;
}

class BatteryItem : public tm_linux::IPluginItem {
public:
    const char* GetItemName() const override { return "Battery"; }
    const char* GetItemId() const override { return "battery_status"; }
    const char* GetItemLabelText() const override { return "BAT: "; }
    const char* GetItemValueText() const override { return value_.c_str(); }
    const char* GetItemValueSampleText() const override { return "100% AC"; }

    void Refresh() {
        namespace fs = std::filesystem;
        std::error_code ec;
        const fs::path root("/sys/class/power_supply");
        if (!fs::is_directory(root, ec)) {
            value_ = "AC";
            return;
        }
        for (const auto& entry : fs::directory_iterator(root, ec)) {
            const std::string name = entry.path().filename().string();
            if (name.rfind("BAT", 0) == 0) {
                const std::string cap = ReadTrimmed(entry.path() / "capacity");
                const std::string status = ReadTrimmed(entry.path() / "status");
                if (!cap.empty()) {
                    std::string suffix;
                    if (status == "Charging") {
                        suffix = "+";
                    } else if (status == "Discharging") {
                        suffix = "-";
                    }
                    value_ = cap + "%" + suffix;
                    return;
                }
            }
        }
        value_ = "AC";
    }

private:
    std::string value_ = "--";
};

class BatteryPlugin : public tm_linux::ITMPlugin {
public:
    tm_linux::IPluginItem* GetItem(int index) override {
        return (index == 0) ? &item_ : nullptr;
    }

    void DataRequired() override { item_.Refresh(); }

    const char* GetInfo(tm_linux::PluginInfoIndex index) const override {
        switch (index) {
            case tm_linux::PluginInfoIndex::Name:
                return "Battery Monitor";
            case tm_linux::PluginInfoIndex::Description:
                return "Displays laptop battery charge and charging state from sysfs.";
            case tm_linux::PluginInfoIndex::Author:
                return "TrafficMonitor Linux";
            case tm_linux::PluginInfoIndex::Version:
                return "1.0.0";
            case tm_linux::PluginInfoIndex::Id:
                return "battery";
            default:
                return "";
        }
    }

private:
    BatteryItem item_;
};

}  // namespace

extern "C" {

TM_PLUGIN_EXPORT uint32_t TMGetPluginApiVersion() {
    return TM_PLUGIN_API_VERSION;
}

TM_PLUGIN_EXPORT tm_linux::ITMPlugin* TMCreatePlugin() {
    return new BatteryPlugin();
}

TM_PLUGIN_EXPORT void TMDestroyPlugin(tm_linux::ITMPlugin* plugin) {
    delete plugin;
}

}  // extern "C"

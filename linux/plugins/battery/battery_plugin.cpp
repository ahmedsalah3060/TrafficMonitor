#include "tm_plugin_api.h"

#include <string>

#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/ps/IOPSKeys.h>
#include <IOKit/ps/IOPowerSources.h>
#else
#include <cctype>
#include <filesystem>
#include <fstream>
#endif

namespace {

#ifndef __APPLE__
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
#endif

class BatteryItem : public tm_linux::IPluginItem {
public:
    const char* GetItemName() const override { return "Battery"; }
    const char* GetItemId() const override { return "battery_status"; }
    const char* GetItemLabelText() const override { return "BAT: "; }
    const char* GetItemValueText() const override { return value_.c_str(); }
    const char* GetItemValueSampleText() const override { return "100% AC"; }

    void Refresh() {
#ifdef __APPLE__
        CFTypeRef power_info = IOPSCopyPowerSourcesInfo();
        if (!power_info) {
            value_ = "AC";
            return;
        }

        CFArrayRef power_sources = IOPSCopyPowerSourcesList(power_info);
        if (!power_sources) {
            CFRelease(power_info);
            value_ = "AC";
            return;
        }

        std::string result = "AC";
        const CFIndex count = CFArrayGetCount(power_sources);
        for (CFIndex i = 0; i < count; ++i) {
            CFTypeRef source = CFArrayGetValueAtIndex(power_sources, i);
            CFDictionaryRef desc = IOPSGetPowerSourceDescription(power_info, source);
            if (!desc) {
                continue;
            }

            CFTypeRef type_ref = CFDictionaryGetValue(desc, CFSTR(kIOPSTypeKey));
            if (!type_ref || CFGetTypeID(type_ref) != CFStringGetTypeID() ||
                CFStringCompare(static_cast<CFStringRef>(type_ref),
                                CFSTR(kIOPSInternalBatteryType), 0) != kCFCompareEqualTo) {
                continue;
            }

            int current_cap = -1;
            int max_cap = -1;
            bool has_current = false;
            bool has_max = false;
            CFTypeRef cur_ref = CFDictionaryGetValue(desc, CFSTR(kIOPSCurrentCapacityKey));
            CFTypeRef max_ref = CFDictionaryGetValue(desc, CFSTR(kIOPSMaxCapacityKey));
            if (cur_ref && CFGetTypeID(cur_ref) == CFNumberGetTypeID()) {
                has_current = CFNumberGetValue(static_cast<CFNumberRef>(cur_ref), kCFNumberIntType,
                                               &current_cap);
            }
            if (max_ref && CFGetTypeID(max_ref) == CFNumberGetTypeID()) {
                has_max =
                    CFNumberGetValue(static_cast<CFNumberRef>(max_ref), kCFNumberIntType, &max_cap);
            }

            if (has_current && has_max && current_cap >= 0 && max_cap > 0) {
                int pct = (current_cap * 100) / max_cap;
                if (pct < 0) {
                    pct = 0;
                } else if (pct > 100) {
                    pct = 100;
                }

                bool is_charging = false;
                CFTypeRef charging_ref = CFDictionaryGetValue(desc, CFSTR(kIOPSIsChargingKey));
                if (charging_ref && CFGetTypeID(charging_ref) == CFBooleanGetTypeID()) {
                    is_charging = CFBooleanGetValue(static_cast<CFBooleanRef>(charging_ref));
                }

                bool on_battery = false;
                CFTypeRef state_ref = CFDictionaryGetValue(desc, CFSTR(kIOPSPowerSourceStateKey));
                if (state_ref && CFGetTypeID(state_ref) == CFStringGetTypeID()) {
                    on_battery =
                        (CFStringCompare(static_cast<CFStringRef>(state_ref),
                                         CFSTR(kIOPSBatteryPowerValue), 0) == kCFCompareEqualTo);
                }

                std::string suffix;
                if (is_charging) {
                    suffix = "+";
                } else if (on_battery) {
                    suffix = "-";
                }

                result = std::to_string(pct) + "%" + suffix;
                break;
            }
        }

        CFRelease(power_sources);
        CFRelease(power_info);
        value_ = result;
#else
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
#endif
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

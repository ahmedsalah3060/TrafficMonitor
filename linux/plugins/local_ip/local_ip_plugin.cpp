#include "tm_plugin_api.h"

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <cstring>
#include <string>

namespace {

class LocalIpItem : public tm_linux::IPluginItem {
public:
    const char* GetItemName() const override { return "Local IP"; }
    const char* GetItemId() const override { return "local_ipv4"; }
    const char* GetItemLabelText() const override { return "IP: "; }
    const char* GetItemValueText() const override { return value_.c_str(); }
    const char* GetItemValueSampleText() const override { return "192.168.1.100"; }

    void Refresh() {
        struct ifaddrs* ifaddr = nullptr;
        if (::getifaddrs(&ifaddr) != 0 || !ifaddr) {
            value_ = "--";
            return;
        }
        std::string found;
        for (struct ifaddrs* ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next) {
            if (!ifa->ifa_addr || ifa->ifa_addr->sa_family != AF_INET) {
                continue;
            }
            if ((ifa->ifa_flags & IFF_LOOPBACK) != 0 || (ifa->ifa_flags & IFF_UP) == 0) {
                continue;
            }
            char buf[INET_ADDRSTRLEN] = {};
            const auto* sin = reinterpret_cast<const struct sockaddr_in*>(ifa->ifa_addr);
            if (::inet_ntop(AF_INET, &sin->sin_addr, buf, sizeof(buf))) {
                found = buf;
                break;
            }
        }
        ::freeifaddrs(ifaddr);
        value_ = found.empty() ? "127.0.0.1" : found;
    }

private:
    std::string value_ = "--";
};

class LocalIpPlugin : public tm_linux::ITMPlugin {
public:
    tm_linux::IPluginItem* GetItem(int index) override {
        return (index == 0) ? &item_ : nullptr;
    }

    void DataRequired() override { item_.Refresh(); }

    const char* GetInfo(tm_linux::PluginInfoIndex index) const override {
        switch (index) {
            case tm_linux::PluginInfoIndex::Name:
                return "Local IP Address";
            case tm_linux::PluginInfoIndex::Description:
                return "Displays the active local IPv4 address.";
            case tm_linux::PluginInfoIndex::Author:
                return "TrafficMonitor Linux";
            case tm_linux::PluginInfoIndex::Version:
                return "1.0.0";
            case tm_linux::PluginInfoIndex::Id:
                return "local_ip";
            default:
                return "";
        }
    }

private:
    LocalIpItem item_;
};

}  // namespace

extern "C" {

TM_PLUGIN_EXPORT uint32_t TMGetPluginApiVersion() {
    return TM_PLUGIN_API_VERSION;
}

TM_PLUGIN_EXPORT tm_linux::ITMPlugin* TMCreatePlugin() {
    return new LocalIpPlugin();
}

TM_PLUGIN_EXPORT void TMDestroyPlugin(tm_linux::ITMPlugin* plugin) {
    delete plugin;
}

}  // extern "C"

#include "telemetry/net_details.h"

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <sstream>

namespace tm_linux {

namespace {

std::string ReadTrimmedFile(const std::filesystem::path& p) {
    std::ifstream ifs(p);
    if (!ifs.is_open()) {
        return {};
    }
    std::string line;
    std::getline(ifs, line);
    while (!line.empty() && std::isspace(static_cast<unsigned char>(line.back()))) {
        line.pop_back();
    }
    std::size_t start = 0;
    while (start < line.size() && std::isspace(static_cast<unsigned char>(line[start]))) {
        ++start;
    }
    return line.substr(start);
}

int ReadIntFile(const std::filesystem::path& p, int fallback) {
    const std::string s = ReadTrimmedFile(p);
    if (s.empty()) {
        return fallback;
    }
    try {
        return std::stoi(s);
    } catch (...) {
        return fallback;
    }
}

uint64_t ReadUint64File(const std::filesystem::path& p, uint64_t fallback) {
    const std::string s = ReadTrimmedFile(p);
    if (s.empty()) {
        return fallback;
    }
    try {
        return static_cast<uint64_t>(std::stoull(s));
    } catch (...) {
        return fallback;
    }
}

}  // namespace

bool ReadInterfaceSysfsDetails(const std::filesystem::path& sys_net_root,
                               const std::string& iface_name,
                               InterfaceDetails& out) {
    std::error_code ec;
    const std::filesystem::path dir = sys_net_root / iface_name;
    if (!std::filesystem::is_directory(dir, ec)) {
        return false;
    }

    out.name = iface_name;
    out.operstate = ReadTrimmedFile(dir / "operstate");
    out.mac_address = ReadTrimmedFile(dir / "address");
    out.mtu = ReadIntFile(dir / "mtu", 0);
    const int speed = ReadIntFile(dir / "speed", -1);
    out.link_speed_mbps = (speed > 0) ? speed : -1;

    const std::filesystem::path stats = dir / "statistics";
    out.rx_bytes = ReadUint64File(stats / "rx_bytes", 0);
    out.tx_bytes = ReadUint64File(stats / "tx_bytes", 0);
    out.rx_packets = ReadUint64File(stats / "rx_packets", 0);
    out.tx_packets = ReadUint64File(stats / "tx_packets", 0);
    return true;
}

std::vector<InterfaceDetails> QueryAllInterfaceDetails(const std::filesystem::path& sys_net_root) {
    std::map<std::string, InterfaceDetails> by_name;

    std::error_code ec;
    if (std::filesystem::is_directory(sys_net_root, ec)) {
        for (const auto& entry : std::filesystem::directory_iterator(sys_net_root, ec)) {
            const std::string name = entry.path().filename().string();
            InterfaceDetails d;
            if (ReadInterfaceSysfsDetails(sys_net_root, name, d)) {
                by_name[name] = std::move(d);
            }
        }
    }

    struct ifaddrs* ifaddr = nullptr;
    if (::getifaddrs(&ifaddr) == 0 && ifaddr != nullptr) {
        for (struct ifaddrs* ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next) {
            if (!ifa->ifa_name || !ifa->ifa_addr) {
                continue;
            }
            const std::string name(ifa->ifa_name);
            auto& d = by_name[name];
            if (d.name.empty()) {
                d.name = name;
            }

            char host[INET6_ADDRSTRLEN] = {};
            if (ifa->ifa_addr->sa_family == AF_INET) {
                const auto* sin = reinterpret_cast<const struct sockaddr_in*>(ifa->ifa_addr);
                if (::inet_ntop(AF_INET, &sin->sin_addr, host, sizeof(host))) {
                    d.ipv4_addresses.emplace_back(host);
                }
            } else if (ifa->ifa_addr->sa_family == AF_INET6) {
                const auto* sin6 = reinterpret_cast<const struct sockaddr_in6*>(ifa->ifa_addr);
                if (::inet_ntop(AF_INET6, &sin6->sin6_addr, host, sizeof(host))) {
                    d.ipv6_addresses.emplace_back(host);
                }
            }
        }
        ::freeifaddrs(ifaddr);
    }

    std::vector<InterfaceDetails> result;
    result.reserve(by_name.size());
    for (auto& [k, v] : by_name) {
        result.push_back(std::move(v));
    }
    return result;
}

}  // namespace tm_linux

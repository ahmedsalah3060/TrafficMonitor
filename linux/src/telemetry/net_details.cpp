#include "telemetry/net_details.h"

#include <arpa/inet.h>
#include <ifaddrs.h>
#ifdef __APPLE__
#include <net/if.h>
#include <net/if_dl.h>
#include <net/route.h>
#include <sys/sysctl.h>
#endif
#include <netinet/in.h>
#include <sys/socket.h>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdio>
#include <cstring>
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
    out.rx_errors = ReadUint64File(stats / "rx_errors", 0);
    out.tx_errors = ReadUint64File(stats / "tx_errors", 0);
    return true;
}

std::vector<InterfaceDetails> QueryAllInterfaceDetails(const std::filesystem::path& sys_net_root) {
    std::map<std::string, InterfaceDetails> by_name;

#ifdef __APPLE__
    if (sys_net_root != "/sys/class/net") {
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
    }

    // Read 64-bit interface counters and link metadata via NET_RT_IFLIST2.
    {
        int mib[6] = {CTL_NET, PF_ROUTE, 0, 0, NET_RT_IFLIST2, 0};
        std::size_t len = 0;
        if (::sysctl(mib, 6, nullptr, &len, nullptr, 0) == 0 && len > 0) {
            std::vector<char> buf(len);
            if (::sysctl(mib, 6, buf.data(), &len, nullptr, 0) == 0) {
                const char* ptr = buf.data();
                const char* end = buf.data() + len;
                while (ptr + sizeof(struct if_msghdr) <= end) {
                    struct if_msghdr ifm{};
                    std::memcpy(&ifm, ptr, sizeof(ifm));
                    if (ifm.ifm_msglen == 0 || ptr + ifm.ifm_msglen > end) {
                        break;
                    }
                    if (ifm.ifm_type == RTM_IFINFO2 &&
                        ifm.ifm_msglen >= sizeof(struct if_msghdr2)) {
                        struct if_msghdr2 ifm2{};
                        std::memcpy(&ifm2, ptr, sizeof(ifm2));
                        if ((ifm2.ifm_addrs & RTA_IFP) != 0) {
                            const char* msg_end = ptr + ifm2.ifm_msglen;
                            const char* sdl_ptr = ptr + sizeof(struct if_msghdr2);
                            if (sdl_ptr + offsetof(struct sockaddr_dl, sdl_data) <= msg_end) {
                                auto* sdl = reinterpret_cast<struct sockaddr_dl*>(
                                    const_cast<char*>(sdl_ptr));
                                const std::size_t sdl_avail =
                                    static_cast<std::size_t>(msg_end - sdl_ptr);
                                const std::size_t sdl_min_len =
                                    offsetof(struct sockaddr_dl, sdl_data) +
                                    static_cast<std::size_t>(sdl->sdl_nlen) +
                                    static_cast<std::size_t>(sdl->sdl_alen);
                                if (sdl->sdl_family == AF_LINK &&
                                    sdl->sdl_len <= sdl_avail &&
                                    sdl->sdl_len >= sdl_min_len &&
                                    sdl->sdl_nlen > 0) {
                                    const std::string name(
                                        sdl->sdl_data, static_cast<std::size_t>(sdl->sdl_nlen));
                                    auto& d = by_name[name];
                                    d.name = name;
                                    const bool is_up = (ifm2.ifm_flags & IFF_UP) != 0;
                                    const bool is_running = (ifm2.ifm_flags & IFF_RUNNING) != 0;
                                    d.operstate = (is_up && is_running) ? "up" : "down";
                                    if (sdl->sdl_alen == 6) {
                                        const auto* mac =
                                            reinterpret_cast<const unsigned char*>(LLADDR(sdl));
                                        char mac_buf[32] = {};
                                        std::snprintf(mac_buf, sizeof(mac_buf),
                                                      "%02x:%02x:%02x:%02x:%02x:%02x",
                                                      mac[0], mac[1], mac[2],
                                                      mac[3], mac[4], mac[5]);
                                        d.mac_address = mac_buf;
                                    }
                                    d.mtu = static_cast<int>(ifm2.ifm_data.ifi_mtu);
                                    if (ifm2.ifm_data.ifi_baudrate > 0) {
                                        const uint64_t mbps =
                                            static_cast<uint64_t>(ifm2.ifm_data.ifi_baudrate) /
                                            1000000ULL;
                                        d.link_speed_mbps = (mbps > 0) ? static_cast<int>(mbps) : -1;
                                    }
                                    d.rx_bytes = static_cast<uint64_t>(ifm2.ifm_data.ifi_ibytes);
                                    d.tx_bytes = static_cast<uint64_t>(ifm2.ifm_data.ifi_obytes);
                                    d.rx_packets = static_cast<uint64_t>(ifm2.ifm_data.ifi_ipackets);
                                    d.tx_packets = static_cast<uint64_t>(ifm2.ifm_data.ifi_opackets);
                                    d.rx_errors = static_cast<uint64_t>(ifm2.ifm_data.ifi_ierrors);
                                    d.tx_errors = static_cast<uint64_t>(ifm2.ifm_data.ifi_oerrors);
                                }
                            }
                        }
                    }
                    ptr += ifm.ifm_msglen;
                }
            }
        }
    }
#else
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
#endif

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
#ifdef __APPLE__
            else if (ifa->ifa_addr->sa_family == AF_LINK) {
                if (d.operstate.empty()) {
                    const bool is_up = (ifa->ifa_flags & IFF_UP) != 0;
                    const bool is_running = (ifa->ifa_flags & IFF_RUNNING) != 0;
                    d.operstate = (is_up && is_running) ? "up" : "down";
                }

                if (d.mac_address.empty()) {
                    auto* sdl = reinterpret_cast<struct sockaddr_dl*>(ifa->ifa_addr);
                    const std::size_t sdl_min_len =
                        offsetof(struct sockaddr_dl, sdl_data) +
                        static_cast<std::size_t>(sdl->sdl_nlen) +
                        static_cast<std::size_t>(sdl->sdl_alen);
                    if (sdl->sdl_alen == 6 && sdl->sdl_len >= sdl_min_len) {
                        const auto* mac = reinterpret_cast<const unsigned char*>(LLADDR(sdl));
                        char mac_buf[32] = {};
                        std::snprintf(mac_buf, sizeof(mac_buf), "%02x:%02x:%02x:%02x:%02x:%02x",
                                      mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
                        d.mac_address = mac_buf;
                    }
                }

                if (d.mtu == 0 && ifa->ifa_data != nullptr) {
                    const auto* data = reinterpret_cast<const struct if_data*>(ifa->ifa_data);
                    d.mtu = static_cast<int>(data->ifi_mtu);
                    if (d.link_speed_mbps < 0 && data->ifi_baudrate > 0) {
                        const uint64_t mbps =
                            static_cast<uint64_t>(data->ifi_baudrate) / 1000000ULL;
                        d.link_speed_mbps = (mbps > 0) ? static_cast<int>(mbps) : -1;
                    }
                }
            }
#endif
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

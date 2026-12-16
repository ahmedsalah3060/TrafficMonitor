#include "stdafx.h"
#include "ProcessNetMonitor.h"

#include <algorithm>
#include <cstring>

#ifndef COMPILE_FOR_WINXP
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <tcpestats.h>
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "ws2_32.lib")
#endif

namespace
{

std::string WideToUtf8(const std::wstring& wstr)
{
    if (wstr.empty())
        return {};
    const int needed = WideCharToMultiByte(CP_UTF8, 0, wstr.data(), static_cast<int>(wstr.size()),
                                           nullptr, 0, nullptr, nullptr);
    if (needed <= 0)
        return {};
    std::string out(static_cast<std::size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wstr.data(), static_cast<int>(wstr.size()), &out[0], needed,
                        nullptr, nullptr);
    return out;
}

#ifndef COMPILE_FOR_WINXP
bool IsIpv4Loopback(DWORD addr_net_order)
{
    // 127.0.0.0/8 -> first octet in network byte order is low byte on little-endian x86/x64
    return (addr_net_order & 0x000000FFu) == 127u;
}

bool IsIpv6Loopback(const UCHAR addr[16])
{
    for (int i = 0; i < 15; ++i)
    {
        if (addr[i] != 0)
            return false;
    }
    return addr[15] == 1;
}

std::string MakeV4Key(const MIB_TCPROW_OWNER_PID& row)
{
    char buf[96];
    std::snprintf(buf, sizeof(buf), "4:%lu:%lu:%lu:%lu:%lu",
                  static_cast<unsigned long>(row.dwOwningPid),
                  static_cast<unsigned long>(row.dwLocalAddr),
                  static_cast<unsigned long>(row.dwLocalPort),
                  static_cast<unsigned long>(row.dwRemoteAddr),
                  static_cast<unsigned long>(row.dwRemotePort));
    return std::string(buf);
}

std::string MakeV6Key(const MIB_TCP6ROW_OWNER_PID& row)
{
    char buf[160];
    std::snprintf(buf, sizeof(buf), "6:%lu:%02x%02x%02x%02x:%lu:%02x%02x%02x%02x:%lu",
                  static_cast<unsigned long>(row.dwOwningPid),
                  row.ucLocalAddr[0], row.ucLocalAddr[1], row.ucLocalAddr[14], row.ucLocalAddr[15],
                  static_cast<unsigned long>(row.dwLocalPort),
                  row.ucRemoteAddr[0], row.ucRemoteAddr[1], row.ucRemoteAddr[14], row.ucRemoteAddr[15],
                  static_cast<unsigned long>(row.dwRemotePort));
    return std::string(buf);
}
#endif

}  // namespace

CProcessNetMonitor::CProcessNetMonitor(bool include_loopback)
    : m_include_loopback(include_loopback)
{
}

void CProcessNetMonitor::ResetTotals()
{
    m_app_totals.clear();
}

std::string CProcessNetMonitor::ResolveProcessName(uint32_t pid)
{
    if (pid == 0)
        return "System Idle";
    if (pid == 4)
        return "System";

    auto it = m_pid_name_cache.find(pid);
    if (it != m_pid_name_cache.end())
        return it->second;

    std::string name;
#ifndef COMPILE_FOR_WINXP
    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (hProc != nullptr)
    {
        wchar_t path_buf[MAX_PATH * 2];
        DWORD size = static_cast<DWORD>(_countof(path_buf));
        if (QueryFullProcessImageNameW(hProc, 0, path_buf, &size) && size > 0)
        {
            std::wstring full_path(path_buf, size);
            const std::size_t slash = full_path.find_last_of(L"\\/");
            const std::wstring base =
                (slash != std::wstring::npos) ? full_path.substr(slash + 1) : full_path;
            name = WideToUtf8(base);
        }
        CloseHandle(hProc);
    }
#endif
    if (name.empty())
    {
        name = "PID " + std::to_string(pid);
    }
    if (m_pid_name_cache.size() > 1024)
    {
        m_pid_name_cache.clear();
    }
    m_pid_name_cache[pid] = name;
    return name;
}

WinProcessTrafficSnapshot CProcessNetMonitor::Sample(double elapsed_sec)
{
    WinProcessTrafficSnapshot snap;
#ifdef COMPILE_FOR_WINXP
    (void)elapsed_sec;
    return snap;
#else
    if (elapsed_sec <= 0.0)
        elapsed_sec = 1.0;

    std::unordered_map<std::string, ConnCounters> next_conns;
    std::unordered_map<std::string, WinAppNetworkUsage> by_app;

    auto process_delta = [&](const std::string& conn_key, uint32_t pid,
                             uint64_t bytes_rx, uint64_t bytes_tx, bool estats_ok) {
        const std::string app_name = ResolveProcessName(pid);
        auto& usage = by_app[app_name];
        usage.app_name = app_name;
        usage.active_connections += 1;

        uint64_t delta_rx = 0;
        uint64_t delta_tx = 0;
        auto prev_it = m_prev_conns.find(conn_key);
        if (m_has_previous && prev_it != m_prev_conns.end())
        {
            if (bytes_rx >= prev_it->second.bytes_rx)
                delta_rx = bytes_rx - prev_it->second.bytes_rx;
            if (bytes_tx >= prev_it->second.bytes_tx)
                delta_tx = bytes_tx - prev_it->second.bytes_tx;
        }
        usage.delta_rx_bytes += delta_rx;
        usage.delta_tx_bytes += delta_tx;

        next_conns[conn_key] = ConnCounters{ bytes_rx, bytes_tx, estats_ok };
    };

    // 1. IPv4 TCP connections
    {
        DWORD size = 0;
        DWORD rc = GetExtendedTcpTable(nullptr, &size, FALSE, AF_INET,
                                       TCP_TABLE_OWNER_PID_CONNECTIONS, 0);
        if (rc == ERROR_INSUFFICIENT_BUFFER && size > 0)
        {
            std::vector<BYTE> buf(size);
            rc = GetExtendedTcpTable(buf.data(), &size, FALSE, AF_INET,
                                     TCP_TABLE_OWNER_PID_CONNECTIONS, 0);
            if (rc == NO_ERROR)
            {
                const auto* table = reinterpret_cast<const MIB_TCPTABLE_OWNER_PID*>(buf.data());
                for (DWORD i = 0; i < table->dwNumEntries; ++i)
                {
                    const auto& row = table->table[i];
                    if (row.dwState != MIB_TCP_STATE_ESTAB &&
                        row.dwState != MIB_TCP_STATE_CLOSE_WAIT &&
                        row.dwState != MIB_TCP_STATE_FIN_WAIT1 &&
                        row.dwState != MIB_TCP_STATE_FIN_WAIT2)
                    {
                        continue;
                    }
                    if (!m_include_loopback && IsIpv4Loopback(row.dwLocalAddr) &&
                        IsIpv4Loopback(row.dwRemoteAddr))
                    {
                        continue;
                    }

                    MIB_TCPROW estats_row{};
                    estats_row.dwState = row.dwState;
                    estats_row.dwLocalAddr = row.dwLocalAddr;
                    estats_row.dwLocalPort = row.dwLocalPort;
                    estats_row.dwRemoteAddr = row.dwRemoteAddr;
                    estats_row.dwRemotePort = row.dwRemotePort;

                    const std::string key = MakeV4Key(row);
                    auto prev_it = m_prev_conns.find(key);
                    bool enabled = (prev_it != m_prev_conns.end() && prev_it->second.estats_enabled);

                    if (!enabled)
                    {
                        TCP_ESTATS_DATA_RW_v0 rw{};
                        rw.EnableCollection = TRUE;
                        if (SetPerTcpConnectionEStats(&estats_row, TcpConnectionEstatsData,
                                                      reinterpret_cast<PUCHAR>(&rw), 0, sizeof(rw),
                                                      0) == NO_ERROR)
                        {
                            enabled = true;
                        }
                    }

                    uint64_t bytes_rx = 0;
                    uint64_t bytes_tx = 0;
                    if (enabled)
                    {
                        TCP_ESTATS_DATA_RW_v0 rw{};
                        TCP_ESTATS_DATA_ROD_v0 rod{};
                        if (GetPerTcpConnectionEStats(&estats_row, TcpConnectionEstatsData,
                                                      reinterpret_cast<PUCHAR>(&rw), 0, sizeof(rw),
                                                      nullptr, 0, 0,
                                                      reinterpret_cast<PUCHAR>(&rod), 0,
                                                      sizeof(rod)) == NO_ERROR &&
                            rw.EnableCollection)
                        {
                            bytes_rx = rod.DataBytesIn;
                            bytes_tx = rod.DataBytesOut;
                        }
                    }

                    process_delta(key, row.dwOwningPid, bytes_rx, bytes_tx, enabled);
                }
            }
        }
    }

    // 2. IPv6 TCP connections
    {
        DWORD size = 0;
        DWORD rc = GetExtendedTcpTable(nullptr, &size, FALSE, AF_INET6,
                                       TCP_TABLE_OWNER_PID_CONNECTIONS, 0);
        if (rc == ERROR_INSUFFICIENT_BUFFER && size > 0)
        {
            std::vector<BYTE> buf(size);
            rc = GetExtendedTcpTable(buf.data(), &size, FALSE, AF_INET6,
                                     TCP_TABLE_OWNER_PID_CONNECTIONS, 0);
            if (rc == NO_ERROR)
            {
                const auto* table = reinterpret_cast<const MIB_TCP6TABLE_OWNER_PID*>(buf.data());
                for (DWORD i = 0; i < table->dwNumEntries; ++i)
                {
                    const auto& row = table->table[i];
                    if (row.dwState != MIB_TCP_STATE_ESTAB &&
                        row.dwState != MIB_TCP_STATE_CLOSE_WAIT &&
                        row.dwState != MIB_TCP_STATE_FIN_WAIT1 &&
                        row.dwState != MIB_TCP_STATE_FIN_WAIT2)
                    {
                        continue;
                    }
                    if (!m_include_loopback && IsIpv6Loopback(row.ucLocalAddr) &&
                        IsIpv6Loopback(row.ucRemoteAddr))
                    {
                        continue;
                    }

                    MIB_TCP6ROW estats_row{};
                    estats_row.State = static_cast<MIB_TCP_STATE>(row.dwState);
                    std::memcpy(&estats_row.LocalAddr, row.ucLocalAddr, 16);
                    estats_row.dwLocalScopeId = row.dwLocalScopeId;
                    estats_row.dwLocalPort = row.dwLocalPort;
                    std::memcpy(&estats_row.RemoteAddr, row.ucRemoteAddr, 16);
                    estats_row.dwRemoteScopeId = row.dwRemoteScopeId;
                    estats_row.dwRemotePort = row.dwRemotePort;

                    const std::string key = MakeV6Key(row);
                    auto prev_it = m_prev_conns.find(key);
                    bool enabled = (prev_it != m_prev_conns.end() && prev_it->second.estats_enabled);

                    if (!enabled)
                    {
                        TCP_ESTATS_DATA_RW_v0 rw{};
                        rw.EnableCollection = TRUE;
                        if (SetPerTcp6ConnectionEStats(&estats_row, TcpConnectionEstatsData,
                                                       reinterpret_cast<PUCHAR>(&rw), 0, sizeof(rw),
                                                       0) == NO_ERROR)
                        {
                            enabled = true;
                        }
                    }

                    uint64_t bytes_rx = 0;
                    uint64_t bytes_tx = 0;
                    if (enabled)
                    {
                        TCP_ESTATS_DATA_RW_v0 rw{};
                        TCP_ESTATS_DATA_ROD_v0 rod{};
                        if (GetPerTcp6ConnectionEStats(&estats_row, TcpConnectionEstatsData,
                                                       reinterpret_cast<PUCHAR>(&rw), 0, sizeof(rw),
                                                       nullptr, 0, 0,
                                                       reinterpret_cast<PUCHAR>(&rod), 0,
                                                       sizeof(rod)) == NO_ERROR &&
                            rw.EnableCollection)
                        {
                            bytes_rx = rod.DataBytesIn;
                            bytes_tx = rod.DataBytesOut;
                        }
                    }

                    process_delta(key, row.dwOwningPid, bytes_rx, bytes_tx, enabled);
                }
            }
        }
    }

    m_prev_conns = std::move(next_conns);
    m_has_previous = true;

    snap.apps.reserve(by_app.size());
    for (auto& kv : by_app)
    {
        auto& u = kv.second;
        u.rx_bytes_per_sec = static_cast<double>(u.delta_rx_bytes) / elapsed_sec;
        u.tx_bytes_per_sec = static_cast<double>(u.delta_tx_bytes) / elapsed_sec;
        auto& tot = m_app_totals[u.app_name];
        tot.total_rx_bytes += u.delta_rx_bytes;
        tot.total_tx_bytes += u.delta_tx_bytes;
        u.total_rx_bytes = tot.total_rx_bytes;
        u.total_tx_bytes = tot.total_tx_bytes;
        snap.apps.push_back(u);
    }

    std::sort(snap.apps.begin(), snap.apps.end(),
              [](const WinAppNetworkUsage& a, const WinAppNetworkUsage& b) {
                  if (a.TotalBytesPerSec() != b.TotalBytesPerSec())
                      return a.TotalBytesPerSec() > b.TotalBytesPerSec();
                  if (a.TotalBytes() != b.TotalBytes())
                      return a.TotalBytes() > b.TotalBytes();
                  return a.app_name < b.app_name;
              });

    if (!snap.apps.empty() && snap.apps.front().TotalBytesPerSec() > 0.0)
    {
        snap.has_active_app = true;
        snap.top_app = snap.apps.front();
    }

    return snap;
#endif
}

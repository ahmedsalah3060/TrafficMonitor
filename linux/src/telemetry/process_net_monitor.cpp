#include "telemetry/process_net_monitor.h"

#ifdef __linux__
#include <arpa/inet.h>
#include <dirent.h>
#include <linux/inet_diag.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <linux/sock_diag.h>
#include <linux/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
#elif defined(__APPLE__)
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <fstream>
#include <set>
#include <sstream>
#include <unordered_set>

namespace tm_linux {

namespace {

#ifdef __linux__
bool IsIpv4Loopback(uint32_t addr_be) {
    const auto* bytes = reinterpret_cast<const uint8_t*>(&addr_be);
    return bytes[0] == 127;
}

bool IsIpv6Loopback(const uint32_t addr_be[4]) {
    const auto* b = reinterpret_cast<const uint8_t*>(addr_be);
    // ::1
    bool is_v6_lo = true;
    for (int i = 0; i < 15; ++i) {
        if (b[i] != 0) {
            is_v6_lo = false;
            break;
        }
    }
    if (is_v6_lo && b[15] == 1) {
        return true;
    }
    // ::ffff:127.x.x.x (IPv4-mapped loopback)
    bool is_v4_mapped = true;
    for (int i = 0; i < 10; ++i) {
        if (b[i] != 0) {
            is_v4_mapped = false;
            break;
        }
    }
    if (is_v4_mapped && b[10] == 0xff && b[11] == 0xff && b[12] == 127) {
        return true;
    }
    return false;
}

bool IsAllDigits(const char* s) {
    if (!s || *s == '\0') {
        return false;
    }
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(s); *p != '\0'; ++p) {
        if (!std::isdigit(*p)) {
            return false;
        }
    }
    return true;
}
#endif  // __linux__

#ifdef __APPLE__
std::string TrimWhitespace(const std::string& s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

std::vector<std::string> SplitCsvLine(const std::string& line) {
    std::vector<std::string> cols;
    std::size_t start = 0;
    while (start <= line.size()) {
        const auto comma = line.find(',', start);
        if (comma == std::string::npos) {
            cols.push_back(TrimWhitespace(line.substr(start)));
            break;
        }
        cols.push_back(TrimWhitespace(line.substr(start, comma - start)));
        start = comma + 1;
    }
    return cols;
}

bool SplitProcessNameAndPid(const std::string& token, std::string& name_out, int& pid_out) {
    const auto dot = token.rfind('.');
    if (dot == std::string::npos || dot == 0 || dot + 1 >= token.size()) {
        return false;
    }
    const std::string pid_str = token.substr(dot + 1);
    for (unsigned char c : pid_str) {
        if (!std::isdigit(c)) {
            return false;
        }
    }
    try {
        const int pid = std::stoi(pid_str);
        if (pid <= 0) {
            return false;
        }
        name_out = token.substr(0, dot);
        pid_out = pid;
        return !name_out.empty();
    } catch (...) {
        return false;
    }
}

std::string RunNettopCommand() {
    int pipefd[2] = {-1, -1};
    if (::pipe(pipefd) != 0) {
        return {};
    }

    const pid_t child = ::fork();
    if (child < 0) {
        ::close(pipefd[0]);
        ::close(pipefd[1]);
        return {};
    }

    if (child == 0) {
        ::close(pipefd[0]);
        if (pipefd[1] != STDOUT_FILENO) {
            ::dup2(pipefd[1], STDOUT_FILENO);
            ::close(pipefd[1]);
        }

        const int devnull = ::open("/dev/null", O_WRONLY);
        if (devnull >= 0) {
            if (devnull != STDERR_FILENO) {
                ::dup2(devnull, STDERR_FILENO);
                ::close(devnull);
            }
        }

        char arg0[] = "/usr/bin/nettop";
        char arg1[] = "-P";
        char arg2[] = "-L";
        char arg3[] = "1";
        char arg4[] = "-J";
        char arg5[] = "bytes_in,bytes_out";
        char arg6[] = "-x";
        char arg7[] = "-n";
        char* const argv[] = {arg0, arg1, arg2, arg3, arg4, arg5, arg6, arg7, nullptr};
        ::execv("/usr/bin/nettop", argv);
        ::_exit(127);
    }

    ::close(pipefd[1]);

    std::string output;
    constexpr std::size_t kMaxOutputBytes = 4U * 1024U * 1024U;
    constexpr auto kTimeout = std::chrono::milliseconds(2000);
    const auto deadline = std::chrono::steady_clock::now() + kTimeout;
    bool timed_out = false;

    char buf[4096];
    while (output.size() < kMaxOutputBytes) {
        int pr = 0;
        do {
            const auto now = std::chrono::steady_clock::now();
            if (now >= deadline) {
                pr = 0;
                break;
            }
            const auto remaining_ms =
                std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count();
            struct pollfd pfd{};
            pfd.fd = pipefd[0];
            pfd.events = POLLIN;
            pr = ::poll(&pfd, 1, static_cast<int>(std::max<long long>(1, remaining_ms)));
        } while (pr < 0 && errno == EINTR);

        if (pr < 0) {
            break;
        }
        if (pr == 0) {
            timed_out = true;
            break;
        }

        ssize_t n = 0;
        do {
            n = ::read(pipefd[0], buf, sizeof(buf));
        } while (n < 0 && errno == EINTR);
        if (n <= 0) {
            break;
        }
        output.append(buf, static_cast<std::size_t>(n));
    }

    ::close(pipefd[0]);

    if (timed_out) {
        ::kill(child, SIGKILL);
    }
    int status = 0;
    pid_t waitpid_rc = -1;
    do {
        waitpid_rc = ::waitpid(child, &status, 0);
    } while (waitpid_rc < 0 && errno == EINTR);

    if (timed_out || waitpid_rc != child || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        return {};
    }
    return output;
}

void ParseNettopOutput(const std::string& output,
                       std::vector<SocketTrafficRecord>& records_out,
                       std::unordered_map<uint64_t, SocketOwner>& owners_out) {
    std::istringstream iss(output);
    std::string line;
    int proc_idx = -1;
    int in_idx = -1;
    int out_idx = -1;

    std::unordered_map<uint64_t, SocketTrafficRecord> by_pid;

    while (std::getline(iss, line)) {
        const std::string trimmed = TrimWhitespace(line);
        if (trimmed.empty()) {
            continue;
        }

        const auto cols = SplitCsvLine(trimmed);
        if (cols.size() < 3) {
            continue;
        }

        // Detect header row containing bytes_in and bytes_out.
        int found_in = -1;
        int found_out = -1;
        for (std::size_t i = 0; i < cols.size(); ++i) {
            if (cols[i] == "bytes_in") {
                found_in = static_cast<int>(i);
            } else if (cols[i] == "bytes_out") {
                found_out = static_cast<int>(i);
            }
        }
        if (found_in >= 1 && found_out >= 0) {
            in_idx = found_in;
            out_idx = found_out;
            proc_idx = found_in - 1;
            continue;
        }

        int use_proc = proc_idx;
        int use_in = in_idx;
        int use_out = out_idx;
        if (use_proc < 0 || use_in < 0 || use_out < 0) {
            // Fallback without header: detect whether col 0 or col 1 holds process_name.pid.
            std::string tmp_name;
            int tmp_pid = 0;
            if (cols.size() >= 4 && SplitProcessNameAndPid(cols[1], tmp_name, tmp_pid)) {
                use_proc = 1;
                use_in = 2;
                use_out = 3;
            } else {
                use_proc = 0;
                use_in = 1;
                use_out = 2;
            }
        }

        const int max_idx = std::max({use_proc, use_in, use_out});
        if (static_cast<std::size_t>(max_idx) >= cols.size()) {
            continue;
        }

        std::string app_name;
        int pid = 0;
        if (!SplitProcessNameAndPid(cols[static_cast<std::size_t>(use_proc)], app_name, pid)) {
            continue;
        }

        uint64_t bytes_in = 0;
        uint64_t bytes_out = 0;
        try {
            const std::string& in_str = cols[static_cast<std::size_t>(use_in)];
            const std::string& out_str = cols[static_cast<std::size_t>(use_out)];
            if (!in_str.empty()) {
                bytes_in = static_cast<uint64_t>(std::stoull(in_str));
            }
            if (!out_str.empty()) {
                bytes_out = static_cast<uint64_t>(std::stoull(out_str));
            }
        } catch (...) {
            continue;
        }

        const uint64_t key = static_cast<uint64_t>(pid);
        SocketTrafficRecord rec;
        rec.inode = key;
        rec.uid = 0;
        rec.bytes_rx = bytes_in;
        rec.bytes_tx = bytes_out;
        rec.is_loopback = false;

        by_pid[key] = rec;
        owners_out[key] = SocketOwner{pid, std::move(app_name)};
    }

    records_out.reserve(by_pid.size());
    for (const auto& kv : by_pid) {
        records_out.push_back(kv.second);
    }
}
#endif  // __APPLE__

std::string FallbackOwnerName(uint32_t uid) {
    if (uid == 0) {
        return "System (root)";
    }
    return "Other (uid " + std::to_string(uid) + ")";
}

}  // namespace

ProcessNetMonitor::ProcessNetMonitor(bool include_loopback, std::string proc_root)
    : include_loopback_(include_loopback)
#ifdef __linux__
      ,
      proc_root_(std::move(proc_root))
#endif
{
#ifndef __linux__
    (void)proc_root;
#endif
}

bool ProcessNetMonitor::ParseSocketInodeLink(const std::string& target, uint64_t& inode_out) {
    constexpr const char* kPrefix = "socket:[";
    constexpr std::size_t kPrefixLen = 8;
    if (target.size() <= kPrefixLen + 1) {
        return false;
    }
    if (target.compare(0, kPrefixLen, kPrefix) != 0 || target.back() != ']') {
        return false;
    }
    uint64_t val = 0;
    for (std::size_t i = kPrefixLen; i + 1 < target.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(target[i]);
        if (!std::isdigit(c)) {
            return false;
        }
        val = val * 10 + static_cast<uint64_t>(c - '0');
    }
    inode_out = val;
    return val > 0;
}

#ifdef __linux__
std::string ProcessNetMonitor::ReadProcessName(int pid) const {
    std::ifstream comm(proc_root_ + "/" + std::to_string(pid) + "/comm");
    std::string line;
    if (comm && std::getline(comm, line)) {
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
            line.pop_back();
        }
        if (!line.empty()) {
            return line;
        }
    }
    return "pid-" + std::to_string(pid);
}

std::unordered_map<uint64_t, SocketOwner> ProcessNetMonitor::ScanProcInodes() const {
    std::unordered_map<uint64_t, SocketOwner> result;
    DIR* proc_dir = opendir(proc_root_.c_str());
    if (!proc_dir) {
        return result;
    }

    char link_buf[128];
    while (const dirent* ent = readdir(proc_dir)) {
        if (!IsAllDigits(ent->d_name)) {
            continue;
        }
        const int pid = std::atoi(ent->d_name);
        if (pid <= 0) {
            continue;
        }
        const std::string fd_dir_path = proc_root_ + "/" + ent->d_name + "/fd";
        DIR* fd_dir = opendir(fd_dir_path.c_str());
        if (!fd_dir) {
            continue;
        }

        std::string app_name;
        while (const dirent* fd_ent = readdir(fd_dir)) {
            if (fd_ent->d_name[0] == '.') {
                continue;
            }
            const std::string link_path = fd_dir_path + "/" + fd_ent->d_name;
            const ssize_t n = readlink(link_path.c_str(), link_buf, sizeof(link_buf) - 1);
            if (n <= 0) {
                continue;
            }
            link_buf[n] = '\0';
            uint64_t inode = 0;
            if (ParseSocketInodeLink(std::string(link_buf, static_cast<std::size_t>(n)), inode)) {
                if (app_name.empty()) {
                    app_name = ReadProcessName(pid);
                }
                result.emplace(inode, SocketOwner{pid, app_name});
            }
        }
        closedir(fd_dir);
    }

    closedir(proc_dir);
    return result;
}

void ProcessNetMonitor::RefreshInodeCache(const std::vector<SocketTrafficRecord>& sockets) {
    bool needs_scan = false;
    std::unordered_set<uint64_t> active_inodes;
    active_inodes.reserve(sockets.size());

    for (const auto& s : sockets) {
        if (s.inode == 0) {
            continue;
        }
        if (!include_loopback_ && s.is_loopback) {
            continue;
        }
        active_inodes.insert(s.inode);
        if (inode_cache_.find(s.inode) == inode_cache_.end()) {
            needs_scan = true;
        }
    }

    if (needs_scan) {
        auto scanned = ScanProcInodes();
        for (auto& kv : scanned) {
            inode_cache_[kv.first] = std::move(kv.second);
        }
    }

    // Prune closed sockets from cache so memory stays bounded.
    for (auto it = inode_cache_.begin(); it != inode_cache_.end();) {
        if (active_inodes.find(it->first) == active_inodes.end()) {
            it = inode_cache_.erase(it);
        } else {
            ++it;
        }
    }
}

void ProcessNetMonitor::QueryFamilySockets(int fd, int family, uint32_t seq,
                                           std::vector<SocketTrafficRecord>& out) const {
    struct {
        nlmsghdr nlh;
        inet_diag_req_v2 req;
    } msg{};

    msg.nlh.nlmsg_len = sizeof(msg);
    msg.nlh.nlmsg_type = SOCK_DIAG_BY_FAMILY;
    msg.nlh.nlmsg_flags = NLM_F_REQUEST | NLM_F_DUMP;
    msg.nlh.nlmsg_seq = seq;

    msg.req.sdiag_family = static_cast<uint8_t>(family);
    msg.req.sdiag_protocol = IPPROTO_TCP;
    msg.req.idiag_ext = static_cast<uint8_t>(1U << (INET_DIAG_INFO - 1));
    // All TCP states except TCP_LISTEN (state 10)
    msg.req.idiag_states = 0xFFFFFFFFU & ~(1U << 10);

    sockaddr_nl nladdr{};
    nladdr.nl_family = AF_NETLINK;

    iovec iov{};
    iov.iov_base = &msg;
    iov.iov_len = sizeof(msg);

    msghdr mh{};
    mh.msg_name = &nladdr;
    mh.msg_namelen = sizeof(nladdr);
    mh.msg_iov = &iov;
    mh.msg_iovlen = 1;

    if (sendmsg(fd, &mh, 0) < 0) {
        return;
    }

    std::vector<char> buf(65536);
    while (true) {
        const ssize_t len = recv(fd, buf.data(), buf.size(), 0);
        if (len <= 0) {
            break;
        }
        int remaining = static_cast<int>(len);
        for (const nlmsghdr* nlh = reinterpret_cast<const nlmsghdr*>(buf.data());
             NLMSG_OK(nlh, static_cast<unsigned int>(remaining));
             nlh = NLMSG_NEXT(nlh, remaining)) {
            if (nlh->nlmsg_type == NLMSG_DONE) {
                return;
            }
            if (nlh->nlmsg_type == NLMSG_ERROR) {
                return;
            }
            if (nlh->nlmsg_type != SOCK_DIAG_BY_FAMILY) {
                continue;
            }
            if (nlh->nlmsg_len < NLMSG_LENGTH(sizeof(inet_diag_msg))) {
                continue;
            }

            const auto* r = reinterpret_cast<const inet_diag_msg*>(NLMSG_DATA(nlh));
            if (r->idiag_inode == 0) {
                continue;
            }

            SocketTrafficRecord rec;
            rec.inode = static_cast<uint64_t>(r->idiag_inode);
            rec.uid = r->idiag_uid;
            if (r->idiag_family == AF_INET) {
                rec.is_loopback = IsIpv4Loopback(r->id.idiag_src[0]) ||
                                  IsIpv4Loopback(r->id.idiag_dst[0]);
            } else if (r->idiag_family == AF_INET6) {
                rec.is_loopback = IsIpv6Loopback(r->id.idiag_src) ||
                                  IsIpv6Loopback(r->id.idiag_dst);
            }

            int rtalen = static_cast<int>(nlh->nlmsg_len) -
                         static_cast<int>(NLMSG_LENGTH(sizeof(inet_diag_msg)));
            for (const rtattr* attr = reinterpret_cast<const rtattr*>(r + 1);
                 RTA_OK(attr, rtalen); attr = RTA_NEXT(attr, rtalen)) {
                if (attr->rta_type != INET_DIAG_INFO) {
                    continue;
                }
                const std::size_t payload_len = RTA_PAYLOAD(attr);
                const std::size_t need_rx =
                    offsetof(struct tcp_info, tcpi_bytes_received) + sizeof(uint64_t);
                if (payload_len >= need_rx) {
                    struct tcp_info info{};
                    const std::size_t copy_len = std::min(payload_len, sizeof(info));
                    std::memcpy(&info, RTA_DATA(attr), copy_len);
                    rec.bytes_rx = info.tcpi_bytes_received;
                    const std::size_t need_sent =
                        offsetof(struct tcp_info, tcpi_bytes_sent) + sizeof(uint64_t);
                    if (payload_len >= need_sent && info.tcpi_bytes_sent > 0) {
                        rec.bytes_tx = info.tcpi_bytes_sent;
                    } else {
                        rec.bytes_tx = info.tcpi_bytes_acked;
                    }
                }
            }

            out.push_back(rec);
        }
    }
}

std::vector<SocketTrafficRecord> ProcessNetMonitor::QueryKernelTcpSockets() const {
    std::vector<SocketTrafficRecord> out;
    const int fd = socket(AF_NETLINK, SOCK_DGRAM | SOCK_CLOEXEC, NETLINK_SOCK_DIAG);
    if (fd < 0) {
        return out;
    }

    timeval tv{};
    tv.tv_sec = 0;
    tv.tv_usec = 250000;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    QueryFamilySockets(fd, AF_INET, 1, out);
    QueryFamilySockets(fd, AF_INET6, 2, out);

    close(fd);
    return out;
}
#endif  // __linux__

ProcessTrafficSnapshot ProcessNetMonitor::Sample(double elapsed_sec) {
#ifdef __linux__
    const auto sockets = QueryKernelTcpSockets();
    RefreshInodeCache(sockets);
    return UpdateFromSockets(sockets, inode_cache_, elapsed_sec);
#elif defined(__APPLE__)
    const std::string output = RunNettopCommand();
    if (output.empty()) {
        return {};
    }
    std::vector<SocketTrafficRecord> records;
    std::unordered_map<uint64_t, SocketOwner> owners;
    ParseNettopOutput(output, records, owners);
    return UpdateFromSockets(records, owners, elapsed_sec);
#else
    return UpdateFromSockets({}, {}, elapsed_sec);
#endif
}

ProcessTrafficSnapshot ProcessNetMonitor::UpdateFromSockets(
    const std::vector<SocketTrafficRecord>& sockets,
    const std::unordered_map<uint64_t, SocketOwner>& inode_owners,
    double elapsed_sec) {
    ProcessTrafficSnapshot snap;
    const double dt = elapsed_sec > 1e-6 ? elapsed_sec : 1.0;

    std::unordered_map<uint64_t, PrevSocketCounters> next_sockets;
    next_sockets.reserve(sockets.size());

    struct AggState {
        std::set<int> pids;
        uint64_t delta_rx = 0;
        uint64_t delta_tx = 0;
        int active_conns = 0;
    };
    std::unordered_map<std::string, AggState> per_app;

    for (const auto& s : sockets) {
        if (s.inode == 0) {
            continue;
        }
        if (!include_loopback_ && s.is_loopback) {
            continue;
        }

        next_sockets[s.inode] = PrevSocketCounters{s.bytes_rx, s.bytes_tx};

        std::string app_name;
        int pid = -1;
        auto owner_it = inode_owners.find(s.inode);
        if (owner_it != inode_owners.end() && !owner_it->second.app_name.empty()) {
            app_name = owner_it->second.app_name;
            pid = owner_it->second.pid;
        } else {
            app_name = FallbackOwnerName(s.uid);
        }

        auto& agg = per_app[app_name];
        agg.active_conns += 1;
        if (pid > 0) {
            agg.pids.insert(pid);
        }

        if (has_previous_) {
            auto prev_it = prev_sockets_.find(s.inode);
            uint64_t d_rx = 0;
            uint64_t d_tx = 0;
            if (prev_it != prev_sockets_.end()) {
                d_rx = s.bytes_rx >= prev_it->second.bytes_rx
                           ? (s.bytes_rx - prev_it->second.bytes_rx)
                           : 0;
                d_tx = s.bytes_tx >= prev_it->second.bytes_tx
                           ? (s.bytes_tx - prev_it->second.bytes_tx)
                           : 0;
            } else {
                // Brand-new socket opened since previous tick.
                d_rx = s.bytes_rx;
                d_tx = s.bytes_tx;
            }
            agg.delta_rx += d_rx;
            agg.delta_tx += d_tx;
            auto& tot = app_totals_[app_name];
            tot.total_rx_bytes += d_rx;
            tot.total_tx_bytes += d_tx;
        } else {
            // Ensure app entry exists in app_totals_ with 0 baseline.
            app_totals_.emplace(app_name, AppTotals{});
        }
    }

    prev_sockets_ = std::move(next_sockets);
    has_previous_ = true;

    // Build combined list of all apps seen in this session (active or historical).
    std::unordered_set<std::string> all_names;
    all_names.reserve(app_totals_.size() + per_app.size());
    for (const auto& kv : app_totals_) {
        all_names.insert(kv.first);
    }
    for (const auto& kv : per_app) {
        all_names.insert(kv.first);
    }

    snap.apps.reserve(all_names.size());
    for (const auto& name : all_names) {
        AppNetworkUsage usage;
        usage.app_name = name;

        auto agg_it = per_app.find(name);
        if (agg_it != per_app.end()) {
            usage.pids.assign(agg_it->second.pids.begin(), agg_it->second.pids.end());
            usage.delta_rx_bytes = agg_it->second.delta_rx;
            usage.delta_tx_bytes = agg_it->second.delta_tx;
            usage.rx_bytes_per_sec = static_cast<double>(agg_it->second.delta_rx) / dt;
            usage.tx_bytes_per_sec = static_cast<double>(agg_it->second.delta_tx) / dt;
            usage.active_connections = agg_it->second.active_conns;
        }

        auto tot_it = app_totals_.find(name);
        if (tot_it != app_totals_.end()) {
            usage.total_rx_bytes = tot_it->second.total_rx_bytes;
            usage.total_tx_bytes = tot_it->second.total_tx_bytes;
        }

        snap.total_tracked_rx_bps += usage.rx_bytes_per_sec;
        snap.total_tracked_tx_bps += usage.tx_bytes_per_sec;
        snap.apps.push_back(std::move(usage));
    }

    std::sort(snap.apps.begin(), snap.apps.end(),
              [](const AppNetworkUsage& a, const AppNetworkUsage& b) {
                  const double spd_a = a.TotalBytesPerSec();
                  const double spd_b = b.TotalBytesPerSec();
                  if (spd_a != spd_b) {
                      return spd_a > spd_b;
                  }
                  const uint64_t tot_a = a.TotalBytes();
                  const uint64_t tot_b = b.TotalBytes();
                  if (tot_a != tot_b) {
                      return tot_a > tot_b;
                  }
                  if (a.active_connections != b.active_connections) {
                      return a.active_connections > b.active_connections;
                  }
                  return a.app_name < b.app_name;
              });

    if (!snap.apps.empty() && snap.apps.front().TotalBytesPerSec() > 0.0) {
        snap.has_active_app = true;
        snap.top_app = snap.apps.front();
    }

    return snap;
}

void ProcessNetMonitor::ResetTotals() {
    app_totals_.clear();
}

}  // namespace tm_linux

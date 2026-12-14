#include "core/paths.h"
#include "ui/tray_controller.h"

#include <QApplication>
#include <QLockFile>
#include <QSocketNotifier>

#include <csignal>
#include <filesystem>
#include <iostream>
#include <unistd.h>

namespace {

int g_signal_pipe[2] = {-1, -1};

void HandleUnixSignal(int /*sig*/) {
    if (g_signal_pipe[1] >= 0) {
        const char byte = 1;
        const ssize_t ignored = ::write(g_signal_pipe[1], &byte, 1);
        (void)ignored;
    }
}

std::filesystem::path DetectDevAssetsFallback() {
    std::error_code ec;
    const auto cwd = std::filesystem::current_path(ec);
    if (!ec && std::filesystem::is_directory(cwd / "TrafficMonitor" / "skins", ec)) {
        return cwd / "TrafficMonitor";
    }
    return {};
}

}  // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("TrafficMonitor"));
    app.setOrganizationName(QStringLiteral("TrafficMonitor"));
    app.setQuitOnLastWindowClosed(false);

    const tm_linux::AppPaths paths = tm_linux::ResolveAppPaths();
    tm_linux::EnsureUserDirectories(paths);

    // Single-instance lock
    const QString lock_path =
        QString::fromStdString((paths.config_dir / "trafficmonitor.lock").string());
    QLockFile lock_file(lock_path);
    lock_file.setStaleLockTime(0);
    if (!lock_file.tryLock(100)) {
        std::cerr << "TrafficMonitor is already running.\n";
        return 0;
    }

    // Graceful POSIX signal handling (SIGINT / SIGTERM)
    QSocketNotifier* sig_notifier = nullptr;
    if (::pipe(g_signal_pipe) == 0) {
        std::signal(SIGINT, HandleUnixSignal);
        std::signal(SIGTERM, HandleUnixSignal);
        sig_notifier = new QSocketNotifier(g_signal_pipe[0], QSocketNotifier::Read, &app);
        QObject::connect(sig_notifier, &QSocketNotifier::activated, &app, [&app]() {
            char buf[16];
            const ssize_t ignored = ::read(g_signal_pipe[0], buf, sizeof(buf));
            (void)ignored;
            app.quit();
        });
    }

    tm_linux::TrayController controller(paths, DetectDevAssetsFallback());
    controller.Start();

    const int rc = app.exec();
    controller.SaveState();

    if (g_signal_pipe[0] >= 0) {
        ::close(g_signal_pipe[0]);
    }
    if (g_signal_pipe[1] >= 0) {
        ::close(g_signal_pipe[1]);
    }
    return rc;
}

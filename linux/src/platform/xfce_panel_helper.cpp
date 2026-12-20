#include "platform/xfce_panel_helper.h"

#ifdef __APPLE__

namespace tm_linux {

bool XfcePanelHelper::IsXfcePanelAvailable() {
    return false;
}

int XfcePanelHelper::FindInstalledPluginId() {
    return -1;
}

bool XfcePanelHelper::IsEmbedded() {
    return false;
}

std::filesystem::path XfcePanelHelper::EnsureGenmonScript(
    const std::filesystem::path& /*user_data_dir*/,
    const std::string& /*exe_path*/) {
    return {};
}

bool XfcePanelHelper::EmbedInPanel(const std::filesystem::path& /*script_path*/,
                                   int /*update_period_ms*/,
                                   bool /*single_row*/,
                                   const std::string& /*font_desc*/) {
    return false;
}

bool XfcePanelHelper::UpdatePanelSettings(int /*update_period_ms*/,
                                          bool /*single_row*/,
                                          const std::string& /*font_desc*/) {
    return false;
}

bool XfcePanelHelper::RemoveFromPanel() {
    return false;
}

}  // namespace tm_linux

#else

#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStringList>

#include <algorithm>
#include <fstream>
#include <set>
#include <vector>

namespace tm_linux {

namespace {

bool RunCommand(const QString& program,
                const QStringList& args,
                QString* out_stdout = nullptr,
                int timeout_ms = 4000) {
    QProcess proc;
    proc.start(program, args);
    if (!proc.waitForFinished(timeout_ms)) {
        proc.kill();
        return false;
    }
    if (out_stdout) {
        *out_stdout = QString::fromUtf8(proc.readAllStandardOutput());
    }
    return proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0;
}

bool HasGenmonPluginInstalled() {
    std::error_code ec;
    const std::filesystem::path desktop_file = "/usr/share/xfce4/panel/plugins/genmon.desktop";
    if (std::filesystem::is_regular_file(desktop_file, ec)) {
        return true;
    }
    const char* lib_dirs[] = {
        "/usr/lib/x86_64-linux-gnu/xfce4/panel/plugins/libgenmon.so",
        "/usr/lib/aarch64-linux-gnu/xfce4/panel/plugins/libgenmon.so",
        "/usr/lib/xfce4/panel/plugins/libgenmon.so",
    };
    for (const char* p : lib_dirs) {
        if (std::filesystem::is_regular_file(p, ec)) {
            return true;
        }
    }
    return false;
}

QString DetectPrimaryPanelName() {
    QString out;
    if (!RunCommand(QStringLiteral("xfconf-query"),
                    {QStringLiteral("-c"), QStringLiteral("xfce4-panel"), QStringLiteral("-p"),
                     QStringLiteral("/panels")},
                    &out)) {
        return QStringLiteral("panel-1");
    }
    const QStringList lines = out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString& raw : lines) {
        bool ok = false;
        const int num = raw.trimmed().toInt(&ok);
        if (ok) {
            return QString("panel-%1").arg(num);
        }
    }
    return QStringLiteral("panel-1");
}

std::vector<int> ReadPanelPluginIds(const QString& panel_name) {
    QString out;
    std::vector<int> ids;
    const QString prop = QString("/panels/%1/plugin-ids").arg(panel_name);
    if (!RunCommand(QStringLiteral("xfconf-query"),
                    {QStringLiteral("-c"), QStringLiteral("xfce4-panel"), QStringLiteral("-p"),
                     prop},
                    &out)) {
        return ids;
    }
    const QStringList lines = out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString& raw : lines) {
        bool ok = false;
        const int id = raw.trimmed().toInt(&ok);
        if (ok) {
            ids.push_back(id);
        }
    }
    return ids;
}

bool WritePanelPluginIds(const QString& panel_name, const std::vector<int>& ids) {
    const QString prop = QString("/panels/%1/plugin-ids").arg(panel_name);
    QStringList args = {QStringLiteral("-c"), QStringLiteral("xfce4-panel"),
                        QStringLiteral("-p"), prop, QStringLiteral("--create"),
                        QStringLiteral("-a")};
    for (int id : ids) {
        args << QStringLiteral("-t") << QStringLiteral("int") << QStringLiteral("-s")
             << QString::number(id);
    }
    return RunCommand(QStringLiteral("xfconf-query"), args);
}

int AllocateNextPluginId() {
    QString out;
    int max_id = 30;
    if (RunCommand(QStringLiteral("xfconf-query"),
                   {QStringLiteral("-c"), QStringLiteral("xfce4-panel"), QStringLiteral("-l")},
                   &out)) {
        const QRegularExpression re(QStringLiteral("^/plugins/plugin-(\\d+)(?:/|$)"));
        const QStringList lines = out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString& line : lines) {
            const auto m = re.match(line.trimmed());
            if (m.hasMatch()) {
                const int id = m.captured(1).toInt();
                // Ignore huge sentinel IDs like 900/2200 used by XFCE defaults when picking next ID
                if (id < 500 && id >= max_id) {
                    max_id = id + 1;
                }
            }
        }
    }
    return max_id;
}

QString QueryPluginType(int plugin_id) {
    QString out;
    const QString prop = QString("/plugins/plugin-%1").arg(plugin_id);
    if (RunCommand(QStringLiteral("xfconf-query"),
                   {QStringLiteral("-c"), QStringLiteral("xfce4-panel"), QStringLiteral("-p"),
                    prop},
                   &out)) {
        return out.trimmed();
    }
    return {};
}

bool SetPluginProp(int plugin_id,
                   const QString& subkey,
                   const QString& type,
                   const QString& value) {
    const QString prop = subkey.isEmpty()
                             ? QString("/plugins/plugin-%1").arg(plugin_id)
                             : QString("/plugins/plugin-%1/%2").arg(plugin_id).arg(subkey);
    return RunCommand(QStringLiteral("xfconf-query"),
                      {QStringLiteral("-c"), QStringLiteral("xfce4-panel"), QStringLiteral("-p"),
                       prop, QStringLiteral("--create"), QStringLiteral("-t"), type,
                       QStringLiteral("-s"), value});
}

}  // namespace

bool XfcePanelHelper::IsXfcePanelAvailable() {
    if (qEnvironmentVariableIsSet("TM_DISABLE_PANEL_EMBED")) {
        return false;
    }
    const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower();
    if (!desktop.isEmpty() && !desktop.contains(QStringLiteral("xfce"))) {
        return false;
    }
    if (QStandardPaths::findExecutable(QStringLiteral("xfconf-query")).isEmpty() ||
        QStandardPaths::findExecutable(QStringLiteral("xfce4-panel")).isEmpty()) {
        return false;
    }
    if (!HasGenmonPluginInstalled()) {
        return false;
    }
    QString out;
    return RunCommand(QStringLiteral("xfconf-query"),
                      {QStringLiteral("-c"), QStringLiteral("xfce4-panel"), QStringLiteral("-p"),
                       QStringLiteral("/panels")},
                      &out);
}

int XfcePanelHelper::FindInstalledPluginId() {
    QString out;
    if (!RunCommand(QStringLiteral("xfconf-query"),
                    {QStringLiteral("-c"), QStringLiteral("xfce4-panel"), QStringLiteral("-lv")},
                    &out)) {
        return -1;
    }
    const QRegularExpression re(
        QStringLiteral("^/plugins/plugin-(\\d+)/command\\s+(.*)$"));
    const QStringList lines = out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString& line : lines) {
        const auto m = re.match(line.trimmed());
        if (m.hasMatch() &&
            m.captured(2).contains(QStringLiteral("trafficmonitor-genmon.sh"))) {
            return m.captured(1).toInt();
        }
    }
    return -1;
}

bool XfcePanelHelper::IsEmbedded() {
    const int id = FindInstalledPluginId();
    if (id < 0) {
        return false;
    }
    const QString panel = DetectPrimaryPanelName();
    const auto ids = ReadPanelPluginIds(panel);
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

std::filesystem::path XfcePanelHelper::EnsureGenmonScript(
    const std::filesystem::path& user_data_dir,
    const std::string& exe_path) {
    std::error_code ec;
    std::filesystem::create_directories(user_data_dir, ec);
    const std::filesystem::path script_path = user_data_dir / "trafficmonitor-genmon.sh";

    std::string launch_cmd = "trafficmonitor";
    if (!exe_path.empty()) {
        const bool safe = std::all_of(exe_path.begin(), exe_path.end(), [](unsigned char ch) {
            return std::isalnum(ch) || ch == '/' || ch == '.' || ch == '_' || ch == '-' ||
                   ch == '+';
        });
        if (safe) {
            launch_cmd = exe_path;
        }
    }
    const std::string content =
        "#!/usr/bin/env bash\n"
        "# TrafficMonitor XFCE / Kali Panel Generic Monitor (genmon) bridge\n"
        "set -euo pipefail\n"
        "\n"
        "if command -v dbus-send >/dev/null 2>&1; then\n"
        "    OUT=\"$(dbus-send --session --print-reply=literal --reply-timeout=500 \\\n"
        "        --dest=org.trafficmonitor.Daemon \\\n"
        "        /org/trafficmonitor/Daemon \\\n"
        "        org.trafficmonitor.Daemon.GetGenmonOutput 2>/dev/null || true)\"\n"
        "    if [ -n \"$OUT\" ]; then\n"
        "        OUT=\"${OUT#\"${OUT%%[![:space:]]*}\"}\"\n"
        "        printf '%s\\n' \"$OUT\"\n"
        "        exit 0\n"
        "    fi\n"
        "fi\n"
        "\n"
        "printf '<txt><span size=\"small\" alpha=\"65%%\">↑ --\\n↓ --</span></txt>\\n'\n"
        "printf '<tool>TrafficMonitor is not running (click to launch)</tool>\\n'\n"
        "printf '<txtclick>" + launch_cmd + "</txtclick>\\n'\n";

    {
        std::ofstream ofs(script_path, std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) {
            return {};
        }
        ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
    }
    std::filesystem::permissions(
        script_path,
        std::filesystem::perms::owner_all | std::filesystem::perms::group_read |
            std::filesystem::perms::group_exec | std::filesystem::perms::others_read |
            std::filesystem::perms::others_exec,
        std::filesystem::perm_options::replace, ec);
    return script_path;
}

bool XfcePanelHelper::EmbedInPanel(const std::filesystem::path& script_path,
                                   int update_period_ms,
                                   bool single_row,
                                   const std::string& font_desc) {
    if (!IsXfcePanelAvailable() || script_path.empty()) {
        return false;
    }

    const QString panel = DetectPrimaryPanelName();
    int plugin_id = FindInstalledPluginId();
    const bool newly_created = (plugin_id < 0);
    if (newly_created) {
        plugin_id = AllocateNextPluginId();
    }

    const int period = std::clamp(update_period_ms, 250, 5000);
    const QString resolved_font =
        font_desc.empty()
            ? (single_row ? QStringLiteral("Monospace 9") : QStringLiteral("Monospace 8"))
            : QString::fromStdString(font_desc);

    bool ok = true;
    ok &= SetPluginProp(plugin_id, {}, QStringLiteral("string"), QStringLiteral("genmon"));
    ok &= SetPluginProp(plugin_id, QStringLiteral("command"), QStringLiteral("string"),
                        QString::fromStdString(script_path.string()));
    ok &= SetPluginProp(plugin_id, QStringLiteral("use-label"), QStringLiteral("bool"),
                        QStringLiteral("false"));
    ok &= SetPluginProp(plugin_id, QStringLiteral("enable-single-row"), QStringLiteral("bool"),
                        single_row ? QStringLiteral("true") : QStringLiteral("false"));
    ok &= SetPluginProp(plugin_id, QStringLiteral("update-period"), QStringLiteral("int"),
                        QString::number(period));
    ok &= SetPluginProp(plugin_id, QStringLiteral("font"), QStringLiteral("string"), resolved_font);
    ok &= SetPluginProp(plugin_id, QStringLiteral("text"), QStringLiteral("string"),
                        QStringLiteral("(TrafficMonitor)"));
    if (!ok) {
        return false;
    }

    std::vector<int> ids = ReadPanelPluginIds(panel);
    if (std::find(ids.begin(), ids.end(), plugin_id) == ids.end()) {
        // Insert right before systray (same visual location as Windows TrafficMonitor taskbar bar!)
        auto insert_pos = ids.end();
        for (auto it = ids.begin(); it != ids.end(); ++it) {
            if (QueryPluginType(*it) == QStringLiteral("systray")) {
                insert_pos = it;
                break;
            }
        }
        ids.insert(insert_pos, plugin_id);
        if (!WritePanelPluginIds(panel, ids)) {
            return false;
        }
        QProcess::startDetached(QStringLiteral("xfce4-panel"), {QStringLiteral("-r")});
    }
    return true;
}

bool XfcePanelHelper::UpdatePanelSettings(int update_period_ms,
                                          bool single_row,
                                          const std::string& font_desc) {
    const int plugin_id = FindInstalledPluginId();
    if (plugin_id < 0) {
        return false;
    }
    const int period = std::clamp(update_period_ms, 250, 5000);
    const QString resolved_font =
        font_desc.empty()
            ? (single_row ? QStringLiteral("Monospace 9") : QStringLiteral("Monospace 8"))
            : QString::fromStdString(font_desc);
    bool ok = true;
    ok &= SetPluginProp(plugin_id, QStringLiteral("enable-single-row"), QStringLiteral("bool"),
                        single_row ? QStringLiteral("true") : QStringLiteral("false"));
    ok &= SetPluginProp(plugin_id, QStringLiteral("update-period"), QStringLiteral("int"),
                        QString::number(period));
    ok &= SetPluginProp(plugin_id, QStringLiteral("font"), QStringLiteral("string"), resolved_font);
    return ok;
}

bool XfcePanelHelper::RemoveFromPanel() {
    const int plugin_id = FindInstalledPluginId();
    if (plugin_id < 0) {
        return true;
    }
    const QString panel = DetectPrimaryPanelName();
    std::vector<int> ids = ReadPanelPluginIds(panel);
    const auto old_size = ids.size();
    ids.erase(std::remove(ids.begin(), ids.end(), plugin_id), ids.end());
    if (ids.size() != old_size) {
        WritePanelPluginIds(panel, ids);
    }
    RunCommand(QStringLiteral("xfconf-query"),
               {QStringLiteral("-c"), QStringLiteral("xfce4-panel"), QStringLiteral("-p"),
                QString("/plugins/plugin-%1").arg(plugin_id), QStringLiteral("-r"),
                QStringLiteral("-R")});
    QProcess::startDetached(QStringLiteral("xfce4-panel"), {QStringLiteral("-r")});
    return true;
}

}  // namespace tm_linux

#endif  // __APPLE__

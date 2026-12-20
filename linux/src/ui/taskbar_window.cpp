#include "ui/taskbar_window.h"

#include <QApplication>
#include <QContextMenuEvent>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QScreen>

#include <algorithm>
#include <cmath>

namespace tm_linux {

namespace {

constexpr std::size_t kMaxHistorySamples = 28;

}  // namespace

TaskbarWindow::TaskbarWindow(QWidget* parent)
    : QWidget(parent,
              Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool |
                  Qt::WindowDoesNotAcceptFocus
#ifndef __APPLE__
                  | Qt::X11BypassWindowManagerHint
#endif
      ) {
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    setFixedHeight(34);
    Reposition();
}

void TaskbarWindow::ApplyConfig(const AppConfig& config) {
    config_ = config;
    config_.Clamp();
    Reposition();
    update();
}

void TaskbarWindow::SetLanguage(const LanguagePack& lang) {
    lang_ = lang;
    update();
}

void TaskbarWindow::UpdateSnapshot(const MonitorSnapshot& snapshot) {
    snapshot_ = snapshot;
    const auto cells = BuildCells();
    RecordGraphHistory(cells);
    if (config_.show_tool_tip) {
        setToolTip(FloatingWindow::BuildMonitorTooltip(snapshot_, config_, lang_));
    } else if (!toolTip().isEmpty()) {
        setToolTip(QString());
    }
    Reposition();
    update();
}

void TaskbarWindow::RecordGraphHistory(const std::vector<TaskbarCell>& cells) {
    for (const auto& cell : cells) {
        if (cell.graph_ratio < 0.0) {
            continue;
        }
        auto& q = graph_history_[cell.key];
        q.push_back(std::clamp(cell.graph_ratio, 0.0, 1.0));
        while (q.size() > kMaxHistorySamples) {
            q.pop_front();
        }
    }
}

std::vector<TaskbarCell> TaskbarWindow::BuildCells() const {
    std::vector<TaskbarCell> cells;
    const QString pct = config_.hide_percent ? QString() : QStringLiteral("%");
    const double max_net_bps =
        std::max(1024.0, static_cast<double>(config_.taskbar_net_speed_graph_max_kib) * 1024.0);

    auto custom_lbl = [&](DisplayItem item, const QString& fallback) -> QString {
        auto it = config_.display_text.find(item);
        if (it != config_.display_text.end() && !it->second.empty()) {
            return QString::fromStdString(it->second);
        }
        return fallback;
    };

    for (const auto& raw_item : config_.visible_items) {
        std::string item = raw_item;
        if (config_.swap_up_down) {
            if (item == "up") {
                item = "down";
            } else if (item == "down") {
                item = "up";
            }
        }

        TaskbarCell c;
        c.key = item;
        if (item == "up") {
            c.display_item = DisplayItem::Up;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::Up, QStringLiteral("↑"));
            c.value = FloatingWindow::FormatSpeed(
                snapshot_.net.tx_bytes_per_sec, config_.unit_mode, config_.short_unit,
                config_.hide_unit, config_.separate_value_unit_with_space);
            c.is_net_speed = true;
            c.graph_ratio = std::clamp(snapshot_.net.tx_bytes_per_sec / max_net_bps, 0.0, 1.0);
        } else if (item == "down") {
            c.display_item = DisplayItem::Down;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::Down, QStringLiteral("↓"));
            c.value = FloatingWindow::FormatSpeed(
                snapshot_.net.rx_bytes_per_sec, config_.unit_mode, config_.short_unit,
                config_.hide_unit, config_.separate_value_unit_with_space);
            c.is_net_speed = true;
            c.graph_ratio = std::clamp(snapshot_.net.rx_bytes_per_sec / max_net_bps, 0.0, 1.0);
        } else if (item == "total_speed") {
            c.display_item = DisplayItem::TotalSpeed;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::TotalSpeed, QStringLiteral("↑↓"));
            const double tot = snapshot_.net.tx_bytes_per_sec + snapshot_.net.rx_bytes_per_sec;
            c.value = FloatingWindow::FormatSpeed(
                tot, config_.unit_mode, config_.short_unit, config_.hide_unit,
                config_.separate_value_unit_with_space);
            c.is_net_speed = true;
            c.graph_ratio = std::clamp(tot / max_net_bps, 0.0, 1.0);
        } else if (item == "cpu") {
            c.display_item = DisplayItem::Cpu;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::Cpu, QStringLiteral("CPU"));
            c.value = QString::number(snapshot_.sys.cpu_usage_percent, 'f', 0) + pct;
            c.graph_ratio = std::clamp(snapshot_.sys.cpu_usage_percent / 100.0, 0.0, 1.0);
        } else if (item == "memory") {
            c.display_item = DisplayItem::Memory;
            c.has_display_item = true;
            c.label = custom_lbl(
                DisplayItem::Memory,
                QString::fromStdString(lang_.GetClean("IDS_MEMORY_DISP", "MEM")));
            c.value = FloatingWindow::FormatMemory(snapshot_.sys.memory,
                                                   config_.memory_display_mode,
                                                   config_.hide_percent);
            c.graph_ratio = std::clamp(snapshot_.sys.memory.usage_percent / 100.0, 0.0, 1.0);
        } else if (item == "gpu_usage") {
            c.display_item = DisplayItem::GpuUsage;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::GpuUsage, QStringLiteral("GPU"));
            if (snapshot_.hw.gpu_usage_percent.has_value()) {
                c.value = QString::number(*snapshot_.hw.gpu_usage_percent, 'f', 0) + pct;
                c.graph_ratio = std::clamp(*snapshot_.hw.gpu_usage_percent / 100.0, 0.0, 1.0);
            } else {
                c.value = QStringLiteral("--");
            }
        } else if (item == "hdd_usage") {
            c.display_item = DisplayItem::HddUsage;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::HddUsage, QStringLiteral("HDD"));
            c.value = QString::number(snapshot_.sys.disk_usage_percent, 'f', 0) + pct;
            c.graph_ratio = std::clamp(snapshot_.sys.disk_usage_percent / 100.0, 0.0, 1.0);
        } else if (item == "cpu_temperature") {
            c.display_item = DisplayItem::CpuTemp;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::CpuTemp, QStringLiteral("CPU"));
            if (snapshot_.hw.cpu_temp_c.has_value()) {
                c.value = QString::number(*snapshot_.hw.cpu_temp_c, 'f', 0) + "°C";
                c.graph_ratio = std::clamp(*snapshot_.hw.cpu_temp_c / 100.0, 0.0, 1.0);
            } else {
                c.value = QStringLiteral("--");
            }
        } else if (item == "gpu_temperature") {
            c.display_item = DisplayItem::GpuTemp;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::GpuTemp, QStringLiteral("GPU"));
            if (snapshot_.hw.gpu_temp_c.has_value()) {
                c.value = QString::number(*snapshot_.hw.gpu_temp_c, 'f', 0) + "°C";
                c.graph_ratio = std::clamp(*snapshot_.hw.gpu_temp_c / 100.0, 0.0, 1.0);
            } else {
                c.value = QStringLiteral("--");
            }
        } else if (item == "hdd_temperature") {
            c.display_item = DisplayItem::HddTemp;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::HddTemp, QStringLiteral("HDD"));
            if (snapshot_.hw.hdd_temp_c.has_value()) {
                c.value = QString::number(*snapshot_.hw.hdd_temp_c, 'f', 0) + "°C";
                c.graph_ratio = std::clamp(*snapshot_.hw.hdd_temp_c / 80.0, 0.0, 1.0);
            } else {
                c.value = QStringLiteral("--");
            }
        } else if (item == "main_board_temperature") {
            c.display_item = DisplayItem::MainBoardTemp;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::MainBoardTemp, QStringLiteral("MBD"));
            if (snapshot_.hw.mainboard_temp_c.has_value()) {
                c.value = QString::number(*snapshot_.hw.mainboard_temp_c, 'f', 0) + "°C";
                c.graph_ratio = std::clamp(*snapshot_.hw.mainboard_temp_c / 90.0, 0.0, 1.0);
            } else {
                c.value = QStringLiteral("--");
            }
        } else if (item == "cpu_freq") {
            c.display_item = DisplayItem::CpuFreq;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::CpuFreq, QStringLiteral("Freq"));
            c.value = QString::number(snapshot_.sys.cpu_freq_mhz / 1000.0, 'f', 2) + " GHz";
        } else if (item == "today_traffic") {
            c.display_item = DisplayItem::TodayTraffic;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::TodayTraffic, QStringLiteral("Today"));
            c.value = FloatingWindow::FormatTrafficKib(snapshot_.today_total_kib);
        } else {
            continue;
        }
        cells.push_back(std::move(c));
    }

    for (const auto& p : snapshot_.plugin_items) {
        TaskbarCell c;
        c.key = "plugin:" + p.plugin_id + ":" + p.item_id;
        c.label = QString::fromStdString(p.label);
        c.value = QString::fromStdString(p.value);
        cells.push_back(std::move(c));
    }

    if (cells.empty()) {
        TaskbarCell up;
        up.key = "up";
        up.label = QStringLiteral("↑");
        up.value = QStringLiteral("0 B/s");
        cells.push_back(up);
    }
    return cells;
}

QString TaskbarWindow::BuildPanelMarkup(const MonitorSnapshot& snapshot,
                                        const AppConfig& config,
                                        const LanguagePack& lang) {
    // Reuse exact cell logic via a temporary builder lambda
    std::vector<TaskbarCell> cells;
    const QString pct = config.hide_percent ? QString() : QStringLiteral("%");

    auto custom_lbl = [&](DisplayItem item, const QString& fallback) -> QString {
        auto it = config.display_text.find(item);
        if (it != config.display_text.end() && !it->second.empty()) {
            return QString::fromStdString(it->second).trimmed();
        }
        return fallback;
    };

    for (const auto& raw_item : config.visible_items) {
        std::string item = raw_item;
        if (config.swap_up_down) {
            if (item == "up") {
                item = "down";
            } else if (item == "down") {
                item = "up";
            }
        }
        TaskbarCell c;
        c.key = item;
        if (item == "up") {
            c.display_item = DisplayItem::Up;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::Up, QStringLiteral("↑"));
            c.value = FloatingWindow::FormatSpeed(
                snapshot.net.tx_bytes_per_sec, config.unit_mode, config.short_unit,
                config.hide_unit, config.separate_value_unit_with_space);
        } else if (item == "down") {
            c.display_item = DisplayItem::Down;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::Down, QStringLiteral("↓"));
            c.value = FloatingWindow::FormatSpeed(
                snapshot.net.rx_bytes_per_sec, config.unit_mode, config.short_unit,
                config.hide_unit, config.separate_value_unit_with_space);
        } else if (item == "total_speed") {
            c.display_item = DisplayItem::TotalSpeed;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::TotalSpeed, QStringLiteral("↑↓"));
            c.value = FloatingWindow::FormatSpeed(
                snapshot.net.tx_bytes_per_sec + snapshot.net.rx_bytes_per_sec, config.unit_mode,
                config.short_unit, config.hide_unit, config.separate_value_unit_with_space);
        } else if (item == "cpu") {
            c.display_item = DisplayItem::Cpu;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::Cpu, QStringLiteral("CPU"));
            c.value = QString::number(snapshot.sys.cpu_usage_percent, 'f', 0) + pct;
        } else if (item == "memory") {
            c.display_item = DisplayItem::Memory;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::Memory,
                                 QString::fromStdString(lang.GetClean("IDS_MEMORY_DISP", "MEM")));
            c.value = FloatingWindow::FormatMemory(snapshot.sys.memory, config.memory_display_mode,
                                                   config.hide_percent);
        } else if (item == "gpu_usage") {
            c.display_item = DisplayItem::GpuUsage;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::GpuUsage, QStringLiteral("GPU"));
            c.value = snapshot.hw.gpu_usage_percent.has_value()
                          ? (QString::number(*snapshot.hw.gpu_usage_percent, 'f', 0) + pct)
                          : QStringLiteral("--");
        } else if (item == "hdd_usage") {
            c.display_item = DisplayItem::HddUsage;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::HddUsage, QStringLiteral("HDD"));
            c.value = QString::number(snapshot.sys.disk_usage_percent, 'f', 0) + pct;
        } else if (item == "cpu_temperature") {
            c.display_item = DisplayItem::CpuTemp;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::CpuTemp, QStringLiteral("CPU"));
            c.value = snapshot.hw.cpu_temp_c.has_value()
                          ? (QString::number(*snapshot.hw.cpu_temp_c, 'f', 0) + "°C")
                          : QStringLiteral("--");
        } else if (item == "gpu_temperature") {
            c.display_item = DisplayItem::GpuTemp;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::GpuTemp, QStringLiteral("GPU"));
            c.value = snapshot.hw.gpu_temp_c.has_value()
                          ? (QString::number(*snapshot.hw.gpu_temp_c, 'f', 0) + "°C")
                          : QStringLiteral("--");
        } else if (item == "hdd_temperature") {
            c.display_item = DisplayItem::HddTemp;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::HddTemp, QStringLiteral("HDD"));
            c.value = snapshot.hw.hdd_temp_c.has_value()
                          ? (QString::number(*snapshot.hw.hdd_temp_c, 'f', 0) + "°C")
                          : QStringLiteral("--");
        } else if (item == "main_board_temperature") {
            c.display_item = DisplayItem::MainBoardTemp;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::MainBoardTemp, QStringLiteral("MBD"));
            c.value = snapshot.hw.mainboard_temp_c.has_value()
                          ? (QString::number(*snapshot.hw.mainboard_temp_c, 'f', 0) + "°C")
                          : QStringLiteral("--");
        } else if (item == "cpu_freq") {
            c.display_item = DisplayItem::CpuFreq;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::CpuFreq, QStringLiteral("Freq"));
            c.value = QString::number(snapshot.sys.cpu_freq_mhz / 1000.0, 'f', 2) + " GHz";
        } else if (item == "today_traffic") {
            c.display_item = DisplayItem::TodayTraffic;
            c.has_display_item = true;
            c.label = custom_lbl(DisplayItem::TodayTraffic, QStringLiteral("Today"));
            c.value = FloatingWindow::FormatTrafficKib(snapshot.today_total_kib);
        } else {
            continue;
        }
        cells.push_back(std::move(c));
    }

    for (const auto& p : snapshot.plugin_items) {
        TaskbarCell c;
        c.key = "plugin:" + p.plugin_id + ":" + p.item_id;
        c.label = QString::fromStdString(p.label).trimmed();
        c.value = QString::fromStdString(p.value).trimmed();
        cells.push_back(std::move(c));
    }

    if (cells.empty()) {
        TaskbarCell up;
        up.label = QStringLiteral("↑");
        up.value = QStringLiteral("0 B/s");
        cells.push_back(up);
    }

    auto format_cell_html = [&](const TaskbarCell& cell, int pad_val_width) -> QString {
        QString txt;
        if (config.taskbar_value_right_align && pad_val_width > 0) {
            txt = cell.label + " " + cell.value.rightJustified(pad_val_width, QLatin1Char(' '));
        } else {
            txt = cell.label + " " + cell.value;
        }
        const QString esc = txt.toHtmlEscaped();
        if (config.use_custom_colors && cell.has_display_item) {
            auto cit = config.text_colors.find(cell.display_item);
            if (cit != config.text_colors.end()) {
                return QString("<span foreground=\"%1\">%2</span>")
                    .arg(QString::fromStdString(RgbToHex(cit->second)), esc);
            }
        }
        if (config.taskbar_theme == TaskbarTheme::Custom) {
            return QString("<span foreground=\"%1\">%2</span>")
                .arg(QString::fromStdString(RgbToHex(config.taskbar_text_color)), esc);
        }
        return esc;
    };

    auto min_value_chars = [](const std::string& key) -> int {
        if (key == "up" || key == "down" || key == "total_speed") {
            return 10;
        }
        if (key == "today_traffic" || key == "cpu_freq") {
            return 8;
        }
        if (key == "cpu" || key == "memory" || key == "gpu_usage" || key == "hdd_usage" ||
            key == "cpu_temperature" || key == "gpu_temperature" || key == "hdd_temperature" ||
            key == "main_board_temperature") {
            return 4;
        }
        return 0;
    };

    const int gap_spaces = std::max(1, (config.taskbar_item_spacing + 2) / 3);
    const QString sep(gap_spaces, QLatin1Char(' '));

    QString span_attrs;
    if (config.use_custom_font && !config.font_family.empty()) {
        const int pt = config.taskbar_horizontal_arrange
                           ? std::clamp(config.font_size, 8, 13)
                           : std::clamp(config.font_size - 1, 7, 10);
        const QString desc =
            QString("%1 %2").arg(QString::fromStdString(config.font_family)).arg(pt);
        span_attrs = QString("font_desc=\"%1\"").arg(desc.toHtmlEscaped());
    } else if (config.taskbar_horizontal_arrange) {
        span_attrs = QStringLiteral("font_family=\"monospace\" size=\"medium\"");
    } else {
        span_attrs = QStringLiteral("font_family=\"monospace\" size=\"small\"");
    }

    if (config.taskbar_horizontal_arrange) {
        QStringList parts;
        for (const auto& c : cells) {
            const int pad_w = config.taskbar_value_right_align ? min_value_chars(c.key) : 0;
            parts << format_cell_html(c, pad_w);
        }
        return QString("<span %1> %2 </span>").arg(span_attrs, parts.join(sep));
    }

    // Classic Windows TrafficMonitor 2-row stacked layout for native XFCE/Kali taskbar panel
    const std::size_t num_cols = (cells.size() + 1) / 2;
    QStringList row0;
    QStringList row1;
    for (std::size_t col = 0; col < num_cols; ++col) {
        const std::size_t i0 = col * 2;
        const std::size_t i1 = i0 + 1;
        int val_w = std::max(static_cast<int>(cells[i0].value.size()), min_value_chars(cells[i0].key));
        int lbl_w = static_cast<int>(cells[i0].label.size());
        if (i1 < cells.size()) {
            val_w = std::max(
                val_w,
                std::max(static_cast<int>(cells[i1].value.size()), min_value_chars(cells[i1].key)));
            lbl_w = std::max(lbl_w, static_cast<int>(cells[i1].label.size()));
        }

        TaskbarCell c0 = cells[i0];
        c0.label = c0.label.leftJustified(lbl_w, QLatin1Char(' '));
        row0 << format_cell_html(c0, val_w);

        if (i1 < cells.size()) {
            TaskbarCell c1 = cells[i1];
            c1.label = c1.label.leftJustified(lbl_w, QLatin1Char(' '));
            row1 << format_cell_html(c1, val_w);
        } else {
            row1 << QString(lbl_w + 1 + val_w, QLatin1Char(' '));
        }
    }

    return QString("<span %1> %2 \n %3 </span>")
        .arg(span_attrs, row0.join(sep), row1.join(sep));
}

void TaskbarWindow::Reposition() {
    QFont f = font();
    if (config_.use_custom_font && !config_.font_family.empty()) {
        f.setFamily(QString::fromStdString(config_.font_family));
    }
    const int pt = std::clamp(config_.font_size, 8, 13);
    f.setPointSize(pt);
    const QFontMetrics fm(f);

    const auto cells = BuildCells();
    const int spacing = std::clamp(config_.taskbar_item_spacing, 2, 24);
    const int pad_x = 8;

    int desired_w = 120;
    int desired_h = 28;

    if (config_.taskbar_horizontal_arrange) {
        desired_h = std::max(28, fm.height() + 12);
        int total_w = pad_x * 2;
        for (std::size_t i = 0; i < cells.size(); ++i) {
            int cw = fm.horizontalAdvance(cells[i].label + " " + cells[i].value) + 8;
            if (config_.taskbar_value_right_align &&
                (cells[i].key == "up" || cells[i].key == "down" ||
                 cells[i].key == "total_speed")) {
                cw = std::max(cw, fm.horizontalAdvance(cells[i].label + " 999.9 KB/s") + 8);
            }
            total_w += cw;
            if (i + 1 < cells.size()) {
                total_w += spacing;
            }
        }
        desired_w = std::max(100, total_w);
    } else {
        // Classic Windows TrafficMonitor 2-row stacked taskbar layout
        const int row_h = std::max(15, fm.height() + 2);
        desired_h = row_h * 2 + 4;
        const std::size_t num_cols = (cells.size() + 1) / 2;
        int total_w = pad_x * 2;
        for (std::size_t col = 0; col < num_cols; ++col) {
            const std::size_t idx0 = col * 2;
            const std::size_t idx1 = idx0 + 1;
            int col_w = fm.horizontalAdvance(cells[idx0].label + " " + cells[idx0].value) + 8;
            if (idx1 < cells.size()) {
                col_w = std::max(
                    col_w, fm.horizontalAdvance(cells[idx1].label + " " + cells[idx1].value) + 8);
            }
            col_w = std::max(col_w, 56);
            total_w += col_w;
            if (col + 1 < num_cols) {
                total_w += spacing;
            }
        }
        desired_w = std::max(100, total_w);
    }

    if (width() != desired_w || height() != desired_h) {
        setFixedSize(desired_w, desired_h);
    }

    const auto screens = QGuiApplication::screens();
    QScreen* screen = QGuiApplication::primaryScreen();
    if (config_.taskbar_display_index >= 0 &&
        config_.taskbar_display_index < static_cast<int>(screens.size())) {
        screen = screens[config_.taskbar_display_index];
    }
    if (!screen) {
        return;
    }
    const QRect geom = screen->geometry();
    const int max_x = std::max(0, geom.width() - width());
    const int x = geom.left() + std::clamp(config_.taskbar_x_offset, 0, max_x);
    const int y = (config_.taskbar_position == TaskbarPosition::Bottom)
                      ? (geom.bottom() - height() + 1)
                      : geom.top();
    move(x, y);
}

void TaskbarWindow::paintEvent(QPaintEvent* /*event*/) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    QColor bg_color(24, 28, 36, 235);
    QColor fg_color(235, 240, 248);

    if (config_.taskbar_theme == TaskbarTheme::Light) {
        bg_color = QColor(242, 244, 248, 238);
        fg_color = QColor(24, 28, 36);
    } else if (config_.taskbar_theme == TaskbarTheme::Custom) {
        bg_color = QColor(config_.taskbar_bg_color.r, config_.taskbar_bg_color.g,
                          config_.taskbar_bg_color.b, 238);
        fg_color = QColor(config_.taskbar_text_color.r, config_.taskbar_text_color.g,
                          config_.taskbar_text_color.b);
    } else if (config_.taskbar_theme == TaskbarTheme::Auto) {
        const QColor win = QApplication::palette().color(QPalette::Window);
        if (win.lightness() > 128) {
            bg_color = QColor(242, 244, 248, 238);
            fg_color = QColor(24, 28, 36);
        }
    }

    if (!config_.taskbar_transparent) {
        QPainterPath path;
        path.addRoundedRect(rect().adjusted(1, 1, -1, -1), 5, 5);
        p.fillPath(path, bg_color);
        p.setPen(QColor(110, 120, 140, 140));
        p.drawPath(path);
    }

    QFont f = p.font();
    if (config_.use_custom_font && !config_.font_family.empty()) {
        f.setFamily(QString::fromStdString(config_.font_family));
    }
    f.setPointSize(std::clamp(config_.font_size, 8, 13));
    p.setFont(f);
    const QFontMetrics fm(f);

    const auto cells = BuildCells();
    const int spacing = std::clamp(config_.taskbar_item_spacing, 2, 24);
    const int pad_x = 8;

    auto draw_cell = [&](const TaskbarCell& cell, const QRect& cell_rect) {
        const bool show_graph =
            (cell.graph_ratio >= 0.0) &&
            ((cell.is_net_speed && config_.taskbar_show_net_speed_graph) ||
             (!cell.is_net_speed && config_.taskbar_show_resource_graph));

        if (show_graph) {
            const QColor gcol(config_.taskbar_graph_color.r, config_.taskbar_graph_color.g,
                              config_.taskbar_graph_color.b, 75);
            if (config_.taskbar_graph_mode == GraphDisplayMode::Bar) {
                const int fill_w =
                    std::max(1, static_cast<int>(std::round(cell_rect.width() * cell.graph_ratio)));
                p.fillRect(QRect(cell_rect.left(), cell_rect.top() + 1, fill_w,
                                 std::max(2, cell_rect.height() - 2)),
                           gcol);
            } else {
                // Plot / sparkline mode
                auto hit = graph_history_.find(cell.key);
                if (hit != graph_history_.end() && hit->second.size() >= 2) {
                    const auto& q = hit->second;
                    QPainterPath spark;
                    const double dx =
                        static_cast<double>(cell_rect.width()) / static_cast<double>(q.size() - 1);
                    spark.moveTo(cell_rect.left(), cell_rect.bottom());
                    for (std::size_t i = 0; i < q.size(); ++i) {
                        const double sx = cell_rect.left() + dx * static_cast<double>(i);
                        const double sy =
                            cell_rect.bottom() - q[i] * static_cast<double>(cell_rect.height() - 2);
                        spark.lineTo(sx, sy);
                    }
                    spark.lineTo(cell_rect.right(), cell_rect.bottom());
                    spark.closeSubpath();
                    p.fillPath(spark, gcol);
                }
            }
        }

        QColor pen = fg_color;
        if (config_.use_custom_colors && cell.has_display_item) {
            auto cit = config_.text_colors.find(cell.display_item);
            if (cit != config_.text_colors.end()) {
                pen = QColor(cit->second.r, cit->second.g, cit->second.b);
            }
        }
        p.setPen(pen);

        const QRect inner = cell_rect.adjusted(2, 0, -2, 0);
        if (config_.taskbar_value_right_align && !cell.label.isEmpty()) {
            p.drawText(inner, Qt::AlignLeft | Qt::AlignVCenter, cell.label);
            p.drawText(inner, Qt::AlignRight | Qt::AlignVCenter, cell.value);
        } else {
            p.drawText(inner, Qt::AlignLeft | Qt::AlignVCenter, cell.label + " " + cell.value);
        }
    };

    if (config_.taskbar_horizontal_arrange) {
        int x = pad_x;
        for (const auto& cell : cells) {
            int cw = fm.horizontalAdvance(cell.label + " " + cell.value) + 8;
            if (config_.taskbar_value_right_align &&
                (cell.key == "up" || cell.key == "down" || cell.key == "total_speed")) {
                cw = std::max(cw, fm.horizontalAdvance(cell.label + " 999.9 KB/s") + 8);
            }
            draw_cell(cell, QRect(x, 2, cw, height() - 4));
            x += cw + spacing;
        }
    } else {
        const int row_h = (height() - 4) / 2;
        const std::size_t num_cols = (cells.size() + 1) / 2;
        int x = pad_x;
        for (std::size_t col = 0; col < num_cols; ++col) {
            const std::size_t idx0 = col * 2;
            const std::size_t idx1 = idx0 + 1;
            int col_w = fm.horizontalAdvance(cells[idx0].label + " " + cells[idx0].value) + 8;
            if (idx1 < cells.size()) {
                col_w = std::max(
                    col_w, fm.horizontalAdvance(cells[idx1].label + " " + cells[idx1].value) + 8);
            }
            col_w = std::max(col_w, 56);

            draw_cell(cells[idx0], QRect(x, 2, col_w, row_h));
            if (idx1 < cells.size()) {
                draw_cell(cells[idx1], QRect(x, 2 + row_h, col_w, row_h));
            }
            x += col_w + spacing;
        }
    }
}

void TaskbarWindow::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && !config_.lock_position) {
        dragging_ = true;
        drag_start_global_x_ = static_cast<int>(event->globalPosition().x());
        drag_start_offset_x_ = config_.taskbar_x_offset;
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void TaskbarWindow::mouseMoveEvent(QMouseEvent* event) {
    if (dragging_ && !config_.lock_position && (event->buttons() & Qt::LeftButton)) {
        const int dx = static_cast<int>(event->globalPosition().x()) - drag_start_global_x_;
        config_.taskbar_x_offset = std::max(0, drag_start_offset_x_ + dx);
        Reposition();
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void TaskbarWindow::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && dragging_) {
        dragging_ = false;
        emit xOffsetChanged(config_.taskbar_x_offset);
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void TaskbarWindow::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        emit doubleClicked();
        event->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

void TaskbarWindow::contextMenuEvent(QContextMenuEvent* event) {
    emit contextMenuRequested(event->globalPos());
    event->accept();
}

}  // namespace tm_linux

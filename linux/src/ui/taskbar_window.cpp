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

namespace tm_linux {

TaskbarWindow::TaskbarWindow(QWidget* parent)
    : QWidget(parent,
              Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool |
                  Qt::WindowDoesNotAcceptFocus) {
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    setFixedHeight(28);
    Reposition();
}

void TaskbarWindow::ApplyConfig(const AppConfig& config) {
    config_ = config;
    config_.Clamp();
    Reposition();
    update();
}

void TaskbarWindow::UpdateSnapshot(const MonitorSnapshot& snapshot) {
    snapshot_ = snapshot;
    Reposition();
    update();
}

QString TaskbarWindow::BuildBarText() const {
    QStringList parts;
    for (const auto& item : config_.visible_items) {
        if (item == "up") {
            parts << ("↑ " + FloatingWindow::FormatSpeed(snapshot_.net.tx_bytes_per_sec,
                                                         config_.unit_mode, config_.short_unit));
        } else if (item == "down") {
            parts << ("↓ " + FloatingWindow::FormatSpeed(snapshot_.net.rx_bytes_per_sec,
                                                         config_.unit_mode, config_.short_unit));
        } else if (item == "cpu") {
            parts << ("CPU " + QString::number(snapshot_.sys.cpu_usage_percent, 'f', 0) + "%");
        } else if (item == "memory") {
            parts << ("MEM " + QString::number(snapshot_.sys.memory.usage_percent, 'f', 0) + "%");
        } else if (item == "gpu_usage") {
            const QString v =
                snapshot_.hw.gpu_usage_percent.has_value()
                    ? (QString::number(*snapshot_.hw.gpu_usage_percent, 'f', 0) + "%")
                    : QStringLiteral("--");
            parts << ("GPU " + v);
        } else if (item == "cpu_temperature") {
            const QString v =
                snapshot_.hw.cpu_temp_c.has_value()
                    ? (QString::number(*snapshot_.hw.cpu_temp_c, 'f', 0) + "°C")
                    : QStringLiteral("--");
            parts << ("CPU " + v);
        } else if (item == "gpu_temperature") {
            const QString v =
                snapshot_.hw.gpu_temp_c.has_value()
                    ? (QString::number(*snapshot_.hw.gpu_temp_c, 'f', 0) + "°C")
                    : QStringLiteral("--");
            parts << ("GPU " + v);
        } else if (item == "today_traffic") {
            parts << ("Today " + FloatingWindow::FormatTrafficKib(snapshot_.today_total_kib));
        }
    }

    for (const auto& p : snapshot_.plugin_items) {
        parts << (QString::fromStdString(p.label) + " " + QString::fromStdString(p.value));
    }

    if (parts.isEmpty()) {
        return QStringLiteral("↑ 0 B/s  ↓ 0 B/s");
    }
    return parts.join(QStringLiteral("  |  "));
}

void TaskbarWindow::Reposition() {
    QFont f = font();
    if (config_.use_custom_font && !config_.font_family.empty()) {
        f.setFamily(QString::fromStdString(config_.font_family));
    }
    f.setPointSize(std::clamp(config_.font_size, 8, 13));
    const QFontMetrics fm(f);
    const int desired_w = std::max(140, fm.horizontalAdvance(BuildBarText()) + 24);
    if (width() != desired_w) {
        setFixedWidth(desired_w);
    }

    QScreen* screen = QGuiApplication::primaryScreen();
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

    QPainterPath path;
    path.addRoundedRect(rect().adjusted(1, 1, -1, -1), 6, 6);
    p.fillPath(path, bg_color);
    p.setPen(QColor(110, 120, 140, 150));
    p.drawPath(path);

    QFont f = p.font();
    if (config_.use_custom_font && !config_.font_family.empty()) {
        f.setFamily(QString::fromStdString(config_.font_family));
    }
    f.setPointSize(std::clamp(config_.font_size, 8, 13));
    p.setFont(f);
    p.setPen(fg_color);
    p.drawText(rect().adjusted(10, 0, -10, 0), Qt::AlignVCenter | Qt::AlignHCenter,
               BuildBarText());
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

void TaskbarWindow::contextMenuEvent(QContextMenuEvent* event) {
    emit contextMenuRequested(event->globalPos());
    event->accept();
}

}  // namespace tm_linux

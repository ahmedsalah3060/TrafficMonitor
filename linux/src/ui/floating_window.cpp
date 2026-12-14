#include "ui/floating_window.h"

#include <QContextMenuEvent>
#include <QFont>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace tm_linux {

FloatingWindow::FloatingWindow(QWidget* parent)
    : QWidget(parent, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool) {
    setAttribute(Qt::WA_TranslucentBackground, true);
    setMouseTracking(true);
    RefreshGeometry();
}

void FloatingWindow::SetSkin(const SkinData& skin) {
    skin_ = skin;
    bg_s_ = (!skin_.background_s_path.empty())
                ? QPixmap(QString::fromStdString(skin_.background_s_path.string()))
                : QPixmap();
    bg_l_ = (!skin_.background_l_path.empty())
                ? QPixmap(QString::fromStdString(skin_.background_l_path.string()))
                : QPixmap();
    RefreshGeometry();
    update();
}

void FloatingWindow::SetLanguage(const LanguagePack& lang) {
    lang_ = lang;
    update();
}

void FloatingWindow::SetShowMoreInfo(bool show_more) {
    if (show_more_info_ == show_more) {
        return;
    }
    show_more_info_ = show_more;
    RefreshGeometry();
    update();
}

void FloatingWindow::UpdateSnapshot(const MonitorSnapshot& snapshot) {
    snapshot_ = snapshot;
    update();
}

void FloatingWindow::RefreshGeometry() {
    const SkinLayout& layout = show_more_info_ ? skin_.layout_l : skin_.layout_s;
    const int w = std::max(80, layout.width);
    const int h = std::max(24, layout.height);
    setFixedSize(w, h);
}

QString FloatingWindow::FormatSpeed(double bytes_per_sec) {
    if (bytes_per_sec < 0.0) {
        bytes_per_sec = 0.0;
    }
    constexpr double kKiB = 1024.0;
    constexpr double kMiB = 1024.0 * 1024.0;
    constexpr double kGiB = 1024.0 * 1024.0 * 1024.0;

    if (bytes_per_sec >= kGiB) {
        return QString::number(bytes_per_sec / kGiB, 'f', 2) + " GB/s";
    }
    if (bytes_per_sec >= kMiB) {
        return QString::number(bytes_per_sec / kMiB, 'f', 2) + " MB/s";
    }
    if (bytes_per_sec >= kKiB) {
        return QString::number(bytes_per_sec / kKiB, 'f', 1) + " KB/s";
    }
    return QString::number(std::round(bytes_per_sec), 'f', 0) + " B/s";
}

QString FloatingWindow::FormatTrafficKib(uint64_t kib) {
    constexpr double kMiB = 1024.0;
    constexpr double kGiB = 1024.0 * 1024.0;

    const double val = static_cast<double>(kib);
    if (val >= kGiB) {
        return QString::number(val / kGiB, 'f', 2) + " GB";
    }
    if (val >= kMiB) {
        return QString::number(val / kMiB, 'f', 2) + " MB";
    }
    return QString::number(kib) + " KB";
}

QString FloatingWindow::LabelForItem(DisplayItem item) const {
    if (skin_.no_label) {
        return {};
    }
    auto it = skin_.display_text.find(item);
    if (it != skin_.display_text.end()) {
        return QString::fromStdString(it->second);
    }

    switch (item) {
        case DisplayItem::Up:
            return QString::fromStdString(lang_.Get("IDS_UPLOAD_DISP", "UP")) + ": ";
        case DisplayItem::Down:
            return QString::fromStdString(lang_.Get("IDS_DOWNLOAD_DISP", "DN")) + ": ";
        case DisplayItem::TotalSpeed:
            return QStringLiteral("↑↓: ");
        case DisplayItem::TodayTraffic:
            return QStringLiteral("Today: ");
        case DisplayItem::Cpu:
            return QStringLiteral("CPU: ");
        case DisplayItem::Memory:
            return QString::fromStdString(lang_.Get("IDS_MEMORY_DISP", "MEM")) + ": ";
        case DisplayItem::GpuUsage:
            return QStringLiteral("GPU: ");
        case DisplayItem::CpuTemp:
            return QStringLiteral("CPU T: ");
        case DisplayItem::GpuTemp:
            return QStringLiteral("GPU T: ");
        case DisplayItem::HddTemp:
            return QStringLiteral("HDD T: ");
        case DisplayItem::MainBoardTemp:
            return QStringLiteral("MB T: ");
        case DisplayItem::HddUsage:
            return QStringLiteral("HDD: ");
        case DisplayItem::CpuFreq:
            return QStringLiteral("Freq: ");
    }
    return {};
}

QString FloatingWindow::ValueForItem(DisplayItem item) const {
    switch (item) {
        case DisplayItem::Up:
            return FormatSpeed(snapshot_.net.tx_bytes_per_sec);
        case DisplayItem::Down:
            return FormatSpeed(snapshot_.net.rx_bytes_per_sec);
        case DisplayItem::TotalSpeed:
            return FormatSpeed(snapshot_.net.rx_bytes_per_sec + snapshot_.net.tx_bytes_per_sec);
        case DisplayItem::TodayTraffic:
            return FormatTrafficKib(snapshot_.today_total_kib);
        case DisplayItem::Cpu:
            return QString::number(snapshot_.sys.cpu_usage_percent, 'f', 0) + "%";
        case DisplayItem::Memory:
            return QString::number(snapshot_.sys.memory.usage_percent, 'f', 0) + "%";
        case DisplayItem::GpuUsage:
            return snapshot_.hw.gpu_usage_percent.has_value()
                       ? (QString::number(*snapshot_.hw.gpu_usage_percent, 'f', 0) + "%")
                       : QStringLiteral("--");
        case DisplayItem::CpuTemp:
            return snapshot_.hw.cpu_temp_c.has_value()
                       ? (QString::number(*snapshot_.hw.cpu_temp_c, 'f', 0) + "°C")
                       : QStringLiteral("--");
        case DisplayItem::GpuTemp:
            return snapshot_.hw.gpu_temp_c.has_value()
                       ? (QString::number(*snapshot_.hw.gpu_temp_c, 'f', 0) + "°C")
                       : QStringLiteral("--");
        case DisplayItem::HddTemp:
            return snapshot_.hw.hdd_temp_c.has_value()
                       ? (QString::number(*snapshot_.hw.hdd_temp_c, 'f', 0) + "°C")
                       : QStringLiteral("--");
        case DisplayItem::MainBoardTemp:
            return snapshot_.hw.mainboard_temp_c.has_value()
                       ? (QString::number(*snapshot_.hw.mainboard_temp_c, 'f', 0) + "°C")
                       : QStringLiteral("--");
        case DisplayItem::HddUsage:
            return QString::number(snapshot_.sys.disk_usage_percent, 'f', 0) + "%";
        case DisplayItem::CpuFreq:
            return QString::number(snapshot_.sys.cpu_freq_mhz / 1000.0, 'f', 2) + " GHz";
    }
    return {};
}

void FloatingWindow::paintEvent(QPaintEvent* /*event*/) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    const QPixmap& bg = show_more_info_ ? bg_l_ : bg_s_;
    if (!bg.isNull()) {
        painter.drawPixmap(rect(), bg);
    } else {
        QPainterPath path;
        path.addRoundedRect(rect().adjusted(1, 1, -1, -1), 8, 8);
        painter.fillPath(path, QColor(24, 28, 36, 220));
        painter.setPen(QColor(90, 100, 120, 180));
        painter.drawPath(path);
    }

    QFont font = painter.font();
    if (!skin_.font.name.empty()) {
        font.setFamily(QString::fromStdString(skin_.font.name));
    }
    font.setPointSize(std::max(7, skin_.font.size));
    font.setBold(skin_.font.bold);
    font.setItalic(skin_.font.italic);
    font.setUnderline(skin_.font.underline);
    font.setStrikeOut(skin_.font.strike_out);
    painter.setFont(font);

    const SkinLayout& layout = show_more_info_ ? skin_.layout_l : skin_.layout_s;
    const int text_h = std::max(12, skin_.text_height);

    // Draw items in canonical order so color indices match skin.xml/skin.ini order.
    const DisplayItem order[] = {
        DisplayItem::Up,
        DisplayItem::Down,
        DisplayItem::Cpu,
        DisplayItem::Memory,
        DisplayItem::GpuUsage,
        DisplayItem::CpuTemp,
        DisplayItem::GpuTemp,
        DisplayItem::HddTemp,
        DisplayItem::MainBoardTemp,
        DisplayItem::TotalSpeed,
        DisplayItem::TodayTraffic,
        DisplayItem::HddUsage,
        DisplayItem::CpuFreq,
    };

    const bool has_custom_bg = !bg.isNull();
    std::size_t color_idx = 0;
    for (DisplayItem item : order) {
        auto it = layout.items.find(item);
        if (it == layout.items.end() || !it->second.show || it->second.width <= 0) {
            ++color_idx;
            continue;
        }

        const SkinItemLayout& item_layout = it->second;
        const RgbColor c = skin_.ColorForIndex(color_idx);
        const QColor pen_color =
            (has_custom_bg || !skin_.text_colors.empty()) ? QColor(c.r, c.g, c.b)
                                                          : QColor(235, 240, 248);
        painter.setPen(pen_color);

        const QRect item_rect(item_layout.x, item_layout.y, item_layout.width, text_h);
        const QString label = LabelForItem(item);
        const QString value = ValueForItem(item);
        const QString combined = label + value;

        if (item_layout.align == TextAlignment::Side && !label.isEmpty()) {
            const QFontMetrics fm(font);
            if (fm.horizontalAdvance(combined) < item_rect.width()) {
                painter.drawText(item_rect, Qt::AlignLeft | Qt::AlignVCenter, label);
                painter.drawText(item_rect, Qt::AlignRight | Qt::AlignVCenter, value);
            } else {
                painter.drawText(item_rect, Qt::AlignLeft | Qt::AlignVCenter, combined);
            }
        } else {
            int qt_align = Qt::AlignLeft | Qt::AlignVCenter;
            if (item_layout.align == TextAlignment::Right) {
                qt_align = Qt::AlignRight | Qt::AlignVCenter;
            } else if (item_layout.align == TextAlignment::Center) {
                qt_align = Qt::AlignHCenter | Qt::AlignVCenter;
            }
            painter.drawText(item_rect, qt_align, combined);
        }

        ++color_idx;
    }
}

void FloatingWindow::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        dragging_ = true;
        drag_offset_ = event->globalPosition().toPoint() - frameGeometry().topLeft();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void FloatingWindow::mouseMoveEvent(QMouseEvent* event) {
    if (dragging_ && (event->buttons() & Qt::LeftButton)) {
        move(event->globalPosition().toPoint() - drag_offset_);
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void FloatingWindow::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && dragging_) {
        dragging_ = false;
        emit positionChanged(pos());
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void FloatingWindow::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        SetShowMoreInfo(!show_more_info_);
        emit showMoreInfoToggled(show_more_info_);
        event->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

void FloatingWindow::contextMenuEvent(QContextMenuEvent* event) {
    emit contextMenuRequested(event->globalPos());
    event->accept();
}

}  // namespace tm_linux

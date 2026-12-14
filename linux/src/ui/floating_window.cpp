#include "ui/floating_window.h"

#include <QContextMenuEvent>
#include <QFont>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>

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

void FloatingWindow::ApplyConfig(const AppConfig& config) {
    const bool flags_changed = (config_.always_on_top != config.always_on_top) ||
                               (config_.mouse_through != config.mouse_through);
    config_ = config;
    config_.Clamp();
    show_more_info_ = config_.show_more_info;

    setWindowOpacity(config_.opacity);

    if (flags_changed) {
        const bool was_visible = isVisible();
        Qt::WindowFlags flags = Qt::FramelessWindowHint | Qt::Tool;
        if (config_.always_on_top) {
            flags |= Qt::WindowStaysOnTopHint;
        }
        if (config_.mouse_through) {
            flags |= Qt::WindowTransparentForInput;
        }
        setWindowFlags(flags);
        setAttribute(Qt::WA_TranslucentBackground, true);
        if (was_visible) {
            show();
        }
    }

    RefreshGeometry();
    update();
}

void FloatingWindow::SetShowMoreInfo(bool show_more) {
    if (show_more_info_ == show_more) {
        return;
    }
    show_more_info_ = show_more;
    config_.show_more_info = show_more;
    RefreshGeometry();
    update();
}

void FloatingWindow::UpdateSnapshot(const MonitorSnapshot& snapshot) {
    const std::size_t prev_plugins = snapshot_.plugin_items.size();
    snapshot_ = snapshot;
    if (prev_plugins != snapshot_.plugin_items.size()) {
        RefreshGeometry();
    }
    update();
}

void FloatingWindow::RefreshGeometry() {
    const SkinLayout& layout = show_more_info_ ? skin_.layout_l : skin_.layout_s;
    const int w = std::max(80, layout.width);
    const int extra_plugin_h =
        (show_more_info_ && !snapshot_.plugin_items.empty())
            ? static_cast<int>(snapshot_.plugin_items.size()) * std::max(16, skin_.text_height) + 6
            : 0;
    const int h = std::max(24, layout.height) + extra_plugin_h;
    setFixedSize(w, h);
}

QPoint FloatingWindow::SnapPosition(const QPoint& pos) const {
    if (!config_.snap_to_edges) {
        return pos;
    }
    QScreen* screen = QGuiApplication::screenAt(pos + QPoint(width() / 2, height() / 2));
    if (!screen) {
        screen = QGuiApplication::primaryScreen();
    }
    if (!screen) {
        return pos;
    }

    constexpr int kSnapPx = 12;
    const QRect area = screen->availableGeometry();
    int x = pos.x();
    int y = pos.y();

    if (std::abs(x - area.left()) <= kSnapPx) {
        x = area.left();
    } else if (std::abs((x + width()) - (area.right() + 1)) <= kSnapPx) {
        x = area.right() + 1 - width();
    }

    if (std::abs(y - area.top()) <= kSnapPx) {
        y = area.top();
    } else if (std::abs((y + height()) - (area.bottom() + 1)) <= kSnapPx) {
        y = area.bottom() + 1 - height();
    }

    return QPoint(x, y);
}

QString FloatingWindow::FormatSpeed(double bytes_per_sec, SpeedUnitMode mode, bool short_unit) {
    if (bytes_per_sec < 0.0) {
        bytes_per_sec = 0.0;
    }
    constexpr double kKiB = 1024.0;
    constexpr double kMiB = 1024.0 * 1024.0;
    constexpr double kGiB = 1024.0 * 1024.0 * 1024.0;

    const bool is_bits = (mode == SpeedUnitMode::AutoBits || mode == SpeedUnitMode::FixedKb ||
                          mode == SpeedUnitMode::FixedMb);
    const double val = is_bits ? (bytes_per_sec * 8.0) : bytes_per_sec;

    auto unit = [is_bits, short_unit](const char* full_byte, const char* short_byte,
                                      const char* full_bit, const char* short_bit) -> QString {
        if (is_bits) {
            return QString::fromLatin1(short_unit ? short_bit : full_bit);
        }
        return QString::fromLatin1(short_unit ? short_byte : full_byte);
    };

    if (mode == SpeedUnitMode::FixedKB || mode == SpeedUnitMode::FixedKb) {
        return QString::number(val / kKiB, 'f', 1) + unit(" KB/s", "K", " Kb/s", "k");
    }
    if (mode == SpeedUnitMode::FixedMB || mode == SpeedUnitMode::FixedMb) {
        return QString::number(val / kMiB, 'f', 2) + unit(" MB/s", "M", " Mb/s", "m");
    }

    if (val >= kGiB) {
        return QString::number(val / kGiB, 'f', 2) + unit(" GB/s", "G", " Gb/s", "g");
    }
    if (val >= kMiB) {
        return QString::number(val / kMiB, 'f', 2) + unit(" MB/s", "M", " Mb/s", "m");
    }
    if (val >= kKiB) {
        return QString::number(val / kKiB, 'f', 1) + unit(" KB/s", "K", " Kb/s", "k");
    }
    return QString::number(std::round(val), 'f', 0) + unit(" B/s", "B", " b/s", "b");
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
            return FormatSpeed(snapshot_.net.tx_bytes_per_sec, config_.unit_mode,
                               config_.short_unit);
        case DisplayItem::Down:
            return FormatSpeed(snapshot_.net.rx_bytes_per_sec, config_.unit_mode,
                               config_.short_unit);
        case DisplayItem::TotalSpeed:
            return FormatSpeed(snapshot_.net.rx_bytes_per_sec + snapshot_.net.tx_bytes_per_sec,
                               config_.unit_mode, config_.short_unit);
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
    if (!bg.isNull() && !config_.use_custom_colors) {
        painter.drawPixmap(rect(), bg);
    } else {
        QPainterPath path;
        path.addRoundedRect(rect().adjusted(1, 1, -1, -1), 8, 8);
        const QColor fill_col = config_.use_custom_colors
                                    ? QColor(config_.bg_color.r, config_.bg_color.g,
                                             config_.bg_color.b, 230)
                                    : QColor(24, 28, 36, 220);
        painter.fillPath(path, fill_col);
        painter.setPen(QColor(90, 100, 120, 180));
        painter.drawPath(path);
    }

    QFont font = painter.font();
    if (config_.use_custom_font) {
        if (!config_.font_family.empty()) {
            font.setFamily(QString::fromStdString(config_.font_family));
        }
        font.setPointSize(std::max(7, config_.font_size));
    } else {
        if (!skin_.font.name.empty()) {
            font.setFamily(QString::fromStdString(skin_.font.name));
        }
        font.setPointSize(std::max(7, skin_.font.size));
        font.setBold(skin_.font.bold);
        font.setItalic(skin_.font.italic);
        font.setUnderline(skin_.font.underline);
        font.setStrikeOut(skin_.font.strike_out);
    }
    painter.setFont(font);

    const SkinLayout& layout = show_more_info_ ? skin_.layout_l : skin_.layout_s;
    const int text_h = std::max(12, skin_.text_height);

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

    const bool has_custom_bg = !bg.isNull() && !config_.use_custom_colors;
    std::size_t color_idx = 0;
    for (DisplayItem item : order) {
        // When swap_up_down is enabled, render Up in Down's slot and vice versa.
        DisplayItem layout_key = item;
        if (config_.swap_up_down) {
            if (item == DisplayItem::Up) {
                layout_key = DisplayItem::Down;
            } else if (item == DisplayItem::Down) {
                layout_key = DisplayItem::Up;
            }
        }

        auto it = layout.items.find(layout_key);
        if (it == layout.items.end() || !it->second.show || it->second.width <= 0) {
            ++color_idx;
            continue;
        }

        const SkinItemLayout& item_layout = it->second;
        QColor pen_color(235, 240, 248);
        if (config_.use_custom_colors) {
            auto cit = config_.text_colors.find(item);
            if (cit != config_.text_colors.end()) {
                pen_color = QColor(cit->second.r, cit->second.g, cit->second.b);
            }
        } else if (has_custom_bg || !skin_.text_colors.empty()) {
            const RgbColor c = skin_.ColorForIndex(color_idx);
            pen_color = QColor(c.r, c.g, c.b);
        }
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

    // Render enabled plugin items below the standard layout when expanded
    if (show_more_info_ && !snapshot_.plugin_items.empty()) {
        int y = std::max(24, layout.height) + 2;
        const int row_h = std::max(16, text_h);
        painter.setPen(QColor(220, 230, 245));
        for (const auto& pitem : snapshot_.plugin_items) {
            const QRect row_rect(10, y, width() - 20, row_h);
            const QString lbl = QString::fromStdString(pitem.label);
            const QString val = QString::fromStdString(pitem.value);
            painter.drawText(row_rect, Qt::AlignLeft | Qt::AlignVCenter, lbl);
            painter.drawText(row_rect, Qt::AlignRight | Qt::AlignVCenter, val);
            y += row_h;
        }
    }
}

void FloatingWindow::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && !config_.lock_position) {
        dragging_ = true;
        drag_offset_ = event->globalPosition().toPoint() - frameGeometry().topLeft();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void FloatingWindow::mouseMoveEvent(QMouseEvent* event) {
    if (dragging_ && !config_.lock_position && (event->buttons() & Qt::LeftButton)) {
        const QPoint target = SnapPosition(event->globalPosition().toPoint() - drag_offset_);
        move(target);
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

#pragma once

#include "core/lang_loader.h"
#include "core/skin_loader.h"
#include "telemetry/hwmon_monitor.h"
#include "telemetry/net_monitor.h"
#include "telemetry/sys_monitor.h"

#include <QPixmap>
#include <QPoint>
#include <QString>
#include <QWidget>

namespace tm_linux {

struct MonitorSnapshot {
    NetSpeedSample net;
    SystemSample sys;
    HardwareSample hw;
    uint64_t today_total_kib = 0;
};

class FloatingWindow : public QWidget {
    Q_OBJECT

public:
    explicit FloatingWindow(QWidget* parent = nullptr);

    void SetSkin(const SkinData& skin);
    void SetLanguage(const LanguagePack& lang);
    void SetShowMoreInfo(bool show_more);
    bool ShowMoreInfo() const { return show_more_info_; }

    void UpdateSnapshot(const MonitorSnapshot& snapshot);

    static QString FormatSpeed(double bytes_per_sec);
    static QString FormatTrafficKib(uint64_t kib);

signals:
    void contextMenuRequested(const QPoint& global_pos);
    void showMoreInfoToggled(bool show_more);
    void positionChanged(const QPoint& pos);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;

private:
    void RefreshGeometry();
    QString LabelForItem(DisplayItem item) const;
    QString ValueForItem(DisplayItem item) const;

    SkinData skin_;
    LanguagePack lang_;
    MonitorSnapshot snapshot_;
    bool show_more_info_ = true;

    QPixmap bg_s_;
    QPixmap bg_l_;

    bool dragging_ = false;
    QPoint drag_offset_;
};

}  // namespace tm_linux

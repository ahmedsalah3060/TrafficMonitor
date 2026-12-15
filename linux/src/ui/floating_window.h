#pragma once

#include "core/app_config.h"
#include "core/lang_loader.h"
#include "core/skin_loader.h"
#include "telemetry/hwmon_monitor.h"
#include "telemetry/net_monitor.h"
#include "telemetry/process_net_monitor.h"
#include "telemetry/sys_monitor.h"

#include <QPixmap>
#include <QPoint>
#include <QString>
#include <QWidget>

#include <string>
#include <vector>

namespace tm_linux {

struct PluginItemSnapshot {
    std::string plugin_id;
    std::string item_id;
    std::string label;
    std::string value;
};

struct MonitorSnapshot {
    NetSpeedSample net;
    ProcessTrafficSnapshot process_net;
    SystemSample sys;
    HardwareSample hw;
    uint64_t today_total_kib = 0;
    std::vector<PluginItemSnapshot> plugin_items;
};

class FloatingWindow : public QWidget {
    Q_OBJECT

public:
    explicit FloatingWindow(QWidget* parent = nullptr);

    void SetSkin(const SkinData& skin);
    void SetLanguage(const LanguagePack& lang);
    void ApplyConfig(const AppConfig& config);
    void SetShowMoreInfo(bool show_more);
    bool ShowMoreInfo() const { return show_more_info_; }

    void UpdateSnapshot(const MonitorSnapshot& snapshot);

    static QString FormatSpeed(double bytes_per_sec,
                               SpeedUnitMode mode = SpeedUnitMode::AutoBytes,
                               bool short_unit = false,
                               bool hide_unit = false,
                               bool separate_space = true);
    static QString FormatTrafficKib(uint64_t kib);
    static QString FormatMemory(const MemorySnapshot& mem,
                                MemoryDisplayMode mode,
                                bool hide_percent);
    static QString BuildMonitorTooltip(const MonitorSnapshot& snapshot,
                                       const AppConfig& config,
                                       const LanguagePack& lang);

signals:
    void contextMenuRequested(const QPoint& global_pos);
    void showMoreInfoToggled(bool show_more);
    void doubleClicked();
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
    QPoint SnapPosition(const QPoint& pos) const;
    QString LabelForItem(DisplayItem item) const;
    QString ValueForItem(DisplayItem item) const;

    SkinData skin_;
    LanguagePack lang_;
    AppConfig config_;
    MonitorSnapshot snapshot_;
    bool show_more_info_ = true;

    QPixmap bg_s_;
    QPixmap bg_l_;

    bool dragging_ = false;
    QPoint drag_offset_;
};

}  // namespace tm_linux

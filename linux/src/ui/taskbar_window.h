#pragma once

#include "core/app_config.h"
#include "core/lang_loader.h"
#include "ui/floating_window.h"

#include <QPoint>
#include <QWidget>

#include <deque>
#include <map>
#include <string>
#include <vector>

namespace tm_linux {

struct TaskbarCell {
    std::string key;
    QString label;
    QString value;
    double graph_ratio = -1.0;  // [0..1], or <0 if no graph
    bool is_net_speed = false;
    DisplayItem display_item = DisplayItem::Up;
    bool has_display_item = false;
};

class TaskbarWindow : public QWidget {
    Q_OBJECT

public:
    explicit TaskbarWindow(QWidget* parent = nullptr);

    void ApplyConfig(const AppConfig& config);
    void SetLanguage(const LanguagePack& lang);
    void UpdateSnapshot(const MonitorSnapshot& snapshot);

    static QString BuildPanelMarkup(const MonitorSnapshot& snapshot,
                                    const AppConfig& config,
                                    const LanguagePack& lang);

signals:
    void xOffsetChanged(int x_offset);
    void contextMenuRequested(const QPoint& global_pos);
    void doubleClicked();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;

private:
    std::vector<TaskbarCell> BuildCells() const;
    void RecordGraphHistory(const std::vector<TaskbarCell>& cells);
    void Reposition();

    AppConfig config_;
    LanguagePack lang_;
    MonitorSnapshot snapshot_;
    std::map<std::string, std::deque<double>> graph_history_;
    bool dragging_ = false;
    int drag_start_global_x_ = 0;
    int drag_start_offset_x_ = 0;
};

}  // namespace tm_linux

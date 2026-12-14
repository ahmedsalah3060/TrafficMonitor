#pragma once

#include "core/app_config.h"
#include "ui/floating_window.h"

#include <QPoint>
#include <QWidget>

namespace tm_linux {

class TaskbarWindow : public QWidget {
    Q_OBJECT

public:
    explicit TaskbarWindow(QWidget* parent = nullptr);

    void ApplyConfig(const AppConfig& config);
    void UpdateSnapshot(const MonitorSnapshot& snapshot);

signals:
    void xOffsetChanged(int x_offset);
    void contextMenuRequested(const QPoint& global_pos);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;

private:
    QString BuildBarText() const;
    void Reposition();

    AppConfig config_;
    MonitorSnapshot snapshot_;
    bool dragging_ = false;
    int drag_start_global_x_ = 0;
    int drag_start_offset_x_ = 0;
};

}  // namespace tm_linux

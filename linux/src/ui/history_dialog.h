#pragma once

#include "core/history_store.h"

#include <QComboBox>
#include <QDialog>
#include <QTableWidget>
#include <QWidget>

#include <string>
#include <vector>

namespace tm_linux {

struct TrafficBarBucket {
    std::string label;
    uint64_t up_kib = 0;
    uint64_t down_kib = 0;
    uint64_t TotalKib() const { return up_kib + down_kib; }
};

class TrafficChartWidget : public QWidget {
    Q_OBJECT

public:
    explicit TrafficChartWidget(QWidget* parent = nullptr);

    void SetBuckets(std::vector<TrafficBarBucket> buckets);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;

private:
    std::vector<TrafficBarBucket> buckets_;
    std::vector<QRect> bar_rects_;
};

class HistoryDialog : public QDialog {
    Q_OBJECT

public:
    explicit HistoryDialog(HistoryStore& store, QWidget* parent = nullptr);

signals:
    void historyCleared();

private slots:
    void RebuildViews();
    void ExportCsv();
    void ClearHistory();

private:
    std::vector<TrafficBarBucket> AggregateBuckets(int mode) const;

    HistoryStore& store_;
    QComboBox* range_combo_ = nullptr;
    TrafficChartWidget* chart_ = nullptr;
    QTableWidget* table_ = nullptr;
};

}  // namespace tm_linux

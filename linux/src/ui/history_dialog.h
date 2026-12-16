#pragma once

#include "core/app_history_store.h"
#include "core/history_store.h"
#include "core/lang_loader.h"

#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QSpinBox>
#include <QTabWidget>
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
    void SetLogScale(bool log_scale);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;

private:
    std::vector<TrafficBarBucket> buckets_;
    std::vector<QRect> bar_rects_;
    bool log_scale_ = false;
};

class HistoryCalendarWidget : public QWidget {
    Q_OBJECT

public:
    explicit HistoryCalendarWidget(QWidget* parent = nullptr);

    void SetMonthData(int year, int month, const HistoryStore& store, const LanguagePack& lang);

signals:
    void dayClicked(int year, int month, int day);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    int year_ = 2026;
    int month_ = 1;
    std::vector<uint64_t> day_totals_kib_;  // 1..31
    std::vector<QRect> day_rects_;          // 1..31
    uint64_t max_day_kib_ = 1;
    LanguagePack lang_;
};

class HistoryDialog : public QDialog {
    Q_OBJECT

public:
    explicit HistoryDialog(HistoryStore& store,
                           AppHistoryStore& app_store,
                           const LanguagePack& lang = {},
                           int initial_tab = 0,
                           QWidget* parent = nullptr);

    void SelectDate(int year, int month, int day);

signals:
    void historyCleared();
    void openLiveAppMonitorRequested();

private slots:
    void RebuildViews();
    void RebuildCalendar();
    void OnDayRowSelectionChanged();
    void ExportCsv();
    void ExportDetailedCsv();
    void ClearHistory();

private:
    std::vector<TrafficBarBucket> AggregateBuckets(int mode) const;
    void PopulateAppBreakdown(int year, int month, int day);

    HistoryStore& store_;
    AppHistoryStore& app_store_;
    LanguagePack lang_;
    QTabWidget* tabs_ = nullptr;
    QComboBox* range_combo_ = nullptr;
    QComboBox* scale_combo_ = nullptr;
    TrafficChartWidget* chart_ = nullptr;
    QTableWidget* table_ = nullptr;
    QLabel* day_detail_label_ = nullptr;
    QTableWidget* app_table_ = nullptr;
    QSpinBox* cal_year_spin_ = nullptr;
    QComboBox* cal_month_combo_ = nullptr;
    QLabel* cal_total_label_ = nullptr;
    HistoryCalendarWidget* calendar_ = nullptr;
};

}  // namespace tm_linux

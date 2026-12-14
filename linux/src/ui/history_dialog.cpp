#include "ui/history_dialog.h"

#include "ui/floating_window.h"

#include <QDate>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QTabWidget>
#include <QToolTip>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>

namespace tm_linux {

TrafficChartWidget::TrafficChartWidget(QWidget* parent) : QWidget(parent) {
    setMinimumHeight(240);
    setMouseTracking(true);
}

void TrafficChartWidget::SetBuckets(std::vector<TrafficBarBucket> buckets) {
    buckets_ = std::move(buckets);
    bar_rects_.clear();
    update();
}

void TrafficChartWidget::SetLogScale(bool log_scale) {
    log_scale_ = log_scale;
    update();
}

void TrafficChartWidget::paintEvent(QPaintEvent* /*event*/) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), QColor(24, 28, 36));

    const int left = 64;
    const int right = 18;
    const int top = 24;
    const int bottom = 46;
    const QRect plot(left, top, std::max(10, width() - left - right),
                     std::max(10, height() - top - bottom));

    p.setPen(QColor(80, 90, 110));
    p.drawRect(plot);

    if (buckets_.empty()) {
        p.setPen(QColor(180, 190, 205));
        p.drawText(plot, Qt::AlignCenter, QStringLiteral("No historical traffic recorded yet."));
        return;
    }

    uint64_t max_kib = 1;
    for (const auto& b : buckets_) {
        max_kib = std::max(max_kib, b.TotalKib());
    }

    auto scale_ratio = [&](uint64_t val) -> double {
        if (val == 0) {
            return 0.0;
        }
        if (log_scale_) {
            const double denom = std::log10(static_cast<double>(max_kib) + 1.0);
            if (denom <= 0.0) {
                return 0.0;
            }
            return std::clamp(std::log10(static_cast<double>(val) + 1.0) / denom, 0.0, 1.0);
        }
        return std::clamp(static_cast<double>(val) / static_cast<double>(max_kib), 0.0, 1.0);
    };

    // Horizontal grid lines + Y-axis labels
    p.setPen(QColor(55, 65, 80));
    for (int i = 0; i <= 4; ++i) {
        const int y = plot.bottom() - (plot.height() * i) / 4;
        p.drawLine(plot.left(), y, plot.right(), y);
        uint64_t val = 0;
        if (log_scale_ && i > 0) {
            const double exp_v =
                (std::log10(static_cast<double>(max_kib) + 1.0) * static_cast<double>(i)) / 4.0;
            val = static_cast<uint64_t>(std::max(0.0, std::pow(10.0, exp_v) - 1.0));
        } else {
            val = (max_kib * static_cast<uint64_t>(i)) / 4;
        }
        p.setPen(QColor(180, 190, 205));
        p.drawText(QRect(4, y - 8, left - 10, 16), Qt::AlignRight | Qt::AlignVCenter,
                   FloatingWindow::FormatTrafficKib(val));
        p.setPen(QColor(55, 65, 80));
    }

    bar_rects_.resize(buckets_.size());
    const int n = static_cast<int>(buckets_.size());
    const double slot_w = static_cast<double>(plot.width()) / static_cast<double>(n);
    const int bar_w = std::max(4, static_cast<int>(slot_w * 0.65));

    for (int i = 0; i < n; ++i) {
        const auto& b = buckets_[static_cast<std::size_t>(i)];
        const int cx = plot.left() + static_cast<int>((i + 0.5) * slot_w);
        const int x = cx - bar_w / 2;

        const double total_frac = scale_ratio(b.TotalKib());
        const int total_h = (b.TotalKib() > 0) ? std::max(2, static_cast<int>(total_frac * plot.height())) : 0;
        const double down_share = (b.TotalKib() > 0)
                                      ? (static_cast<double>(b.down_kib) / static_cast<double>(b.TotalKib()))
                                      : 0.0;
        const int down_h = static_cast<int>(total_h * down_share);
        const int up_h = std::max(0, total_h - down_h);

        const QRect down_rect(x, plot.bottom() - down_h, bar_w, down_h);
        const QRect up_rect(x, plot.bottom() - total_h, bar_w, up_h);
        const QRect full_rect(x, plot.bottom() - total_h, bar_w, std::max(4, total_h));
        bar_rects_[static_cast<std::size_t>(i)] = full_rect;

        if (down_h > 0) {
            p.fillRect(down_rect, QColor(56, 189, 248));
        }
        if (up_h > 0) {
            p.fillRect(up_rect, QColor(251, 146, 60));
        }

        const int label_step = std::max(1, n / 8);
        if (i % label_step == 0 || i == n - 1) {
            p.setPen(QColor(180, 190, 205));
            p.drawText(QRect(cx - 28, plot.bottom() + 4, 56, 20), Qt::AlignCenter,
                       QString::fromStdString(b.label));
        }
    }

    p.fillRect(plot.right() - 165, 6, 10, 10, QColor(56, 189, 248));
    p.setPen(QColor(220, 230, 245));
    p.drawText(plot.right() - 150, 15, QStringLiteral("Download"));
    p.fillRect(plot.right() - 75, 6, 10, 10, QColor(251, 146, 60));
    p.drawText(plot.right() - 60, 15, QStringLiteral("Upload"));
}

void TrafficChartWidget::mouseMoveEvent(QMouseEvent* event) {
    const QPoint pos = event->position().toPoint();
    for (std::size_t i = 0; i < bar_rects_.size() && i < buckets_.size(); ++i) {
        if (bar_rects_[i].adjusted(-2, -4, 2, 4).contains(pos)) {
            const auto& b = buckets_[i];
            const QString tip = QString("%1\nUpload: %2\nDownload: %3\nTotal: %4")
                                    .arg(QString::fromStdString(b.label))
                                    .arg(FloatingWindow::FormatTrafficKib(b.up_kib))
                                    .arg(FloatingWindow::FormatTrafficKib(b.down_kib))
                                    .arg(FloatingWindow::FormatTrafficKib(b.TotalKib()));
            QToolTip::showText(event->globalPosition().toPoint(), tip, this);
            return;
        }
    }
    QToolTip::hideText();
}

HistoryCalendarWidget::HistoryCalendarWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(460, 270);
}

void HistoryCalendarWidget::SetMonthData(int year,
                                         int month,
                                         const HistoryStore& store,
                                         const LanguagePack& lang) {
    year_ = year;
    month_ = month;
    lang_ = lang;
    day_totals_kib_.assign(32, 0);
    max_day_kib_ = 1;

    for (const auto& rec : store.Records()) {
        if (rec.year == year && rec.month == month && rec.day >= 1 && rec.day <= 31) {
            day_totals_kib_[static_cast<std::size_t>(rec.day)] = rec.TotalKib();
            max_day_kib_ = std::max(max_day_kib_, rec.TotalKib());
        }
    }
    update();
}

void HistoryCalendarWidget::paintEvent(QPaintEvent* /*event*/) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), QColor(28, 32, 42));

    const int header_h = 26;
    const int cols = 7;
    const int rows = 6;
    const int cell_w = std::max(20, (width() - 2) / cols);
    const int cell_h = std::max(20, (height() - header_h - 2) / rows);

    const QString weekdays[7] = {
        QString::fromStdString(lang_.GetClean("IDS_SUNDAY", "Sun")),
        QString::fromStdString(lang_.GetClean("IDS_MONDAY", "Mon")),
        QString::fromStdString(lang_.GetClean("IDS_TUESDAY", "Tue")),
        QString::fromStdString(lang_.GetClean("IDS_WEDNESDAY", "Wed")),
        QString::fromStdString(lang_.GetClean("IDS_THURSDAY", "Thu")),
        QString::fromStdString(lang_.GetClean("IDS_FRIDAY", "Fri")),
        QString::fromStdString(lang_.GetClean("IDS_SATURDAY", "Sat")),
    };

    p.setPen(QColor(185, 195, 210));
    for (int c = 0; c < cols; ++c) {
        p.drawText(QRect(c * cell_w, 0, cell_w, header_h), Qt::AlignCenter, weekdays[c]);
    }

    const QDate first(year_, month_, 1);
    if (!first.isValid()) {
        return;
    }
    const int first_col = first.dayOfWeek() % 7;  // Qt: Mon=1..Sun=7 -> Sun=0..Sat=6
    const int days_in_month = first.daysInMonth();
    const QDate today = QDate::currentDate();

    QFont small_font = p.font();
    small_font.setPointSize(std::max(7, small_font.pointSize() - 1));

    for (int d = 1; d <= days_in_month; ++d) {
        const int idx = first_col + (d - 1);
        const int r = idx / 7;
        const int c = idx % 7;
        const QRect cell(c * cell_w + 1, header_h + r * cell_h + 1, cell_w - 2, cell_h - 2);

        const bool is_today = (year_ == today.year() && month_ == today.month() && d == today.day());
        p.fillRect(cell, is_today ? QColor(42, 62, 92) : QColor(36, 42, 54));

        const uint64_t kib = day_totals_kib_[static_cast<std::size_t>(d)];
        if (kib > 0) {
            const double frac = std::clamp(static_cast<double>(kib) / static_cast<double>(max_day_kib_),
                                           0.05, 1.0);
            const int bar_h = std::max(3, static_cast<int>(frac * (cell.height() / 3)));
            p.fillRect(QRect(cell.left() + 2, cell.bottom() - bar_h - 1, cell.width() - 4, bar_h),
                       QColor(56, 189, 248, 170));
        }

        p.setPen(is_today ? QColor(96, 185, 255) : QColor(70, 80, 98));
        p.drawRect(cell);

        p.setFont(p.font());
        p.setPen(QColor(235, 240, 248));
        p.drawText(cell.adjusted(4, 2, -4, -2), Qt::AlignLeft | Qt::AlignTop, QString::number(d));

        if (kib > 0) {
            p.save();
            p.setFont(small_font);
            p.setPen(QColor(180, 220, 250));
            p.drawText(cell.adjusted(2, 14, -2, -4), Qt::AlignCenter,
                       FloatingWindow::FormatTrafficKib(kib));
            p.restore();
        }
    }
}

HistoryDialog::HistoryDialog(HistoryStore& store, const LanguagePack& lang, QWidget* parent)
    : QDialog(parent), store_(store), lang_(lang) {
    setWindowTitle(
        QString::fromStdString(lang_.GetClean("TXT_TITLE_HISTORY_TRAFFIC",
                                              "Historical Traffic Statistics")));
    resize(680, 470);

    auto* vbox = new QVBoxLayout(this);
    auto* tabs = new QTabWidget(this);

    // Tab 1: Graph + List View
    auto* graph_tab = new QWidget(this);
    auto* gbox = new QVBoxLayout(graph_tab);
    auto* grow = new QHBoxLayout();
    grow->addWidget(
        new QLabel(QString::fromStdString(lang_.GetClean("TXT_VIEW_TYPE", "View type:")),
                   graph_tab));
    range_combo_ = new QComboBox(graph_tab);
    range_combo_->addItem(
        QString::fromStdString(lang_.GetClean("IDS_DAY_VIEW", "Day view")) + " (30d)", 0);
    range_combo_->addItem(
        QString::fromStdString(lang_.GetClean("IDS_WEEK_VIEW", "Weekly view")) + " (12w)", 1);
    range_combo_->addItem(
        QString::fromStdString(lang_.GetClean("IDS_MONTH_VIEW", "Month view")) + " (12m)", 2);
    range_combo_->addItem(
        QString::fromStdString(lang_.GetClean("IDS_QUARTER_VIEW", "Quarter view")), 3);
    range_combo_->addItem(
        QString::fromStdString(lang_.GetClean("IDS_YEAR_VIEW", "Year view")), 4);
    grow->addWidget(range_combo_);

    grow->addSpacing(12);
    grow->addWidget(new QLabel(
        QString::fromStdString(lang_.GetClean("TXT_FIGURE_VIEW_SCALE", "Scale:")), graph_tab));
    scale_combo_ = new QComboBox(graph_tab);
    scale_combo_->addItem(
        QString::fromStdString(lang_.GetClean("IDS_LINEAR_SCALE", "Linear scale")), 0);
    scale_combo_->addItem(
        QString::fromStdString(lang_.GetClean("IDS_LOG_SCALE", "Logarithmic scale")), 1);
    grow->addWidget(scale_combo_);
    grow->addStretch();
    gbox->addLayout(grow);

    chart_ = new TrafficChartWidget(graph_tab);
    gbox->addWidget(chart_, 1);
    tabs->addTab(graph_tab, QString::fromStdString(lang_.GetClean("IDS_FIGURE", "Figure")));

    // Tab 2: Calendar View (Windows CHistoryTrafficCalendarDlg parity)
    auto* cal_tab = new QWidget(this);
    auto* cbox = new QVBoxLayout(cal_tab);
    auto* crow = new QHBoxLayout();
    const QDate today = QDate::currentDate();
    crow->addWidget(new QLabel(QString::fromStdString(lang_.GetClean("TXT_YEAR", "Year:")),
                               cal_tab));
    cal_year_spin_ = new QSpinBox(cal_tab);
    cal_year_spin_->setRange(2000, 2100);
    cal_year_spin_->setValue(today.year());
    crow->addWidget(cal_year_spin_);

    crow->addWidget(new QLabel(QString::fromStdString(lang_.GetClean("TXT_MONTH", "Month:")),
                               cal_tab));
    cal_month_combo_ = new QComboBox(cal_tab);
    for (int m = 1; m <= 12; ++m) {
        cal_month_combo_->addItem(QString::number(m), m);
    }
    cal_month_combo_->setCurrentIndex(today.month() - 1);
    crow->addWidget(cal_month_combo_);

    auto* today_btn = new QPushButton(
        QString::fromStdString(lang_.GetClean("TXT_GO_TO_TODAY", "Go to today")), cal_tab);
    connect(today_btn, &QPushButton::clicked, this, [this]() {
        const QDate now = QDate::currentDate();
        cal_year_spin_->setValue(now.year());
        cal_month_combo_->setCurrentIndex(now.month() - 1);
        RebuildCalendar();
    });
    crow->addWidget(today_btn);
    crow->addStretch();
    cal_total_label_ = new QLabel(cal_tab);
    crow->addWidget(cal_total_label_);
    cbox->addLayout(crow);

    calendar_ = new HistoryCalendarWidget(cal_tab);
    cbox->addWidget(calendar_, 1);
    tabs->addTab(cal_tab,
                 QString::fromStdString(lang_.GetClean("IDS_CALENDAR_VIEW", "Calendar View")));

    // Tab 3: List View
    auto* table_tab = new QWidget(this);
    auto* tbox = new QVBoxLayout(table_tab);
    table_ = new QTableWidget(table_tab);
    table_->setColumnCount(4);
    table_->setHorizontalHeaderLabels({
        QString::fromStdString(lang_.GetClean("IDS_DATE", "Date")),
        QString::fromStdString(lang_.GetClean("IDS_UPLOAD", "Upload")),
        QString::fromStdString(lang_.GetClean("IDS_DOWNLOAD", "Download")),
        QString::fromStdString(lang_.GetClean("IDS_TRAFFIC_USED", "Total traffic")),
    });
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->verticalHeader()->setVisible(false);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbox->addWidget(table_);
    tabs->addTab(table_tab, QString::fromStdString(lang_.GetClean("IDS_LIST_VIEW", "List View")));

    vbox->addWidget(tabs, 1);

    auto* bottom_row = new QHBoxLayout();
    auto* export_btn = new QPushButton(QStringLiteral("Export CSV..."), this);
    auto* clear_btn = new QPushButton(QStringLiteral("Clear History..."), this);
    connect(export_btn, &QPushButton::clicked, this, &HistoryDialog::ExportCsv);
    connect(clear_btn, &QPushButton::clicked, this, &HistoryDialog::ClearHistory);
    bottom_row->addWidget(export_btn);
    bottom_row->addWidget(clear_btn);
    bottom_row->addStretch();

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::accept);
    bottom_row->addWidget(buttons);
    vbox->addLayout(bottom_row);

    connect(range_combo_, &QComboBox::currentIndexChanged, this, &HistoryDialog::RebuildViews);
    connect(scale_combo_, &QComboBox::currentIndexChanged, this, [this](int idx) {
        chart_->SetLogScale(idx == 1);
    });
    connect(cal_year_spin_, qOverload<int>(&QSpinBox::valueChanged), this,
            &HistoryDialog::RebuildCalendar);
    connect(cal_month_combo_, &QComboBox::currentIndexChanged, this,
            &HistoryDialog::RebuildCalendar);

    RebuildViews();
    RebuildCalendar();
}

std::vector<TrafficBarBucket> HistoryDialog::AggregateBuckets(int mode) const {
    const auto& records = store_.Records();
    if (records.empty()) {
        return {};
    }

    if (mode == 0) {
        const std::size_t count = std::min<std::size_t>(records.size(), 30);
        std::vector<TrafficBarBucket> out;
        out.reserve(count);
        for (std::size_t i = count; i > 0; --i) {
            const auto& r = records[i - 1];
            TrafficBarBucket b;
            b.label = QString("%1-%2")
                          .arg(r.month, 2, 10, QLatin1Char('0'))
                          .arg(r.day, 2, 10, QLatin1Char('0'))
                          .toStdString();
            b.up_kib = r.up_kib;
            b.down_kib = r.down_kib;
            out.push_back(std::move(b));
        }
        return out;
    }

    std::map<std::string, TrafficBarBucket> grouped;
    for (const auto& r : records) {
        std::string key;
        if (mode == 1) {
            const QDate d(r.year, r.month, r.day);
            int week_year = r.year;
            const int week = d.isValid() ? d.weekNumber(&week_year) : 1;
            key = QString("%1-W%2").arg(week_year).arg(week, 2, 10, QLatin1Char('0')).toStdString();
        } else if (mode == 2) {
            key = QString("%1-%2").arg(r.year).arg(r.month, 2, 10, QLatin1Char('0')).toStdString();
        } else if (mode == 3) {
            const int q = ((r.month - 1) / 3) + 1;
            key = QString("%1-Q%2").arg(r.year).arg(q).toStdString();
        } else {
            key = QString::number(r.year).toStdString();
        }
        auto& bucket = grouped[key];
        bucket.label = key;
        bucket.up_kib += r.up_kib;
        bucket.down_kib += r.down_kib;
    }

    std::vector<TrafficBarBucket> all;
    all.reserve(grouped.size());
    for (auto& [_, b] : grouped) {
        all.push_back(std::move(b));
    }
    if (all.size() > 12) {
        all.erase(all.begin(), all.end() - 12);
    }
    return all;
}

void HistoryDialog::RebuildViews() {
    const int mode = range_combo_->currentData().toInt();
    chart_->SetBuckets(AggregateBuckets(mode));

    const auto& records = store_.Records();
    table_->setRowCount(static_cast<int>(records.size()));
    for (int i = 0; i < static_cast<int>(records.size()); ++i) {
        const auto& r = records[static_cast<std::size_t>(i)];
        const QString date_str = QString("%1-%2-%3")
                                     .arg(r.year, 4, 10, QLatin1Char('0'))
                                     .arg(r.month, 2, 10, QLatin1Char('0'))
                                     .arg(r.day, 2, 10, QLatin1Char('0'));
        table_->setItem(i, 0, new QTableWidgetItem(date_str));
        table_->setItem(i, 1, new QTableWidgetItem(FloatingWindow::FormatTrafficKib(r.up_kib)));
        table_->setItem(i, 2, new QTableWidgetItem(FloatingWindow::FormatTrafficKib(r.down_kib)));
        table_->setItem(i, 3,
                        new QTableWidgetItem(FloatingWindow::FormatTrafficKib(r.TotalKib())));
    }
    table_->resizeColumnsToContents();
}

void HistoryDialog::RebuildCalendar() {
    const int year = cal_year_spin_->value();
    const int month = cal_month_combo_->currentData().toInt();
    calendar_->SetMonthData(year, month, store_, lang_);

    uint64_t month_total = 0;
    for (const auto& rec : store_.Records()) {
        if (rec.year == year && rec.month == month) {
            month_total += rec.TotalKib();
        }
    }
    const QString prefix = QString::fromStdString(
        lang_.GetClean("IDS_CURRENT_MONTH_TOTAL_TRAFFIC", "Current month total traffic:"));
    cal_total_label_->setText(prefix + " " + FloatingWindow::FormatTrafficKib(month_total));
}

void HistoryDialog::ExportCsv() {
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Export Historical Traffic"),
        QStringLiteral("traffic_history.csv"), QStringLiteral("CSV Files (*.csv)"));
    if (path.isEmpty()) {
        return;
    }
    std::ofstream ofs(path.toStdString(), std::ios::trunc);
    if (!ofs.is_open()) {
        QMessageBox::warning(this, QStringLiteral("Export Failed"),
                             QStringLiteral("Could not open the selected file for writing."));
        return;
    }
    ofs << "Date,Upload_KiB,Download_KiB,Total_KiB\n";
    for (const auto& r : store_.Records()) {
        ofs << r.year << '-' << (r.month < 10 ? "0" : "") << r.month << '-'
            << (r.day < 10 ? "0" : "") << r.day << ',' << r.up_kib << ',' << r.down_kib << ','
            << r.TotalKib() << '\n';
    }
}

void HistoryDialog::ClearHistory() {
    const auto ans = QMessageBox::question(
        this, QStringLiteral("Clear Historical Traffic"),
        QStringLiteral("Delete all recorded historical traffic data? This cannot be undone."),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ans == QMessageBox::Yes) {
        store_.Clear();
        RebuildViews();
        RebuildCalendar();
        emit historyCleared();
    }
}

}  // namespace tm_linux

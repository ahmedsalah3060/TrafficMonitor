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

    // Horizontal grid lines + Y-axis labels
    p.setPen(QColor(55, 65, 80));
    for (int i = 0; i <= 4; ++i) {
        const int y = plot.bottom() - (plot.height() * i) / 4;
        p.drawLine(plot.left(), y, plot.right(), y);
        const uint64_t val = (max_kib * static_cast<uint64_t>(i)) / 4;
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

        const double total_frac = static_cast<double>(b.TotalKib()) / static_cast<double>(max_kib);
        const double down_frac = static_cast<double>(b.down_kib) / static_cast<double>(max_kib);
        const int total_h = std::max(1, static_cast<int>(total_frac * plot.height()));
        const int down_h = static_cast<int>(down_frac * plot.height());
        const int up_h = std::max(0, total_h - down_h);

        const QRect down_rect(x, plot.bottom() - down_h, bar_w, down_h);
        const QRect up_rect(x, plot.bottom() - total_h, bar_w, up_h);
        const QRect full_rect(x, plot.bottom() - total_h, bar_w, total_h);
        bar_rects_[static_cast<std::size_t>(i)] = full_rect;

        if (down_h > 0) {
            p.fillRect(down_rect, QColor(56, 189, 248));  // Download: cyan-blue
        }
        if (up_h > 0) {
            p.fillRect(up_rect, QColor(251, 146, 60));  // Upload: orange
        }

        const int label_step = std::max(1, n / 8);
        if (i % label_step == 0 || i == n - 1) {
            p.setPen(QColor(180, 190, 205));
            p.drawText(QRect(cx - 28, plot.bottom() + 4, 56, 20), Qt::AlignCenter,
                       QString::fromStdString(b.label));
        }
    }

    // Legend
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

HistoryDialog::HistoryDialog(HistoryStore& store, QWidget* parent)
    : QDialog(parent), store_(store) {
    setWindowTitle(QStringLiteral("Historical Traffic"));
    resize(640, 440);

    auto* vbox = new QVBoxLayout(this);
    auto* tabs = new QTabWidget(this);

    // Tab 1: Graph
    auto* graph_tab = new QWidget(this);
    auto* gbox = new QVBoxLayout(graph_tab);
    auto* grow = new QHBoxLayout();
    grow->addWidget(new QLabel(QStringLiteral("Aggregation:"), graph_tab));
    range_combo_ = new QComboBox(graph_tab);
    range_combo_->addItem(QStringLiteral("Daily (Last 30 Days)"), 0);
    range_combo_->addItem(QStringLiteral("Weekly (Last 12 Weeks)"), 1);
    range_combo_->addItem(QStringLiteral("Monthly (Last 12 Months)"), 2);
    connect(range_combo_, &QComboBox::currentIndexChanged, this, &HistoryDialog::RebuildViews);
    grow->addWidget(range_combo_);
    grow->addStretch();
    gbox->addLayout(grow);

    chart_ = new TrafficChartWidget(graph_tab);
    gbox->addWidget(chart_, 1);
    tabs->addTab(graph_tab, QStringLiteral("Graph"));

    // Tab 2: Table
    auto* table_tab = new QWidget(this);
    auto* tbox = new QVBoxLayout(table_tab);
    table_ = new QTableWidget(table_tab);
    table_->setColumnCount(4);
    table_->setHorizontalHeaderLabels(
        {QStringLiteral("Date"), QStringLiteral("Upload"), QStringLiteral("Download"),
         QStringLiteral("Total")});
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tbox->addWidget(table_);
    tabs->addTab(table_tab, QStringLiteral("Table"));

    vbox->addWidget(tabs, 1);

    auto* btn_row = new QHBoxLayout();
    auto* export_btn = new QPushButton(QStringLiteral("Export CSV..."), this);
    connect(export_btn, &QPushButton::clicked, this, &HistoryDialog::ExportCsv);
    auto* clear_btn = new QPushButton(QStringLiteral("Clear History..."), this);
    connect(clear_btn, &QPushButton::clicked, this, &HistoryDialog::ClearHistory);
    btn_row->addWidget(export_btn);
    btn_row->addWidget(clear_btn);
    btn_row->addStretch();

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::accept);
    btn_row->addWidget(buttons);
    vbox->addLayout(btn_row);

    RebuildViews();
}

std::vector<TrafficBarBucket> HistoryDialog::AggregateBuckets(int mode) const {
    std::map<std::string, TrafficBarBucket> map;
    for (const auto& rec : store_.Records()) {
        std::string key;
        if (mode == 0) {
            key = QString("%1-%2")
                      .arg(rec.month, 2, 10, QChar('0'))
                      .arg(rec.day, 2, 10, QChar('0'))
                      .toStdString();
            const std::string sort_key = QString("%1-%2-%3")
                                             .arg(rec.year, 4, 10, QChar('0'))
                                             .arg(rec.month, 2, 10, QChar('0'))
                                             .arg(rec.day, 2, 10, QChar('0'))
                                             .toStdString();
            auto& b = map[sort_key];
            b.label = key;
            b.up_kib += rec.up_kib;
            b.down_kib += rec.down_kib;
        } else if (mode == 1) {
            const QDate d(rec.year, rec.month, rec.day);
            int week_year = rec.year;
            const int week = d.isValid() ? d.weekNumber(&week_year) : 1;
            const std::string sort_key =
                QString("%1-W%2").arg(week_year, 4, 10, QChar('0')).arg(week, 2, 10, QChar('0')).toStdString();
            auto& b = map[sort_key];
            b.label = QString("W%1").arg(week, 2, 10, QChar('0')).toStdString();
            b.up_kib += rec.up_kib;
            b.down_kib += rec.down_kib;
        } else {
            const std::string sort_key = QString("%1-%2")
                                             .arg(rec.year, 4, 10, QChar('0'))
                                             .arg(rec.month, 2, 10, QChar('0'))
                                             .toStdString();
            auto& b = map[sort_key];
            b.label = sort_key;
            b.up_kib += rec.up_kib;
            b.down_kib += rec.down_kib;
        }
    }

    std::vector<TrafficBarBucket> out;
    out.reserve(map.size());
    for (const auto& [k, v] : map) {
        out.push_back(v);
    }

    const std::size_t max_count = (mode == 0) ? 30 : 12;
    if (out.size() > max_count) {
        out.erase(out.begin(), out.begin() + static_cast<std::ptrdiff_t>(out.size() - max_count));
    }
    return out;
}

void HistoryDialog::RebuildViews() {
    chart_->SetBuckets(AggregateBuckets(range_combo_->currentData().toInt()));

    const auto& records = store_.Records();
    table_->setRowCount(static_cast<int>(records.size()));
    for (int i = 0; i < static_cast<int>(records.size()); ++i) {
        const auto& rec = records[static_cast<std::size_t>(i)];
        const QString date_str = QString("%1-%2-%3")
                                     .arg(rec.year, 4, 10, QChar('0'))
                                     .arg(rec.month, 2, 10, QChar('0'))
                                     .arg(rec.day, 2, 10, QChar('0'));
        table_->setItem(i, 0, new QTableWidgetItem(date_str));
        table_->setItem(
            i, 1,
            new QTableWidgetItem(rec.mixed ? QStringLiteral("--")
                                           : FloatingWindow::FormatTrafficKib(rec.up_kib)));
        table_->setItem(i, 2,
                        new QTableWidgetItem(FloatingWindow::FormatTrafficKib(rec.down_kib)));
        table_->setItem(i, 3,
                        new QTableWidgetItem(FloatingWindow::FormatTrafficKib(rec.TotalKib())));
    }
}

void HistoryDialog::ExportCsv() {
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Export Historical Traffic"), QStringLiteral("traffic_history.csv"),
        QStringLiteral("CSV Files (*.csv)"));
    if (path.isEmpty()) {
        return;
    }

    std::ofstream ofs(path.toStdString(), std::ios::trunc);
    if (!ofs.is_open()) {
        QMessageBox::warning(this, QStringLiteral("Export Failed"),
                             QStringLiteral("Could not open target file for writing."));
        return;
    }

    ofs << "date,upload_kib,download_kib,total_kib\n";
    for (const auto& rec : store_.Records()) {
        ofs << rec.year << '-' << (rec.month < 10 ? "0" : "") << rec.month << '-'
            << (rec.day < 10 ? "0" : "") << rec.day << ',' << rec.up_kib << ',' << rec.down_kib
            << ',' << rec.TotalKib() << '\n';
    }
}

void HistoryDialog::ClearHistory() {
    const auto answer = QMessageBox::question(
        this, QStringLiteral("Clear Historical Traffic"),
        QStringLiteral("Are you sure you want to permanently clear all recorded traffic history?"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer == QMessageBox::Yes) {
        store_.Clear();
        emit historyCleared();
        RebuildViews();
    }
}

}  // namespace tm_linux

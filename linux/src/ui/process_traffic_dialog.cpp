#include "ui/process_traffic_dialog.h"

#include "ui/floating_window.h"

#include <QApplication>
#include <QClipboard>
#include <QDate>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMenu>
#include <QPushButton>
#include <QVBoxLayout>

#include <unordered_map>

namespace tm_linux {

namespace {

class NumericTableItem : public QTableWidgetItem {
public:
    NumericTableItem(const QString& text, double sort_value)
        : QTableWidgetItem(text) {
        setData(Qt::UserRole, sort_value);
        setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    }

    bool operator<(const QTableWidgetItem& other) const override {
        return data(Qt::UserRole).toDouble() < other.data(Qt::UserRole).toDouble();
    }
};

QString FormatBytesHuman(uint64_t bytes) {
    constexpr double kKiB = 1024.0;
    constexpr double kMiB = 1024.0 * 1024.0;
    constexpr double kGiB = 1024.0 * 1024.0 * 1024.0;

    const double v = static_cast<double>(bytes);
    if (v >= kGiB) {
        return QString::number(v / kGiB, 'f', 2) + QStringLiteral(" GB");
    }
    if (v >= kMiB) {
        return QString::number(v / kMiB, 'f', 2) + QStringLiteral(" MB");
    }
    if (v >= kKiB) {
        return QString::number(v / kKiB, 'f', 1) + QStringLiteral(" KB");
    }
    return QString::number(bytes) + QStringLiteral(" B");
}

QString FormatPidsTooltip(const std::vector<int>& pids) {
    if (pids.empty()) {
        return QStringLiteral("PIDs: (no active sockets)");
    }
    QStringList parts;
    for (int pid : pids) {
        parts << QString::number(pid);
    }
    return QStringLiteral("PIDs: ") + parts.join(QStringLiteral(", "));
}

}  // namespace

ProcessTrafficDialog::ProcessTrafficDialog(const AppConfig& config,
                                           const LanguagePack& lang,
                                           bool include_loopback,
                                           const AppHistoryStore* app_history,
                                           QWidget* parent)
    : QDialog(parent), config_(config), lang_(lang), app_history_(app_history) {
    setWindowTitle(QStringLiteral("App Network Usage Monitor"));
    resize(840, 500);

    auto* vbox = new QVBoxLayout(this);

    active_banner_ = new QLabel(QStringLiteral("Active now: --"), this);
    active_banner_->setStyleSheet(
        QStringLiteral("QLabel { font-weight: bold; padding: 8px; border-radius: 4px; "
                       "background: palette(alternate-base); }"));
    vbox->addWidget(active_banner_);

    auto* controls = new QHBoxLayout();
    filter_edit_ = new QLineEdit(this);
    filter_edit_->setPlaceholderText(QStringLiteral("Filter by app name..."));
    filter_edit_->setClearButtonEnabled(true);
    controls->addWidget(filter_edit_, 1);

    active_only_cb_ = new QCheckBox(QStringLiteral("Active now only"), this);
    controls->addWidget(active_only_cb_);

    loopback_cb_ = new QCheckBox(QStringLiteral("Include localhost"), this);
    loopback_cb_->setChecked(include_loopback);
    controls->addWidget(loopback_cb_);

    auto* reset_btn = new QPushButton(QStringLiteral("Reset Session"), this);
    controls->addWidget(reset_btn);

    auto* history_btn = new QPushButton(QStringLiteral("Daily History..."), this);
    controls->addWidget(history_btn);
    vbox->addLayout(controls);

    table_ = new QTableWidget(this);
    table_->setColumnCount(8);
    table_->setHorizontalHeaderLabels({
        QStringLiteral("Application"),
        QStringLiteral("Conns"),
        QStringLiteral("↓ Download"),
        QStringLiteral("↑ Upload"),
        QStringLiteral("Session ↓"),
        QStringLiteral("Session ↑"),
        QStringLiteral("Today Total"),
        QStringLiteral("Today %"),
    });
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    for (int col = 1; col < 8; ++col) {
        table_->horizontalHeader()->setSectionResizeMode(col, QHeaderView::ResizeToContents);
    }
    table_->verticalHeader()->setVisible(false);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setAlternatingRowColors(true);
    table_->setSortingEnabled(true);
    table_->sortByColumn(2, Qt::DescendingOrder);
    table_->setContextMenuPolicy(Qt::CustomContextMenu);

    connect(table_, &QTableWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        auto* item = table_->itemAt(pos);
        if (!item) {
            return;
        }
        const int row = item->row();
        QStringList cols;
        for (int c = 0; c < table_->columnCount(); ++c) {
            if (auto* cell = table_->item(row, c)) {
                cols << cell->text();
            }
        }
        QMenu ctx(this);
        auto* copy_act = ctx.addAction(QStringLiteral("Copy Row"));
        connect(copy_act, &QAction::triggered, this, [cols]() {
            if (auto* cb = QApplication::clipboard()) {
                cb->setText(cols.join(QStringLiteral("\t")));
            }
        });
        ctx.exec(table_->viewport()->mapToGlobal(pos));
    });
    vbox->addWidget(table_, 1);

    auto* note = new QLabel(
        QStringLiteral("Tracks live per-app TCP traffic via Linux NETLINK_SOCK_DIAG (no root "
                       "required for your user's apps)."),
        this);
    note->setStyleSheet(QStringLiteral("QLabel { color: gray; font-size: 11px; }"));
    note->setWordWrap(true);
    vbox->addWidget(note);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::close);
    vbox->addWidget(buttons);

    connect(filter_edit_, &QLineEdit::textChanged, this, [this]() { RebuildTable(); });
    connect(active_only_cb_, &QCheckBox::toggled, this, [this]() { RebuildTable(); });
    connect(loopback_cb_, &QCheckBox::toggled, this,
            [this](bool checked) { emit includeLoopbackChanged(checked); });
    connect(reset_btn, &QPushButton::clicked, this,
            [this]() { emit resetTotalsRequested(); });
    connect(history_btn, &QPushButton::clicked, this,
            [this]() { emit openDailyHistoryRequested(); });
}

void ProcessTrafficDialog::UpdateConfig(const AppConfig& config) {
    config_ = config;
    RebuildTable();
}

void ProcessTrafficDialog::UpdateSnapshot(const ProcessTrafficSnapshot& snapshot) {
    latest_ = snapshot;

    if (latest_.has_active_app) {
        const QString dn = FloatingWindow::FormatSpeed(
            latest_.top_app.rx_bytes_per_sec, config_.unit_mode, config_.short_unit, false,
            config_.separate_value_unit_with_space);
        const QString up = FloatingWindow::FormatSpeed(
            latest_.top_app.tx_bytes_per_sec, config_.unit_mode, config_.short_unit, false,
            config_.separate_value_unit_with_space);
        active_banner_->setText(
            QString("Active now: %1   (↓ %2  |  ↑ %3)")
                .arg(QString::fromStdString(latest_.top_app.app_name), dn, up));
    } else {
        active_banner_->setText(QStringLiteral("Active now: Idle (no active app traffic)"));
    }

    RebuildTable();
}

void ProcessTrafficDialog::RebuildTable() {
    const QString filter = filter_edit_->text().trimmed();
    const bool active_only = active_only_cb_->isChecked();

    // Preserve currently selected app name across live refreshes.
    QString selected_app;
    if (const int cur_row = table_->currentRow(); cur_row >= 0) {
        if (auto* cell = table_->item(cur_row, 0)) {
            selected_app = cell->text();
        }
    }

    const int sort_col = table_->horizontalHeader()->sortIndicatorSection();
    const Qt::SortOrder sort_order = table_->horizontalHeader()->sortIndicatorOrder();

    table_->setSortingEnabled(false);
    table_->setRowCount(0);

    // Load today's persisted per-app totals so closed apps and today's shares are visible.
    std::unordered_map<std::string, DailyAppTrafficEntry> today_map;
    uint64_t today_tracked_total = 0;
    if (app_history_) {
        const QDate today = QDate::currentDate();
        for (const auto& entry : app_history_->GetAppsForDate(today.year(), today.month(), today.day())) {
            today_tracked_total += entry.TotalBytes();
            today_map[entry.app_name] = entry;
        }
    }

    // Merge live apps with persisted today apps.
    std::unordered_map<std::string, AppNetworkUsage> merged;
    for (const auto& app : latest_.apps) {
        merged[app.app_name] = app;
    }
    for (const auto& [name, entry] : today_map) {
        if (merged.find(name) == merged.end()) {
            AppNetworkUsage offline;
            offline.app_name = name;
            merged[name] = std::move(offline);
        }
    }

    for (const auto& [_, app] : merged) {
        const QString app_name = QString::fromStdString(app.app_name);
        if (!filter.isEmpty() && !app_name.contains(filter, Qt::CaseInsensitive)) {
            continue;
        }
        if (active_only && app.TotalBytesPerSec() <= 0.0) {
            continue;
        }

        uint64_t today_bytes = app.TotalBytes();
        if (const auto it = today_map.find(app.app_name); it != today_map.end()) {
            today_bytes = it->second.TotalBytes();
        }
        const double today_pct =
            (today_tracked_total > 0)
                ? (100.0 * static_cast<double>(today_bytes) /
                   static_cast<double>(today_tracked_total))
                : 0.0;

        const int row = table_->rowCount();
        table_->insertRow(row);

        auto* name_item = new QTableWidgetItem(app_name);
        name_item->setToolTip(FormatPidsTooltip(app.pids));
        if (app.TotalBytesPerSec() > 0.0) {
            QFont f = name_item->font();
            f.setBold(true);
            name_item->setFont(f);
        }
        table_->setItem(row, 0, name_item);

        table_->setItem(row, 1,
                        new NumericTableItem(QString::number(app.active_connections),
                                             static_cast<double>(app.active_connections)));

        const QString dn_str = FloatingWindow::FormatSpeed(
            app.rx_bytes_per_sec, config_.unit_mode, config_.short_unit, false,
            config_.separate_value_unit_with_space);
        const QString up_str = FloatingWindow::FormatSpeed(
            app.tx_bytes_per_sec, config_.unit_mode, config_.short_unit, false,
            config_.separate_value_unit_with_space);

        table_->setItem(row, 2, new NumericTableItem(dn_str, app.rx_bytes_per_sec));
        table_->setItem(row, 3, new NumericTableItem(up_str, app.tx_bytes_per_sec));
        table_->setItem(row, 4,
                        new NumericTableItem(FormatBytesHuman(app.total_rx_bytes),
                                             static_cast<double>(app.total_rx_bytes)));
        table_->setItem(row, 5,
                        new NumericTableItem(FormatBytesHuman(app.total_tx_bytes),
                                             static_cast<double>(app.total_tx_bytes)));
        table_->setItem(row, 6,
                        new NumericTableItem(FormatBytesHuman(today_bytes),
                                             static_cast<double>(today_bytes)));
        table_->setItem(row, 7,
                        new NumericTableItem(QString::number(today_pct, 'f', 1) +
                                                 QStringLiteral("%"),
                                             today_pct));
    }

    table_->setSortingEnabled(true);
    table_->sortByColumn(sort_col, sort_order);

    if (!selected_app.isEmpty()) {
        for (int r = 0; r < table_->rowCount(); ++r) {
            if (auto* cell = table_->item(r, 0); cell && cell->text() == selected_app) {
                table_->selectRow(r);
                break;
            }
        }
    }
}

}  // namespace tm_linux

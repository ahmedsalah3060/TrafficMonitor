#include "ui/connection_details_dialog.h"

#include "ui/floating_window.h"

#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QVBoxLayout>

namespace tm_linux {

namespace {

QString JoinStrings(const std::vector<std::string>& items) {
    if (items.empty()) {
        return QStringLiteral("--");
    }
    QString out;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i > 0) {
            out += QStringLiteral(", ");
        }
        out += QString::fromStdString(items[i]);
    }
    return out;
}

QString FormatElapsed(int64_t secs) {
    if (secs < 0) {
        secs = 0;
    }
    const int64_t h = secs / 3600;
    const int64_t m = (secs % 3600) / 60;
    const int64_t s = secs % 60;
    return QString("%1 h, %2 m, %3 s").arg(h).arg(m).arg(s);
}

}  // namespace

ConnectionDetailsDialog::ConnectionDetailsDialog(const std::string& preferred_interface,
                                                 const LanguagePack& lang,
                                                 int64_t start_epoch_sec,
                                                 uint64_t session_rx_bytes,
                                                 uint64_t session_tx_bytes,
                                                 QWidget* parent)
    : QDialog(parent),
      preferred_interface_(preferred_interface),
      lang_(lang),
      start_epoch_sec_(start_epoch_sec),
      session_rx_bytes_(session_rx_bytes),
      session_tx_bytes_(session_tx_bytes) {
    setWindowTitle(
        QString::fromStdString(lang_.GetClean("TXT_TITLE_NETWORK_INFO_DLG", "Connection Details")));
    resize(520, 420);

    auto* vbox = new QVBoxLayout(this);

    auto* top_row = new QHBoxLayout();
    top_row->addWidget(
        new QLabel(QString::fromStdString(lang_.GetClean("IDS_INTERFACE_NAME", "Interface")) + ":",
                   this));
    iface_combo_ = new QComboBox(this);
    top_row->addWidget(iface_combo_, 1);
    vbox->addLayout(top_row);

    table_ = new QTableWidget(this);
    table_->setColumnCount(2);
    table_->setHorizontalHeaderLabels({
        QString::fromStdString(lang_.GetClean("IDS_ITEM", "Item")),
        QString::fromStdString(lang_.GetClean("IDS_VALUE", "Value")),
    });
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->verticalHeader()->setVisible(false);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(table_, &QTableWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        auto* item = table_->itemAt(pos);
        if (!item) {
            return;
        }
        const int row = item->row();
        auto* val_item = table_->item(row, 1);
        if (!val_item) {
            return;
        }
        QMenu ctx(this);
        auto* copy_act =
            ctx.addAction(QString::fromStdString(lang_.Get("TXT_COPY_TEXT", "&Copy Text")));
        connect(copy_act, &QAction::triggered, this, [val_item]() {
            if (auto* cb = QApplication::clipboard()) {
                cb->setText(val_item->text());
            }
        });
        ctx.exec(table_->viewport()->mapToGlobal(pos));
    });
    vbox->addWidget(table_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::accept);
    vbox->addWidget(buttons);

    connect(iface_combo_, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx >= 0 && idx < static_cast<int>(latest_.size())) {
            PopulateDetails(latest_[static_cast<std::size_t>(idx)]);
        }
    });

    Refresh();
    refresh_timer_.setInterval(1000);
    connect(&refresh_timer_, &QTimer::timeout, this, &ConnectionDetailsDialog::Refresh);
    refresh_timer_.start();
}

void ConnectionDetailsDialog::Refresh() {
    const QString prev_name = iface_combo_->currentText();
    latest_ = QueryAllInterfaceDetails();

    iface_combo_->blockSignals(true);
    iface_combo_->clear();
    int select_idx = 0;
    for (int i = 0; i < static_cast<int>(latest_.size()); ++i) {
        const QString name = QString::fromStdString(latest_[static_cast<std::size_t>(i)].name);
        iface_combo_->addItem(name);
        if (!prev_name.isEmpty() && name == prev_name) {
            select_idx = i;
        } else if (prev_name.isEmpty() && !preferred_interface_.empty() &&
                   latest_[static_cast<std::size_t>(i)].name == preferred_interface_) {
            select_idx = i;
        }
    }
    if (!latest_.empty()) {
        iface_combo_->setCurrentIndex(select_idx);
        PopulateDetails(latest_[static_cast<std::size_t>(select_idx)]);
    } else {
        table_->setRowCount(0);
    }
    iface_combo_->blockSignals(false);
}

void ConnectionDetailsDialog::PopulateDetails(const InterfaceDetails& d) {
    const QString speed_str = (d.link_speed_mbps > 0)
                                  ? (QString::number(d.link_speed_mbps) + QStringLiteral(" Mbps"))
                                  : QStringLiteral("--");
    const int64_t elapsed_sec =
        (start_epoch_sec_ > 0) ? (QDateTime::currentSecsSinceEpoch() - start_epoch_sec_) : 0;

    const std::vector<std::pair<QString, QString>> rows = {
        {QString::fromStdString(lang_.GetClean("IDS_INTERFACE_NAME", "Interface name")),
         QString::fromStdString(d.name)},
        {QString::fromStdString(lang_.GetClean("IDS_OPERATIONAL_STATUS", "Connection status")),
         d.operstate.empty() ? QStringLiteral("--") : QString::fromStdString(d.operstate)},
        {QString::fromStdString(lang_.GetClean("IDS_IP_ADDRESS", "IP address")) + " (IPv4)",
         JoinStrings(d.ipv4_addresses)},
        {QString::fromStdString(lang_.GetClean("IDS_IP_ADDRESS", "IP address")) + " (IPv6)",
         JoinStrings(d.ipv6_addresses)},
        {QString::fromStdString(
             lang_.GetClean("IDS_ADAPTER_PHYSICAL_ADDRESS", "Adapter physical address")),
         d.mac_address.empty() ? QStringLiteral("--") : QString::fromStdString(d.mac_address)},
        {QStringLiteral("MTU"), d.mtu > 0 ? QString::number(d.mtu) : QStringLiteral("--")},
        {QString::fromStdString(lang_.GetClean("IDS_SPEED", "Speed")), speed_str},
        {QString::fromStdString(lang_.GetClean("IDS_BYTES_RECEIVED", "Bytes received")),
         FloatingWindow::FormatTrafficKib(d.rx_bytes / 1024)},
        {QString::fromStdString(lang_.GetClean("IDS_BYTES_SENT", "Bytes sent")),
         FloatingWindow::FormatTrafficKib(d.tx_bytes / 1024)},
        {QString::fromStdString(lang_.GetClean("IDS_BYTES_RECEIVED_SINCE_START",
                                               "Bytes received since the program start")),
         FloatingWindow::FormatTrafficKib(session_rx_bytes_ / 1024)},
        {QString::fromStdString(lang_.GetClean("IDS_BYTES_SENT_SINCE_START",
                                               "Bytes sent since the program start")),
         FloatingWindow::FormatTrafficKib(session_tx_bytes_ / 1024)},
        {QString::fromStdString(lang_.GetClean("IDS_PROGRAM_ELAPSED_TIME", "Program elapsed time")),
         FormatElapsed(elapsed_sec)},
    };

    table_->setRowCount(static_cast<int>(rows.size()));
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        table_->setItem(i, 0, new QTableWidgetItem(rows[static_cast<std::size_t>(i)].first));
        table_->setItem(i, 1, new QTableWidgetItem(rows[static_cast<std::size_t>(i)].second));
    }
    table_->resizeColumnToContents(0);
}

}  // namespace tm_linux

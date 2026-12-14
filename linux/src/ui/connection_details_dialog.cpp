#include "ui/connection_details_dialog.h"

#include "ui/floating_window.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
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

}  // namespace

ConnectionDetailsDialog::ConnectionDetailsDialog(const std::string& preferred_interface,
                                                 QWidget* parent)
    : QDialog(parent), preferred_interface_(preferred_interface) {
    setWindowTitle(QStringLiteral("Connection Details"));
    resize(500, 380);

    auto* vbox = new QVBoxLayout(this);

    auto* top_row = new QHBoxLayout();
    top_row->addWidget(new QLabel(QStringLiteral("Interface:"), this));
    iface_combo_ = new QComboBox(this);
    top_row->addWidget(iface_combo_, 1);
    vbox->addLayout(top_row);

    table_ = new QTableWidget(this);
    table_->setColumnCount(2);
    table_->setHorizontalHeaderLabels({QStringLiteral("Property"), QStringLiteral("Value")});
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->verticalHeader()->setVisible(false);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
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
    const std::vector<std::pair<QString, QString>> rows = {
        {QStringLiteral("Interface Name"), QString::fromStdString(d.name)},
        {QStringLiteral("Operational State"),
         d.operstate.empty() ? QStringLiteral("--") : QString::fromStdString(d.operstate)},
        {QStringLiteral("IPv4 Address"), JoinStrings(d.ipv4_addresses)},
        {QStringLiteral("IPv6 Address"), JoinStrings(d.ipv6_addresses)},
        {QStringLiteral("MAC Address"),
         d.mac_address.empty() ? QStringLiteral("--") : QString::fromStdString(d.mac_address)},
        {QStringLiteral("MTU"), d.mtu > 0 ? QString::number(d.mtu) : QStringLiteral("--")},
        {QStringLiteral("Link Speed"), speed_str},
        {QStringLiteral("Received Bytes"), FloatingWindow::FormatTrafficKib(d.rx_bytes / 1024)},
        {QStringLiteral("Transmitted Bytes"), FloatingWindow::FormatTrafficKib(d.tx_bytes / 1024)},
        {QStringLiteral("Received Packets"), QString::number(d.rx_packets)},
        {QStringLiteral("Transmitted Packets"), QString::number(d.tx_packets)},
    };

    table_->setRowCount(static_cast<int>(rows.size()));
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        table_->setItem(i, 0, new QTableWidgetItem(rows[static_cast<std::size_t>(i)].first));
        table_->setItem(i, 1, new QTableWidgetItem(rows[static_cast<std::size_t>(i)].second));
    }
    table_->resizeColumnToContents(0);
}

}  // namespace tm_linux

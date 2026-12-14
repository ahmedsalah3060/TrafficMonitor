#pragma once

#include "core/lang_loader.h"
#include "telemetry/net_details.h"

#include <QComboBox>
#include <QDialog>
#include <QTableWidget>
#include <QTimer>

#include <cstdint>
#include <string>
#include <vector>

namespace tm_linux {

class ConnectionDetailsDialog : public QDialog {
    Q_OBJECT

public:
    explicit ConnectionDetailsDialog(const std::string& preferred_interface = {},
                                     const LanguagePack& lang = {},
                                     int64_t start_epoch_sec = 0,
                                     uint64_t session_rx_bytes = 0,
                                     uint64_t session_tx_bytes = 0,
                                     QWidget* parent = nullptr);

private slots:
    void Refresh();

private:
    void PopulateDetails(const InterfaceDetails& d);

    std::string preferred_interface_;
    LanguagePack lang_;
    int64_t start_epoch_sec_ = 0;
    uint64_t session_rx_bytes_ = 0;
    uint64_t session_tx_bytes_ = 0;
    QComboBox* iface_combo_ = nullptr;
    QTableWidget* table_ = nullptr;
    QTimer refresh_timer_;
    std::vector<InterfaceDetails> latest_;
};

}  // namespace tm_linux

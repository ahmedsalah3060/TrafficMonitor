#pragma once

#include "telemetry/net_details.h"

#include <QComboBox>
#include <QDialog>
#include <QTableWidget>
#include <QTimer>

#include <string>
#include <vector>

namespace tm_linux {

class ConnectionDetailsDialog : public QDialog {
    Q_OBJECT

public:
    explicit ConnectionDetailsDialog(const std::string& preferred_interface = {},
                                     QWidget* parent = nullptr);

private slots:
    void Refresh();

private:
    void PopulateDetails(const InterfaceDetails& d);

    std::string preferred_interface_;
    QComboBox* iface_combo_ = nullptr;
    QTableWidget* table_ = nullptr;
    QTimer refresh_timer_;
    std::vector<InterfaceDetails> latest_;
};

}  // namespace tm_linux

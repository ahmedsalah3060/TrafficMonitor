#pragma once

#include "core/app_config.h"
#include "core/app_history_store.h"
#include "core/lang_loader.h"
#include "telemetry/process_net_monitor.h"

#include <QCheckBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QTableWidget>

namespace tm_linux {

class ProcessTrafficDialog : public QDialog {
    Q_OBJECT

public:
    explicit ProcessTrafficDialog(const AppConfig& config,
                                  const LanguagePack& lang = {},
                                  bool include_loopback = false,
                                  const AppHistoryStore* app_history = nullptr,
                                  QWidget* parent = nullptr);

    void UpdateConfig(const AppConfig& config);
    void UpdateSnapshot(const ProcessTrafficSnapshot& snapshot);

signals:
    void resetTotalsRequested();
    void includeLoopbackChanged(bool include_loopback);
    void openDailyHistoryRequested();

private:
    void RebuildTable();

    AppConfig config_;
    LanguagePack lang_;
    const AppHistoryStore* app_history_ = nullptr;
    ProcessTrafficSnapshot latest_;

    QLabel* active_banner_ = nullptr;
    QLineEdit* filter_edit_ = nullptr;
    QCheckBox* active_only_cb_ = nullptr;
    QCheckBox* loopback_cb_ = nullptr;
    QTableWidget* table_ = nullptr;
};

}  // namespace tm_linux

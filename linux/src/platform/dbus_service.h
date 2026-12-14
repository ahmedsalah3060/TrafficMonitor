#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>

namespace tm_linux {

class DbusTelemetryService : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.trafficmonitor.Daemon")

public:
    static constexpr const char* kServiceName = "org.trafficmonitor.Daemon";
    static constexpr const char* kObjectPath = "/org/trafficmonitor/Daemon";

    explicit DbusTelemetryService(QObject* parent = nullptr);
    ~DbusTelemetryService() override;

    bool RegisterOnSessionBus();
    bool IsRegistered() const { return registered_; }

    void PublishMetrics(const QVariantMap& metrics);

public slots:
    QVariantMap GetMetrics() const;
    QString GetSummary() const;
    QString GetPanelMarkup() const;
    QString GetTooltip() const;
    QString GetGenmonOutput() const;
    void TriggerPanelClick();

signals:
    void MetricsUpdated(const QVariantMap& metrics);
    void PanelClicked();

private:
    bool registered_ = false;
    QVariantMap latest_metrics_;
};

}  // namespace tm_linux

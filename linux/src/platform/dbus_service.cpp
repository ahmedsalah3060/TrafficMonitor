#include "platform/dbus_service.h"

#include <QDBusConnection>

namespace tm_linux {

DbusTelemetryService::DbusTelemetryService(QObject* parent) : QObject(parent) {}

DbusTelemetryService::~DbusTelemetryService() {
    if (registered_) {
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (bus.isConnected()) {
            bus.unregisterObject(QString::fromLatin1(kObjectPath));
            bus.unregisterService(QString::fromLatin1(kServiceName));
        }
    }
}

bool DbusTelemetryService::RegisterOnSessionBus() {
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        return false;
    }
    if (!bus.registerService(QString::fromLatin1(kServiceName))) {
        return false;
    }
    if (!bus.registerObject(QString::fromLatin1(kObjectPath), this,
                            QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals)) {
        bus.unregisterService(QString::fromLatin1(kServiceName));
        return false;
    }
    registered_ = true;
    return true;
}

void DbusTelemetryService::PublishMetrics(const QVariantMap& metrics) {
    latest_metrics_ = metrics;
    emit MetricsUpdated(latest_metrics_);
}

QVariantMap DbusTelemetryService::GetMetrics() const {
    return latest_metrics_;
}

QString DbusTelemetryService::GetSummary() const {
    return latest_metrics_.value(QStringLiteral("summary_text"), QStringLiteral("TrafficMonitor"))
        .toString();
}

QString DbusTelemetryService::GetPanelMarkup() const {
    return latest_metrics_.value(QStringLiteral("panel_markup"), GetSummary()).toString();
}

QString DbusTelemetryService::GetTooltip() const {
    return latest_metrics_.value(QStringLiteral("tooltip_text"), QStringLiteral("TrafficMonitor"))
        .toString();
}

QString DbusTelemetryService::GetGenmonOutput() const {
    const QString markup = GetPanelMarkup();
    const QString tooltip = GetTooltip().toHtmlEscaped();
    return QStringLiteral("<txt>") + markup + QStringLiteral("</txt>\n<tool>") + tooltip +
           QStringLiteral(
               "</tool>\n<txtclick>dbus-send --session --type=method_call "
               "--dest=org.trafficmonitor.Daemon /org/trafficmonitor/Daemon "
               "org.trafficmonitor.Daemon.TriggerPanelClick</txtclick>\n");
}

void DbusTelemetryService::TriggerPanelClick() {
    emit PanelClicked();
}

}  // namespace tm_linux

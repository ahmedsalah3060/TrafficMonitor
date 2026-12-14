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

}  // namespace tm_linux

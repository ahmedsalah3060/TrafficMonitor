#include "core/update_checker.h"

#include "core/url_guard.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>

#include <cctype>
#include <tuple>

namespace tm_linux {

SemVer ParseSemVer(const std::string& version_str) {
    SemVer v;
    std::size_t i = 0;
    while (i < version_str.size() &&
           std::isspace(static_cast<unsigned char>(version_str[i]))) {
        ++i;
    }
    if (i < version_str.size() && (version_str[i] == 'v' || version_str[i] == 'V')) {
        ++i;
    }

    auto read_num = [&](int& out) -> bool {
        if (i >= version_str.size() || !std::isdigit(static_cast<unsigned char>(version_str[i]))) {
            return false;
        }
        long val = 0;
        while (i < version_str.size() &&
               std::isdigit(static_cast<unsigned char>(version_str[i]))) {
            val = val * 10 + (version_str[i] - '0');
            if (val > 1000000) {
                return false;
            }
            ++i;
        }
        out = static_cast<int>(val);
        return true;
    };

    if (!read_num(v.major)) {
        return {};
    }
    if (i < version_str.size() && version_str[i] == '.') {
        ++i;
        if (!read_num(v.minor)) {
            return {};
        }
        if (i < version_str.size() && version_str[i] == '.') {
            ++i;
            if (!read_num(v.patch)) {
                return {};
            }
        }
    }
    v.valid = true;
    return v;
}

bool IsNewerVersion(const std::string& current, const std::string& candidate) {
    const SemVer cur = ParseSemVer(current);
    const SemVer cand = ParseSemVer(candidate);
    if (!cur.valid || !cand.valid) {
        return false;
    }
    return std::tie(cand.major, cand.minor, cand.patch) >
           std::tie(cur.major, cur.minor, cur.patch);
}

bool ParseGitHubReleaseJson(const std::string& json_bytes,
                            const std::string& current_version,
                            UpdateReleaseInfo& out_info) {
    out_info = UpdateReleaseInfo{};
    if (json_bytes.empty() ||
        json_bytes.size() > static_cast<std::size_t>(UpdateChecker::kMaxResponseBytes)) {
        return false;
    }

    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(
        QByteArray::fromRawData(json_bytes.data(), static_cast<qsizetype>(json_bytes.size())),
        &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return false;
    }

    const QJsonObject obj = doc.object();
    const std::string tag = obj.value(QStringLiteral("tag_name")).toString().toStdString();
    const std::string url = obj.value(QStringLiteral("html_url")).toString().toStdString();
    if (tag.empty()) {
        return false;
    }
    if (!url.empty() && (url.rfind("https://", 0) != 0 || !IsSafeExternalUrl(url))) {
        return false;
    }

    out_info.tag_name = tag;
    out_info.html_url = url;
    out_info.update_available = IsNewerVersion(current_version, tag);
    return true;
}

UpdateChecker::UpdateChecker(std::string current_version, QObject* parent)
    : QObject(parent), current_version_(std::move(current_version)) {}

void UpdateChecker::CheckForUpdates(const std::string& api_url) {
    if (api_url.rfind("https://", 0) != 0 || !IsSafeExternalUrl(api_url)) {
        emit checkFinished(false, {}, QStringLiteral("Blocked unsafe or non-HTTPS update URL."));
        return;
    }

    QNetworkRequest req(QUrl(QString::fromStdString(api_url)));
#ifdef __APPLE__
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("TrafficMonitor-macOS"));
#else
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("TrafficMonitor-Linux"));
#endif
    req.setRawHeader("Accept", "application/vnd.github+json");
    req.setTransferTimeout(kTimeoutMs);

    QNetworkReply* reply = nam_.get(req);
    connect(reply, &QNetworkReply::downloadProgress, reply,
            [reply](qint64 received, qint64 /*total*/) {
                if (received > kMaxResponseBytes) {
                    reply->abort();
                }
            });

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit checkFinished(false, {}, reply->errorString());
            return;
        }
        const QByteArray body = reply->read(kMaxResponseBytes + 1);
        if (body.size() > kMaxResponseBytes) {
            emit checkFinished(false, {}, QStringLiteral("Update response exceeded 256 KiB cap."));
            return;
        }

        UpdateReleaseInfo info;
        if (!ParseGitHubReleaseJson(body.toStdString(), current_version_, info)) {
            emit checkFinished(false, {}, QStringLiteral("Invalid release metadata received."));
            return;
        }
        emit checkFinished(true, info, {});
    });
}

}  // namespace tm_linux

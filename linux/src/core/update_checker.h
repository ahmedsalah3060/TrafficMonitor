#pragma once

#include <QNetworkAccessManager>
#include <QObject>

#include <string>

namespace tm_linux {

struct SemVer {
    int major = 0;
    int minor = 0;
    int patch = 0;
    bool valid = false;
};

struct UpdateReleaseInfo {
    std::string tag_name;
    std::string html_url;
    bool update_available = false;
};

// Parses strings like "1.85.1", "v1.86.0", "V2.0.1-rc1".
SemVer ParseSemVer(const std::string& version_str);

// Returns true iff candidate is strictly newer than current.
bool IsNewerVersion(const std::string& current, const std::string& candidate);

// Extracts tag_name and html_url from a GitHub Releases API JSON payload.
bool ParseGitHubReleaseJson(const std::string& json_bytes,
                            const std::string& current_version,
                            UpdateReleaseInfo& out_info);

class UpdateChecker : public QObject {
    Q_OBJECT

public:
    static constexpr int kTimeoutMs = 10000;
    static constexpr int kMaxResponseBytes = 256 * 1024;
    static constexpr const char* kDefaultApiUrl =
        "https://api.github.com/repos/zhongyang219/TrafficMonitor/releases/latest";

    explicit UpdateChecker(std::string current_version, QObject* parent = nullptr);

    void CheckForUpdates(const std::string& api_url = kDefaultApiUrl);

signals:
    void checkFinished(bool success, const UpdateReleaseInfo& info, const QString& error_message);

private:
    std::string current_version_;
    QNetworkAccessManager nam_;
};

}  // namespace tm_linux

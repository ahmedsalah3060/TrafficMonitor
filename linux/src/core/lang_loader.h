#pragma once

#ifndef Q_MOC_RUN
#include <filesystem>
#endif
#include <map>
#include <string>

namespace tm_linux {

struct LanguageMeta {
    std::string bcp_47;
    std::string display_name;
    std::string translator;
    std::string translator_url;
    std::string default_font;
};

class LanguagePack {
public:
    bool LoadFromFile(const std::filesystem::path& path);
    bool ParseContent(const std::string& content);

    const LanguageMeta& Meta() const { return meta_; }

    // Returns localized string for key, or fallback (or key itself if fallback is empty).
    std::string Get(const std::string& key, const std::string& fallback = {}) const;

    // Same as Get(), but strips Windows '&' mnemonic markers (preserving '&&' as '&').
    std::string GetClean(const std::string& key, const std::string& fallback = {}) const;

    bool HasKey(const std::string& key) const;
    std::size_t StringCount() const { return strings_.size(); }

private:
    LanguageMeta meta_;
    std::map<std::string, std::string> strings_;
};

}  // namespace tm_linux

#pragma once

#ifndef Q_MOC_RUN
#include <filesystem>
#endif
#include <string>

namespace tm_linux {

class XfcePanelHelper {
public:
    static bool IsXfcePanelAvailable();
    static bool IsEmbedded();
    static int FindInstalledPluginId();

    static std::filesystem::path EnsureGenmonScript(const std::filesystem::path& user_data_dir,
                                                    const std::string& exe_path);

    static bool EmbedInPanel(const std::filesystem::path& script_path,
                             int update_period_ms = 1000,
                             bool single_row = false,
                             const std::string& font_desc = {});

    static bool UpdatePanelSettings(int update_period_ms,
                                    bool single_row,
                                    const std::string& font_desc = {});
    static bool RemoveFromPanel();
};

}  // namespace tm_linux

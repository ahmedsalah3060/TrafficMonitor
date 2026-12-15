#pragma once

#include "core/lang_loader.h"
#include "core/skin_loader.h"

#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QPixmap>
#include <QWidget>

#ifndef Q_MOC_RUN
#include <filesystem>
#endif
#include <string>
#include <vector>

namespace tm_linux {

class SkinPreviewWidget : public QWidget {
    Q_OBJECT

public:
    explicit SkinPreviewWidget(QWidget* parent = nullptr);

    void SetSkin(const SkinData& skin, const LanguagePack& lang);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void DrawLayout(QPainter& painter,
                    const SkinLayout& layout,
                    const QPixmap& bg,
                    const QPoint& origin) const;
    QString SampleValueFor(DisplayItem item) const;
    QString LabelFor(DisplayItem item) const;

    SkinData skin_;
    LanguagePack lang_;
    QPixmap bg_s_;
    QPixmap bg_l_;
};

class SkinDialog : public QDialog {
    Q_OBJECT

public:
    SkinDialog(const std::vector<std::filesystem::path>& available_skins,
               const std::string& current_skin_name,
               const std::filesystem::path& user_skins_dir,
               const LanguagePack& lang,
               QWidget* parent = nullptr);

    std::string SelectedSkinName() const;

private:
    void OnSkinIndexChanged(int index);

    std::vector<std::filesystem::path> skins_;
    std::filesystem::path user_skins_dir_;
    LanguagePack lang_;
    QComboBox* skin_combo_ = nullptr;
    SkinPreviewWidget* preview_ = nullptr;
    QLabel* author_label_ = nullptr;
};

}  // namespace tm_linux

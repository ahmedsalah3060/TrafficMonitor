#pragma once

#include "core/lang_loader.h"

#include <QComboBox>
#include <QDialog>
#include <QIcon>
#include <QLabel>

namespace tm_linux {

class IconSelectDialog : public QDialog {
    Q_OBJECT

public:
    IconSelectDialog(int current_style, const LanguagePack& lang, QWidget* parent = nullptr);

    int SelectedStyle() const;

    static QIcon RenderTrayIcon(int style, int size = 64);

private:
    void UpdatePreview(int style);

    QComboBox* style_combo_ = nullptr;
    QLabel* preview_label_ = nullptr;
};

}  // namespace tm_linux

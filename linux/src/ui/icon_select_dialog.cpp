#include "ui/icon_select_dialog.h"

#include <QDialogButtonBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QPainter>
#include <QPixmap>
#include <QVBoxLayout>

namespace tm_linux {

QIcon IconSelectDialog::RenderTrayIcon(int style, int size) {
    if (style == 0) {
        QIcon themed = QIcon::fromTheme(QStringLiteral("trafficmonitor"));
        if (!themed.isNull()) {
            return themed;
        }
    }

    QPixmap pix(size, size);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing, true);

    const double s = static_cast<double>(size) / 64.0;
    p.scale(s, s);

    if (style == 1) {
        // White arrows (dark panel theme)
        p.setPen(QPen(Qt::white, 5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawLine(20, 48, 20, 16);
        p.drawLine(11, 26, 20, 16);
        p.drawLine(29, 26, 20, 16);
        p.drawLine(44, 16, 44, 48);
        p.drawLine(35, 38, 44, 48);
        p.drawLine(53, 38, 44, 48);
    } else if (style == 2) {
        // Dark arrows (light panel theme)
        p.setPen(QPen(QColor(30, 34, 42), 5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawLine(20, 48, 20, 16);
        p.drawLine(11, 26, 20, 16);
        p.drawLine(29, 26, 20, 16);
        p.drawLine(44, 16, 44, 48);
        p.drawLine(35, 38, 44, 48);
        p.drawLine(53, 38, 44, 48);
    } else if (style == 3) {
        // Color-coded arrows (Orange Up / Green Down)
        p.setBrush(QColor(24, 28, 36, 220));
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(4, 4, 56, 56, 12, 12);
        p.setPen(QPen(QColor(251, 146, 60), 4.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawLine(22, 44, 22, 18);
        p.drawLine(14, 27, 22, 18);
        p.drawLine(30, 27, 22, 18);
        p.setPen(QPen(QColor(74, 222, 128), 4.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawLine(42, 20, 42, 46);
        p.drawLine(34, 37, 42, 46);
        p.drawLine(50, 37, 42, 46);
    } else if (style == 4) {
        // Circular badge
        p.setBrush(QColor(16, 124, 16));
        p.setPen(QPen(Qt::white, 3));
        p.drawEllipse(6, 6, 52, 52);
        p.setPen(QPen(Qt::white, 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawLine(23, 42, 23, 22);
        p.drawLine(17, 28, 23, 22);
        p.drawLine(29, 28, 23, 22);
        p.drawLine(41, 22, 41, 42);
        p.drawLine(35, 36, 41, 42);
        p.drawLine(47, 36, 41, 42);
    } else {
        // Default blue TrafficMonitor icon
        p.setBrush(QColor(30, 136, 229));
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(4, 4, 56, 56, 12, 12);
        p.setPen(QPen(Qt::white, 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawLine(22, 44, 22, 20);
        p.drawLine(14, 28, 22, 20);
        p.drawLine(30, 28, 22, 20);
        p.drawLine(42, 20, 42, 44);
        p.drawLine(34, 36, 42, 44);
        p.drawLine(50, 36, 42, 44);
    }

    return QIcon(pix);
}

IconSelectDialog::IconSelectDialog(int current_style, const LanguagePack& lang, QWidget* parent)
    : QDialog(parent) {
    setWindowTitle(
        QString::fromStdString(lang.GetClean("TXT_TITLE_CHANGE_ICON", "Change Notify Icon")));
    resize(320, 210);

    auto* vbox = new QVBoxLayout(this);

    auto* row = new QHBoxLayout();
    row->addWidget(new QLabel(
        QString::fromStdString(lang.GetClean("TXT_SELECT_A_ICON", "Select an icon:")), this));
    style_combo_ = new QComboBox(this);
    const QString def_name =
        QString::fromStdString(lang.GetClean("IDS_DEFAULT_ICON", "Default Icon"));
    const QString icon_prefix = QString::fromStdString(lang.GetClean("IDS_ICON", "Icon"));
    style_combo_->addItem(def_name, 0);
    style_combo_->addItem(icon_prefix + " 1 (White)", 1);
    style_combo_->addItem(icon_prefix + " 2 (Dark)", 2);
    style_combo_->addItem(icon_prefix + " 3 (Dual Color)", 3);
    style_combo_->addItem(icon_prefix + " 4 (Green Circle)", 4);
    row->addWidget(style_combo_, 1);
    vbox->addLayout(row);

    auto* preview_box =
        new QGroupBox(QString::fromStdString(lang.GetClean("TXT_PREVIEW", "Preview")), this);
    auto* pbox = new QVBoxLayout(preview_box);
    preview_label_ = new QLabel(preview_box);
    preview_label_->setAlignment(Qt::AlignCenter);
    preview_label_->setMinimumHeight(72);
    pbox->addWidget(preview_label_);
    vbox->addWidget(preview_box, 1);

    auto* buttons =
        new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    vbox->addWidget(buttons);

    connect(style_combo_, &QComboBox::currentIndexChanged, this,
            [this](int idx) { UpdatePreview(style_combo_->itemData(idx).toInt()); });

    const int init_idx = style_combo_->findData(current_style);
    style_combo_->setCurrentIndex(init_idx >= 0 ? init_idx : 0);
    UpdatePreview(SelectedStyle());
}

void IconSelectDialog::UpdatePreview(int style) {
    preview_label_->setPixmap(RenderTrayIcon(style, 64).pixmap(64, 64));
}

int IconSelectDialog::SelectedStyle() const {
    return style_combo_ ? style_combo_->currentData().toInt() : 0;
}

}  // namespace tm_linux

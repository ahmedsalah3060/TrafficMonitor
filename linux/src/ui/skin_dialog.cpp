#include "ui/skin_dialog.h"

#include "core/url_guard.h"

#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

namespace tm_linux {

SkinPreviewWidget::SkinPreviewWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(320, 180);
}

void SkinPreviewWidget::SetSkin(const SkinData& skin, const LanguagePack& lang) {
    skin_ = skin;
    lang_ = lang;
    bg_s_ = (!skin_.background_s_path.empty())
                ? QPixmap(QString::fromStdString(skin_.background_s_path.string()))
                : QPixmap();
    bg_l_ = (!skin_.background_l_path.empty())
                ? QPixmap(QString::fromStdString(skin_.background_l_path.string()))
                : QPixmap();
    update();
}

QString SkinPreviewWidget::LabelFor(DisplayItem item) const {
    if (skin_.no_label) {
        return {};
    }
    auto it = skin_.display_text.find(item);
    if (it != skin_.display_text.end()) {
        return QString::fromStdString(it->second);
    }
    switch (item) {
        case DisplayItem::Up:
            return QString::fromStdString(lang_.Get("IDS_UPLOAD_DISP", "UP")) + ": ";
        case DisplayItem::Down:
            return QString::fromStdString(lang_.Get("IDS_DOWNLOAD_DISP", "DN")) + ": ";
        case DisplayItem::TotalSpeed:
            return QStringLiteral("↑↓: ");
        case DisplayItem::TodayTraffic:
            return QStringLiteral("Today: ");
        case DisplayItem::Cpu:
            return QStringLiteral("CPU: ");
        case DisplayItem::Memory:
            return QString::fromStdString(lang_.Get("IDS_MEMORY_DISP", "MEM")) + ": ";
        case DisplayItem::GpuUsage:
            return QStringLiteral("GPU: ");
        case DisplayItem::CpuTemp:
            return QStringLiteral("CPU: ");
        case DisplayItem::GpuTemp:
            return QStringLiteral("GPU: ");
        case DisplayItem::HddTemp:
            return QStringLiteral("HDD: ");
        case DisplayItem::MainBoardTemp:
            return QStringLiteral("MBD: ");
        case DisplayItem::HddUsage:
            return QStringLiteral("HDD: ");
        case DisplayItem::CpuFreq:
            return QStringLiteral("Freq: ");
    }
    return {};
}

QString SkinPreviewWidget::SampleValueFor(DisplayItem item) const {
    switch (item) {
        case DisplayItem::Up:
            return QStringLiteral("128.5 KB/s");
        case DisplayItem::Down:
            return QStringLiteral("1.42 MB/s");
        case DisplayItem::TotalSpeed:
            return QStringLiteral("1.55 MB/s");
        case DisplayItem::TodayTraffic:
            return QStringLiteral("2.35 GB");
        case DisplayItem::Cpu:
            return QStringLiteral("24%");
        case DisplayItem::Memory:
            return QStringLiteral("56%");
        case DisplayItem::GpuUsage:
            return QStringLiteral("18%");
        case DisplayItem::CpuTemp:
            return QStringLiteral("52°C");
        case DisplayItem::GpuTemp:
            return QStringLiteral("48°C");
        case DisplayItem::HddTemp:
            return QStringLiteral("37°C");
        case DisplayItem::MainBoardTemp:
            return QStringLiteral("41°C");
        case DisplayItem::HddUsage:
            return QStringLiteral("4%");
        case DisplayItem::CpuFreq:
            return QStringLiteral("3.60 GHz");
    }
    return {};
}

void SkinPreviewWidget::DrawLayout(QPainter& painter,
                                   const SkinLayout& layout,
                                   const QPixmap& bg,
                                   const QPoint& origin) const {
    const int w = std::max(80, layout.width);
    const int h = std::max(24, layout.height);
    const QRect box(origin.x(), origin.y(), w, h);

    painter.save();
    painter.translate(origin);

    if (!bg.isNull()) {
        painter.drawPixmap(QRect(0, 0, w, h), bg);
    } else {
        QPainterPath path;
        path.addRoundedRect(QRect(1, 1, w - 2, h - 2), 6, 6);
        painter.fillPath(path, QColor(24, 28, 36, 230));
        painter.setPen(QColor(90, 100, 120, 180));
        painter.drawPath(path);
    }

    QFont font = painter.font();
    if (!skin_.font.name.empty()) {
        font.setFamily(QString::fromStdString(skin_.font.name));
    }
    font.setPointSize(std::max(7, skin_.font.size));
    font.setBold(skin_.font.bold);
    font.setItalic(skin_.font.italic);
    font.setUnderline(skin_.font.underline);
    font.setStrikeOut(skin_.font.strike_out);
    painter.setFont(font);

    const int text_h = std::max(12, skin_.text_height);
    const DisplayItem order[] = {
        DisplayItem::Up,           DisplayItem::Down,       DisplayItem::Cpu,
        DisplayItem::Memory,       DisplayItem::GpuUsage,   DisplayItem::CpuTemp,
        DisplayItem::GpuTemp,      DisplayItem::HddTemp,    DisplayItem::MainBoardTemp,
        DisplayItem::TotalSpeed,   DisplayItem::TodayTraffic, DisplayItem::HddUsage,
        DisplayItem::CpuFreq,
    };

    std::size_t color_idx = 0;
    for (DisplayItem item : order) {
        auto it = layout.items.find(item);
        if (it == layout.items.end() || !it->second.show || it->second.width <= 0) {
            ++color_idx;
            continue;
        }
        const SkinItemLayout& il = it->second;
        QColor pen_col(235, 240, 248);
        if (!bg.isNull() || !skin_.text_colors.empty()) {
            const RgbColor c = skin_.ColorForIndex(color_idx);
            pen_col = QColor(c.r, c.g, c.b);
        }
        painter.setPen(pen_col);

        const QRect r(il.x, il.y, il.width, text_h);
        const QString lbl = LabelFor(item);
        const QString val = SampleValueFor(item);
        const QString combined = lbl + val;

        if (il.align == TextAlignment::Side && !lbl.isEmpty()) {
            const QFontMetrics fm(font);
            if (fm.horizontalAdvance(combined) < r.width()) {
                painter.drawText(r, Qt::AlignLeft | Qt::AlignVCenter, lbl);
                painter.drawText(r, Qt::AlignRight | Qt::AlignVCenter, val);
            } else {
                painter.drawText(r, Qt::AlignLeft | Qt::AlignVCenter, combined);
            }
        } else {
            int align = Qt::AlignLeft | Qt::AlignVCenter;
            if (il.align == TextAlignment::Right) {
                align = Qt::AlignRight | Qt::AlignVCenter;
            } else if (il.align == TextAlignment::Center) {
                align = Qt::AlignHCenter | Qt::AlignVCenter;
            }
            painter.drawText(r, align, combined);
        }
        ++color_idx;
    }

    painter.restore();
    (void)box;
}

void SkinPreviewWidget::paintEvent(QPaintEvent* /*event*/) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    // Subtle checkerboard background so transparent skins are clearly visible
    constexpr int kTile = 12;
    for (int y = 0; y < height(); y += kTile) {
        for (int x = 0; x < width(); x += kTile) {
            const bool alt = ((x / kTile) + (y / kTile)) % 2 == 0;
            p.fillRect(x, y, kTile, kTile, alt ? QColor(224, 228, 234) : QColor(204, 210, 218));
        }
    }

    const int sw = std::max(80, skin_.layout_s.width);
    const int sh = std::max(24, skin_.layout_s.height);
    const int lw = std::max(80, skin_.layout_l.width);
    const int lh = std::max(24, skin_.layout_l.height);

    const int gap = 14;
    const int total_h = sh + gap + lh;
    const int start_y = std::max(10, (height() - total_h) / 2);
    const int sx = std::max(10, (width() - sw) / 2);
    const int lx = std::max(10, (width() - lw) / 2);

    DrawLayout(p, skin_.layout_s, bg_s_, QPoint(sx, start_y));
    DrawLayout(p, skin_.layout_l, bg_l_, QPoint(lx, start_y + sh + gap));
}

SkinDialog::SkinDialog(const std::vector<std::filesystem::path>& available_skins,
                       const std::string& current_skin_name,
                       const std::filesystem::path& user_skins_dir,
                       const LanguagePack& lang,
                       QWidget* parent)
    : QDialog(parent), skins_(available_skins), user_skins_dir_(user_skins_dir), lang_(lang) {
    setWindowTitle(QString::fromStdString(lang_.GetClean("TXT_TITLE_SKIN_DLG", "Change Skin")));
    resize(420, 340);

    auto* vbox = new QVBoxLayout(this);

    auto* top_row = new QHBoxLayout();
    top_row->addWidget(new QLabel(
        QString::fromStdString(lang_.GetClean("TXT_SELECT_A_SKIN", "Select a skin")) + ":", this));
    skin_combo_ = new QComboBox(this);
    int select_idx = 0;
    for (std::size_t i = 0; i < skins_.size(); ++i) {
        const std::string name = skins_[i].filename().string();
        skin_combo_->addItem(QString::fromStdString(name), QString::fromStdString(name));
        if (name == current_skin_name) {
            select_idx = static_cast<int>(i);
        }
    }
    top_row->addWidget(skin_combo_, 1);
    vbox->addLayout(top_row);

    auto* preview_box =
        new QGroupBox(QString::fromStdString(lang_.GetClean("TXT_PREVIEW_GROUP_STATIC", "Preview")),
                      this);
    auto* pbox = new QVBoxLayout(preview_box);
    preview_ = new SkinPreviewWidget(preview_box);
    pbox->addWidget(preview_);
    vbox->addWidget(preview_box, 1);

    author_label_ = new QLabel(this);
    vbox->addWidget(author_label_);

    auto* links_row = new QHBoxLayout();
    auto* open_dir_btn = new QPushButton(
        QString::fromStdString(lang_.GetClean("TXT_OPEN_SKIN_DIR", "Open skin directory")), this);
    connect(open_dir_btn, &QPushButton::clicked, this, [this]() {
        std::error_code ec;
        std::filesystem::create_directories(user_skins_dir_, ec);
        QDesktopServices::openUrl(
            QUrl::fromLocalFile(QString::fromStdString(user_skins_dir_.string())));
    });
    auto* more_skins_btn = new QPushButton(
        QString::fromStdString(lang_.GetClean("TXT_DOWNLOAD_MORE_SKIN", "Download more skins")),
        this);
    connect(more_skins_btn, &QPushButton::clicked, this, []() {
        const std::string url = "https://github.com/zhongyang219/TrafficMonitorSkin";
        if (IsSafeExternalUrl(url)) {
            QDesktopServices::openUrl(QUrl(QString::fromStdString(url)));
        }
    });
    links_row->addWidget(open_dir_btn);
    links_row->addWidget(more_skins_btn);
    links_row->addStretch();
    vbox->addLayout(links_row);

    auto* buttons =
        new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    vbox->addWidget(buttons);

    connect(skin_combo_, &QComboBox::currentIndexChanged, this, &SkinDialog::OnSkinIndexChanged);
    if (!skins_.empty()) {
        skin_combo_->setCurrentIndex(select_idx);
        OnSkinIndexChanged(select_idx);
    }
}

void SkinDialog::OnSkinIndexChanged(int index) {
    if (index < 0 || index >= static_cast<int>(skins_.size())) {
        return;
    }
    SkinData skin;
    if (LoadSkinFromDirectory(skins_[static_cast<std::size_t>(index)], skin)) {
        preview_->SetSkin(skin, lang_);
        const QString prefix =
            QString::fromStdString(lang_.GetClean("TXT_SKIN_AUTHOR", "Skin author:"));
        const QString author = skin.author.empty() ? QStringLiteral("Unknown")
                                                   : QString::fromStdString(skin.author);
        author_label_->setText(prefix + " " + author);
    }
}

std::string SkinDialog::SelectedSkinName() const {
    return skin_combo_ ? skin_combo_->currentData().toString().toStdString() : std::string();
}

}  // namespace tm_linux

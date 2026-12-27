#include "snapx/presentation/components/clipboardpreviewwindow.h"

#include "snapx/presentation/styles/thememanager.h"

#include "antd_icons.h"
#include "widgets/button.h"
#include "widgets/scroll_area.h"

#include <QApplication>
#include <QEasingCurve>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPropertyAnimation>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>

namespace snow_shot::presentation {
namespace outlined_icons = adqt::icons::antd::outlined;

namespace {
class ZoomableImageView final : public QLabel {
  public:
    ZoomableImageView(QPixmap fullPixmap, QLabel* metaLabel, QWidget* parent = nullptr)
        : QLabel(parent), m_fullPixmap(std::move(fullPixmap)), m_metaLabel(metaLabel) {
        setAlignment(Qt::AlignCenter);
        setStyleSheet(QStringLiteral("background: #FFFFFF;"));
        updateDisplay();
    }

  protected:
    void wheelEvent(QWheelEvent* event) override {
        if (m_fullPixmap.isNull()) {
            QLabel::wheelEvent(event);
            return;
        }
        const int delta = event->angleDelta().y();
        if (delta == 0) {
            QLabel::wheelEvent(event);
            return;
        }
        const qreal factor = delta > 0 ? 1.15 : (1.0 / 1.15);
        const qreal nextZoom = std::clamp(m_zoom * factor, 0.1, 8.0);
        if (!qFuzzyCompare(nextZoom, m_zoom)) {
            m_zoom = nextZoom;
            updateDisplay();
        }
        event->accept();
    }

  private:
    void updateDisplay() {
        if (m_fullPixmap.isNull()) {
            return;
        }
        const qreal dpr = devicePixelRatioF();
        const QSize targetLogical = m_fullPixmap.size() * m_zoom;
        if (qFuzzyCompare(m_zoom, 1.0)) {
            QPixmap full = m_fullPixmap;
            full.setDevicePixelRatio(1.0);
            setPixmap(full);
            resize(m_fullPixmap.size());
        } else {
            QPixmap scaled = m_fullPixmap.scaled(targetLogical * dpr, Qt::KeepAspectRatio,
                                                 Qt::SmoothTransformation);
            scaled.setDevicePixelRatio(dpr);
            setPixmap(scaled);
            resize(targetLogical);
        }
        if (m_metaLabel) {
            m_metaLabel->setText(QStringLiteral("%1 × %2 px · %3%")
                                     .arg(m_fullPixmap.width())
                                     .arg(m_fullPixmap.height())
                                     .arg(qRound(m_zoom * 100.0)));
        }
    }

    QPixmap m_fullPixmap;
    QLabel* m_metaLabel = nullptr;
    qreal m_zoom = 1.0;
};
} // namespace

ClipboardPreviewWindow::ClipboardPreviewWindow(const storage::ClipboardHistoryRecord& record,
                                               QWidget* parent)
    : QDialog(parent, Qt::Window | Qt::WindowCloseButtonHint | Qt::WindowTitleHint) {
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(record.kind == storage::ClipboardHistoryRecord::Kind::Image
                       ? tr("Image preview")
                       : tr("Text preview"));
    resize(680, 520);
    setMinimumSize(420, 320);

    const auto scheme = styles::ThemeManager::instance().themeColorScheme();
    setStyleSheet(QStringLiteral("QDialog { background: #FFFFFF; }"));
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(16, 14, 16, 14);
    root->setSpacing(12);

    auto* metaLabel = new QLabel(this);
    QFont metaFont = metaLabel->font();
    metaFont.setPixelSize(12);
    metaLabel->setFont(metaFont);
    metaLabel->setStyleSheet(
        QStringLiteral("color: %1; background: transparent;")
            .arg(scheme.map.colorTextSecondary.name(QColor::HexArgb)));

    if (record.kind == storage::ClipboardHistoryRecord::Kind::Image) {
        const QImage img = storage::ClipboardHistoryService::instance().loadImage(record);
        metaLabel->setText(QStringLiteral("%1 × %2 px · 100%")
                               .arg(record.imageSize.width())
                               .arg(record.imageSize.height()));
        root->addWidget(metaLabel);

        auto* scroll = new adqt::widgets::AdScrollArea(this);
        scroll->setWidgetResizable(false);
        scroll->setAlignment(Qt::AlignCenter);
        scroll->setStyleSheet(QStringLiteral("background: #FFFFFF; border: 1px solid %1; border-radius: 6px;")
                                  .arg(scheme.map.colorBorderSecondary.name(QColor::HexArgb)));
        auto* imgLabel = new ZoomableImageView(QPixmap::fromImage(img), metaLabel, scroll);
        scroll->setWidget(imgLabel);
        root->addWidget(scroll, 1);
    } else {
        metaLabel->setText(tr("%1 characters").arg(record.text.size()));
        root->addWidget(metaLabel);

        auto* textEdit = new QPlainTextEdit(this);
        textEdit->setReadOnly(true);
        textEdit->setPlainText(record.text);
        textEdit->setStyleSheet(
            QStringLiteral("QPlainTextEdit { background: #FFFFFF; color: %1; border: 1px solid %2; "
                           "border-radius: 6px; padding: 10px; font-size: 13px; }")
                .arg(scheme.map.colorText.name(QColor::HexArgb),
                     scheme.map.colorBorderSecondary.name(QColor::HexArgb)));
        root->addWidget(textEdit, 1);
    }

    auto* footer = new QHBoxLayout();
    footer->addStretch();
    auto* copyBtn = new adqt::widgets::AdButton(tr("Copy"), this);
    copyBtn->setButtonStyle(adqt::widgets::AdButton::ButtonStyle::Solid);
    copyBtn->setAccentRole(adqt::widgets::AdButton::AccentRole::Primary);
    copyBtn->setIconRef(outlined_icons::Copy());
    connect(copyBtn, &QAbstractButton::clicked, this, [this, id = record.id] {
        storage::ClipboardHistoryService::instance().copyToClipboard(id);
        accept();
    });
    auto* closeBtn = new adqt::widgets::AdButton(tr("Close"), this);
    connect(closeBtn, &QAbstractButton::clicked, this, &QDialog::reject);
    footer->addWidget(copyBtn);
    footer->addWidget(closeBtn);
    root->addLayout(footer);

    setWindowOpacity(0.0);
    auto* fadeIn = new QPropertyAnimation(this, "windowOpacity", this);
    fadeIn->setDuration(150);
    fadeIn->setStartValue(0.0);
    fadeIn->setEndValue(1.0);
    fadeIn->setEasingCurve(QEasingCurve::OutCubic);
    fadeIn->start(QAbstractAnimation::DeleteWhenStopped);
}

} // namespace snow_shot::presentation


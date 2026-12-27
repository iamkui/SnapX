#include "snapx/presentation/components/clipboardexportwindow.h"

#include "snapx/presentation/styles/thememanager.h"

#include "antd_icons.h"
#include "widgets/button.h"
#include "widgets/scroll_area.h"
#include "widgets/segmented.h"
#include "widgets/select.h"

#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPdfWriter>
#include <QPlainTextEdit>
#include <QSpinBox>
#include <QSplitter>
#include <QTextDocument>
#include <QVBoxLayout>

#include <algorithm>

namespace snow_shot::presentation {
namespace outlined_icons = adqt::icons::antd::outlined;

ClipboardExportWindow::ClipboardExportWindow(QVector<storage::ClipboardHistoryRecord> records,
                                             QWidget* parent)
    : QDialog(parent, Qt::Window | Qt::WindowCloseButtonHint | Qt::WindowTitleHint) {
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(tr("Batch export"));
    resize(960, 640);
    setMinimumSize(640, 420);

    for (auto& rec : records) {
        if (rec.kind != storage::ClipboardHistoryRecord::Kind::Urls) {
            m_entries.push_back(std::move(rec));
        }
    }

    const auto scheme = styles::ThemeManager::instance().themeColorScheme();
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(16, 14, 16, 14);
    root->setSpacing(12);

    // Top parameter bar
    auto* topBar = new QHBoxLayout();
    topBar->setSpacing(10);
    m_modeSegmented = new adqt::widgets::AdSegmented(this);
    m_modeSegmented->setOptions({
        {QStringLiteral("long"), tr("Long image")},
        {QStringLiteral("pdf"), tr("PDF")},
        {QStringLiteral("separate"), tr("Separate files")},
    });
    m_modeSegmented->setCurrentValue(QStringLiteral("long"));
    topBar->addWidget(m_modeSegmented);

    topBar->addWidget(new QLabel(tr("Gap"), this));
    m_gapSpin = new QSpinBox(this);
    m_gapSpin->setRange(0, 200);
    m_gapSpin->setValue(16);
    m_gapSpin->setSuffix(QStringLiteral(" px"));
    m_gapSpin->setFixedWidth(96);
    topBar->addWidget(m_gapSpin);

    topBar->addWidget(new QLabel(tr("Margin"), this));
    m_marginSpin = new QSpinBox(this);
    m_marginSpin->setRange(0, 80);
    m_marginSpin->setValue(24);
    m_marginSpin->setSuffix(QStringLiteral(" px"));
    m_marginSpin->setFixedWidth(96);
    topBar->addWidget(m_marginSpin);

    topBar->addWidget(new QLabel(tr("Background"), this));
    m_bgSelect = new adqt::widgets::AdSelect(this);
    m_bgSelect->setOptions({
        {QStringLiteral("white"), tr("White")},
        {QStringLiteral("transparent"), tr("Transparent")},
    });
    m_bgSelect->setCurrentValue(QStringLiteral("white"));
    m_bgSelect->setFixedWidth(110);
    topBar->addWidget(m_bgSelect);
    topBar->addStretch();
    root->addLayout(topBar);

    auto* splitter = new QSplitter(Qt::Horizontal, this);

    // Left: Item order & text rewrite
    auto* leftWidget = new QWidget(splitter);
    auto* leftLayout = new QVBoxLayout(leftWidget);
    leftLayout->setContentsMargins(0, 0, 8, 0);
    leftLayout->setSpacing(8);

    auto* orderBar = new QHBoxLayout();
    auto* upBtn = new adqt::widgets::AdButton(tr("Move up"), leftWidget);
    upBtn->setIconRef(outlined_icons::Up());
    auto* downBtn = new adqt::widgets::AdButton(tr("Move down"), leftWidget);
    downBtn->setIconRef(outlined_icons::Down());
    auto* removeBtn = new adqt::widgets::AdButton(tr("Remove"), leftWidget);
    removeBtn->setIconRef(outlined_icons::Close());
    orderBar->addWidget(upBtn);
    orderBar->addWidget(downBtn);
    orderBar->addWidget(removeBtn);
    orderBar->addStretch();
    leftLayout->addLayout(orderBar);

    m_itemList = new QListWidget(leftWidget);
    m_itemList->setStyleSheet(
        QStringLiteral("QListWidget { border: 1px solid %1; border-radius: 6px; background: %2; }")
            .arg(scheme.map.colorBorderSecondary.name(QColor::HexArgb),
                 scheme.map.colorBgContainer.name(QColor::HexArgb)));
    leftLayout->addWidget(m_itemList, 1);

    auto* editHeader = new QHBoxLayout();
    editHeader->addWidget(new QLabel(tr("Edit text (export only)"), leftWidget));
    editHeader->addStretch();
    m_restoreTextBtn = new adqt::widgets::AdButton(tr("Restore"), leftWidget);
    m_restoreTextBtn->setButtonStyle(adqt::widgets::AdButton::ButtonStyle::Text);
    m_restoreTextBtn->setEnabled(false);
    editHeader->addWidget(m_restoreTextBtn);
    leftLayout->addLayout(editHeader);

    m_textEditor = new QPlainTextEdit(leftWidget);
    m_textEditor->setMaximumHeight(130);
    m_textEditor->setEnabled(false);
    leftLayout->addWidget(m_textEditor);

    // Right: Live preview
    auto* rightWidget = new QWidget(splitter);
    auto* rightLayout = new QVBoxLayout(rightWidget);
    rightLayout->setContentsMargins(8, 0, 0, 0);
    rightLayout->setSpacing(8);

    auto* previewScroll = new adqt::widgets::AdScrollArea(rightWidget);
    previewScroll->setWidgetResizable(true);
    m_previewLabel = new QLabel(previewScroll);
    m_previewLabel->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    previewScroll->setWidget(m_previewLabel);
    rightLayout->addWidget(previewScroll, 1);

    splitter->addWidget(leftWidget);
    splitter->addWidget(rightWidget);
    splitter->setStretchFactor(0, 2);
    splitter->setStretchFactor(1, 3);
    root->addWidget(splitter, 1);

    // Footer
    auto* footer = new QHBoxLayout();
    m_statusLabel = new QLabel(this);
    m_statusLabel->setStyleSheet(
        QStringLiteral("color: %1;").arg(scheme.map.colorTextSecondary.name(QColor::HexArgb)));
    footer->addWidget(m_statusLabel);
    footer->addStretch();

    auto* cancelBtn = new adqt::widgets::AdButton(tr("Close"), this);
    connect(cancelBtn, &QAbstractButton::clicked, this, &QDialog::reject);
    m_exportBtn = new adqt::widgets::AdButton(tr("Export"), this);
    m_exportBtn->setButtonStyle(adqt::widgets::AdButton::ButtonStyle::Solid);
    m_exportBtn->setAccentRole(adqt::widgets::AdButton::AccentRole::Primary);
    footer->addWidget(cancelBtn);
    footer->addWidget(m_exportBtn);
    root->addLayout(footer);

    connect(m_modeSegmented, &adqt::widgets::AdSegmented::currentValueChanged, this,
            [this](const QVariant& val) {
                const QString s = val.toString();
                m_mode = s == QStringLiteral("pdf")        ? ExportMode::Pdf
                         : s == QStringLiteral("separate") ? ExportMode::SeparateFiles
                                                           : ExportMode::LongImage;
                const bool showComposeParams = m_mode != ExportMode::SeparateFiles;
                m_gapSpin->setEnabled(showComposeParams);
                m_marginSpin->setEnabled(showComposeParams);
                m_bgSelect->setEnabled(m_mode == ExportMode::LongImage);
                updatePreview();
            });
    connect(m_gapSpin, &QSpinBox::valueChanged, this,
            [this](int) { updatePreview(); });
    connect(m_marginSpin, &QSpinBox::valueChanged, this,
            [this](int) { updatePreview(); });
    connect(m_bgSelect, &adqt::widgets::AdSelect::currentValueChanged, this,
            [this](const QVariant&) { updatePreview(); });

    connect(upBtn, &QAbstractButton::clicked, this, [this] {
        const int row = m_itemList->currentRow();
        if (row > 0 && row < m_entries.size()) {
            m_entries.swapItemsAt(row, row - 1);
            rebuildList();
            m_itemList->setCurrentRow(row - 1);
            updatePreview();
        }
    });
    connect(downBtn, &QAbstractButton::clicked, this, [this] {
        const int row = m_itemList->currentRow();
        if (row >= 0 && row + 1 < m_entries.size()) {
            m_entries.swapItemsAt(row, row + 1);
            rebuildList();
            m_itemList->setCurrentRow(row + 1);
            updatePreview();
        }
    });
    connect(removeBtn, &QAbstractButton::clicked, this, [this] {
        const int row = m_itemList->currentRow();
        if (row >= 0 && row < m_entries.size()) {
            m_entries.removeAt(row);
            rebuildList();
            updatePreview();
        }
    });
    connect(m_itemList, &QListWidget::currentRowChanged, this, [this](int row) {
        const bool isText = row >= 0 && row < m_entries.size() &&
                            m_entries.at(row).kind == storage::ClipboardHistoryRecord::Kind::Text;
        m_textEditor->setEnabled(isText);
        m_restoreTextBtn->setEnabled(isText);
        if (isText) {
            const auto& rec = m_entries.at(row);
            const QSignalBlocker blocker(m_textEditor);
            m_textEditor->setPlainText(m_textOverrides.value(rec.id, rec.text));
        } else {
            const QSignalBlocker blocker(m_textEditor);
            m_textEditor->clear();
        }
    });
    connect(m_textEditor, &QPlainTextEdit::textChanged, this, [this] {
        const int row = m_itemList->currentRow();
        if (row >= 0 && row < m_entries.size() &&
            m_entries.at(row).kind == storage::ClipboardHistoryRecord::Kind::Text) {
            m_textOverrides.insert(m_entries.at(row).id, m_textEditor->toPlainText());
            updatePreview();
        }
    });
    connect(m_restoreTextBtn, &QAbstractButton::clicked, this, [this] {
        const int row = m_itemList->currentRow();
        if (row >= 0 && row < m_entries.size()) {
            const auto& rec = m_entries.at(row);
            m_textOverrides.remove(rec.id);
            const QSignalBlocker blocker(m_textEditor);
            m_textEditor->setPlainText(rec.text);
            updatePreview();
        }
    });
    connect(m_exportBtn, &QAbstractButton::clicked, this, &ClipboardExportWindow::exportResult);

    rebuildList();
    if (!m_entries.isEmpty()) {
        m_itemList->setCurrentRow(0);
    }
    updatePreview();
}

void ClipboardExportWindow::rebuildList() {
    m_itemList->clear();
    for (int i = 0; i < m_entries.size(); ++i) {
        const auto& rec = m_entries.at(i);
        QString label;
        if (rec.kind == storage::ClipboardHistoryRecord::Kind::Image) {
            label = QStringLiteral("[%1] %2 (%3×%4)")
                        .arg(i + 1)
                        .arg(tr("Image"))
                        .arg(rec.imageSize.width())
                        .arg(rec.imageSize.height());
        } else {
            QString snippet = m_textOverrides.value(rec.id, rec.text).simplified();
            if (snippet.size() > 40) {
                snippet = snippet.left(40) + QStringLiteral("...");
            }
            label = QStringLiteral("[%1] %2").arg(i + 1).arg(snippet);
        }
        m_itemList->addItem(label);
    }
    m_exportBtn->setEnabled(!m_entries.isEmpty());
}

QImage ClipboardExportWindow::renderLongImage(int gapPx, int marginPx, bool whiteBg) const {
    if (m_entries.isEmpty()) {
        return {};
    }
    constexpr int kCanvasWidth = 840;
    const int contentWidth = std::max(200, kCanvasWidth - marginPx * 2);

    struct Block {
        bool isImage = false;
        QImage image;
        QString text;
        int height = 0;
    };
    QVector<Block> blocks;
    int totalHeight = marginPx * 2;
    QFont textFont = font();
    textFont.setPixelSize(15);

    for (int i = 0; i < m_entries.size(); ++i) {
        const auto& rec = m_entries.at(i);
        Block b;
        if (rec.kind == storage::ClipboardHistoryRecord::Kind::Image) {
            b.isImage = true;
            b.image = storage::ClipboardHistoryService::instance().loadImage(rec);
            if (!b.image.isNull()) {
                if (b.image.width() > contentWidth) {
                    b.image = b.image.scaledToWidth(contentWidth, Qt::SmoothTransformation);
                }
                b.height = b.image.height();
            }
        } else {
            b.text = m_textOverrides.value(rec.id, rec.text);
            QTextDocument doc;
            doc.setDefaultFont(textFont);
            doc.setTextWidth(contentWidth);
            doc.setPlainText(b.text);
            b.height = std::max(24, qCeil(doc.size().height()));
        }
        if (b.height > 0) {
            if (!blocks.isEmpty()) {
                totalHeight += gapPx;
            }
            totalHeight += b.height;
            blocks.push_back(std::move(b));
        }
    }
    if (blocks.isEmpty()) {
        return {};
    }
    totalHeight = std::min(totalHeight, 16384);
    QImage canvas(kCanvasWidth, totalHeight, QImage::Format_ARGB32_Premultiplied);
    canvas.fill(whiteBg ? Qt::white : Qt::transparent);

    QPainter painter(&canvas);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    int y = marginPx;
    for (const Block& b : blocks) {
        if (b.isImage) {
            const int x = marginPx + (contentWidth - b.image.width()) / 2;
            painter.drawImage(x, y, b.image);
        } else {
            QTextDocument doc;
            doc.setDefaultFont(textFont);
            doc.setTextWidth(contentWidth);
            doc.setPlainText(b.text);
            painter.save();
            painter.translate(marginPx, y);
            doc.drawContents(&painter);
            painter.restore();
        }
        y += b.height + gapPx;
    }
    return canvas;
}

void ClipboardExportWindow::updatePreview() {
    m_statusLabel->setText(tr("%1 items selected").arg(m_entries.size()));
    if (m_entries.isEmpty()) {
        m_previewLabel->clear();
        m_previewLabel->setText(tr("No items to export"));
        return;
    }
    if (m_mode == ExportMode::SeparateFiles) {
        m_previewLabel->setPixmap({});
        m_previewLabel->setText(
            tr("Each item will be saved separately (.png for images, .txt for text)."));
        return;
    }
    const bool whiteBg =
        m_mode == ExportMode::Pdf || m_bgSelect->currentValue().toString() != QStringLiteral("transparent");
    const QImage composed = renderLongImage(m_gapSpin->value(), m_marginSpin->value(), whiteBg);
    if (composed.isNull()) {
        m_previewLabel->setText(tr("Nothing to preview"));
        return;
    }
    const int maxW = std::max(280, m_previewLabel->parentWidget()->width() - 24);
    const QPixmap pix =
        QPixmap::fromImage(composed).scaledToWidth(std::min(maxW, composed.width()), Qt::SmoothTransformation);
    m_previewLabel->setPixmap(pix);
    m_statusLabel->setText(
        tr("%1 items · %2 × %3 px").arg(m_entries.size()).arg(composed.width()).arg(composed.height()));
}

void ClipboardExportWindow::exportResult() {
    if (m_entries.isEmpty()) {
        return;
    }
    if (m_mode == ExportMode::LongImage) {
        const QString file = QFileDialog::getSaveFileName(
            this, tr("Export long image"), QStringLiteral("clipboard-export.png"),
            tr("PNG image (*.png)"));
        if (file.isEmpty()) {
            return;
        }
        const bool whiteBg = m_bgSelect->currentValue().toString() != QStringLiteral("transparent");
        const QImage img = renderLongImage(m_gapSpin->value(), m_marginSpin->value(), whiteBg);
        if (!img.isNull() && img.save(file, "PNG")) {
            accept();
        }
        return;
    }
    if (m_mode == ExportMode::Pdf) {
        const QString file = QFileDialog::getSaveFileName(
            this, tr("Export PDF"), QStringLiteral("clipboard-export.pdf"),
            tr("PDF document (*.pdf)"));
        if (file.isEmpty()) {
            return;
        }
        const QImage img = renderLongImage(m_gapSpin->value(), m_marginSpin->value(), true);
        if (img.isNull()) {
            return;
        }
        QPdfWriter writer(file);
        writer.setPageSize(QPageSize(QPageSize::A4));
        writer.setResolution(150);
        QPainter painter(&writer);
        const QRect pageRect = painter.viewport();
        const QSize scaled = img.size().scaled(pageRect.size(), Qt::KeepAspectRatio);
        painter.drawImage(QRect(QPoint((pageRect.width() - scaled.width()) / 2, 0), scaled), img);
        painter.end();
        accept();
        return;
    }
    const QString dirPath = QFileDialog::getExistingDirectory(this, tr("Select export folder"));
    if (dirPath.isEmpty()) {
        return;
    }
    const QDir dir(dirPath);
    for (int i = 0; i < m_entries.size(); ++i) {
        const auto& rec = m_entries.at(i);
        if (rec.kind == storage::ClipboardHistoryRecord::Kind::Image) {
            const QImage img = storage::ClipboardHistoryService::instance().loadImage(rec);
            if (!img.isNull()) {
                img.save(dir.filePath(QStringLiteral("item-%1.png").arg(i + 1)), "PNG");
            }
        } else {
            QFile f(dir.filePath(QStringLiteral("item-%1.txt").arg(i + 1)));
            if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
                f.write(m_textOverrides.value(rec.id, rec.text).toUtf8());
            }
        }
    }
    accept();
}

} // namespace snow_shot::presentation


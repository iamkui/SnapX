#ifndef SNAPX_PRESENTATION_COMPONENTS_CLIPBOARDEXPORTWINDOW_H
#define SNAPX_PRESENTATION_COMPONENTS_CLIPBOARDEXPORTWINDOW_H

#include "snapx/storage/clipboardhistoryservice.h"

#include <QDialog>
#include <QHash>
#include <QVector>

class QLabel;
class QListWidget;
class QPlainTextEdit;
class QSpinBox;
namespace adqt::widgets {
class AdButton;
class AdSegmented;
class AdSelect;
} // namespace adqt::widgets

namespace snow_shot::presentation {

class ClipboardExportWindow final : public QDialog {
    Q_OBJECT

  public:
    explicit ClipboardExportWindow(QVector<storage::ClipboardHistoryRecord> records,
                                   QWidget* parent = nullptr);

  private:
    enum class ExportMode {
        LongImage,
        Pdf,
        SeparateFiles,
    };

    void rebuildList();
    void updatePreview();
    void exportResult();
    [[nodiscard]] QImage renderLongImage(int gapPx, int marginPx, bool whiteBg) const;

    QVector<storage::ClipboardHistoryRecord> m_entries;
    QHash<QString, QString> m_textOverrides;
    ExportMode m_mode = ExportMode::LongImage;

    QListWidget* m_itemList = nullptr;
    QPlainTextEdit* m_textEditor = nullptr;
    adqt::widgets::AdButton* m_restoreTextBtn = nullptr;
    adqt::widgets::AdSegmented* m_modeSegmented = nullptr;
    adqt::widgets::AdSelect* m_bgSelect = nullptr;
    QSpinBox* m_gapSpin = nullptr;
    QSpinBox* m_marginSpin = nullptr;
    QLabel* m_previewLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
    adqt::widgets::AdButton* m_exportBtn = nullptr;
};

} // namespace snow_shot::presentation

#endif // SNAPX_PRESENTATION_COMPONENTS_CLIPBOARDEXPORTWINDOW_H


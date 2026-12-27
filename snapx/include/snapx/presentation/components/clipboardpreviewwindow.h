#ifndef SNAPX_PRESENTATION_COMPONENTS_CLIPBOARDPREVIEWWINDOW_H
#define SNAPX_PRESENTATION_COMPONENTS_CLIPBOARDPREVIEWWINDOW_H

#include "snapx/storage/clipboardhistoryservice.h"

#include <QDialog>

namespace snow_shot::presentation {

class ClipboardPreviewWindow final : public QDialog {
    Q_OBJECT

  public:
    explicit ClipboardPreviewWindow(const storage::ClipboardHistoryRecord& record,
                                    QWidget* parent = nullptr);
};

} // namespace snow_shot::presentation

#endif // SNAPX_PRESENTATION_COMPONENTS_CLIPBOARDPREVIEWWINDOW_H


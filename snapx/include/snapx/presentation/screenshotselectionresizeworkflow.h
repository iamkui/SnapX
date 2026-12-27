#ifndef SNAPX_PRESENTATION_SCREENSHOTSELECTIONRESIZEWORKFLOW_H
#define SNAPX_PRESENTATION_SCREENSHOTSELECTIONRESIZEWORKFLOW_H

#include "snapx/presentation/screenshotselectioneditworkflowports.h"
#include "snapx/presentation/screenshotselectionparams.h"

#include <QCoreApplication>

class QObject;
class ScreenshotSelectionSettingsStore;

class ScreenshotSelectionResizeWorkflow final {
    Q_DECLARE_TR_FUNCTIONS(ScreenshotSelectionResizeWorkflow)

  public:
    using ApplySelectionCallback = ScreenshotApplySelectionCallback;

    explicit ScreenshotSelectionResizeWorkflow(ScreenshotSelectionSettingsStore& settingsStore);

    [[nodiscard]] bool open(QObject* modalParent, const ScreenshotSelectionResizeRequest& request,
                            ApplySelectionCallback applySelection) const;

  private:
    ScreenshotSelectionSettingsStore& m_settingsStore;
};

#endif // SNAPX_PRESENTATION_SCREENSHOTSELECTIONRESIZEWORKFLOW_H

#ifndef SNAPX_PRESENTATION_SCREENSHOTSELECTIONEXPORTWORKFLOW_H
#define SNAPX_PRESENTATION_SCREENSHOTSELECTIONEXPORTWORKFLOW_H

#include "snapx/presentation/screenshotgeometry.h"
#include "snapx/presentation/screenshotselectionexportworkflowports.h"
#include "snapx/presentation/screenshotselectionparams.h"
#include "snapx/presentation/screenshottypes.h"

#include <QRect>

#include <functional>

class QObject;
class ScreenshotSelectionModel;
struct ScreenshotCaptureState;

struct ScreenshotSelectionExportWorkflowContext {
    ScreenshotCaptureState& captureState;
    const ScreenshotGeometryMapper& geometry;
    ScreenshotSelectionModel& selection;
    ScreenshotSelectionImageComposerPort& imageComposer;
    ScreenshotSelectionExportDestinationPort& destination;
    QObject& callbackContext;
    std::function<ScreenshotRecognitionResults()> cachedRecognitionResults;
};

class ScreenshotSelectionExportWorkflow final {
  public:
    explicit ScreenshotSelectionExportWorkflow(ScreenshotSelectionExportWorkflowContext context);

    using Completion = std::function<void(bool, QImage)>;
    using CopyCompletion = std::function<void(bool, QImage)>;
    using ResultValidator = std::function<bool()>;

    [[nodiscard]] bool copySelectionToClipboard(ResultValidator validator,
                                                CopyCompletion completion,
                                                quint64 publicationId = 0);
    [[nodiscard]] bool pinSelectionToScreen(ResultValidator validator, Completion completion);

  private:
    ScreenshotSelectionExportWorkflowContext m_context;
};

#endif // SNAPX_PRESENTATION_SCREENSHOTSELECTIONEXPORTWORKFLOW_H

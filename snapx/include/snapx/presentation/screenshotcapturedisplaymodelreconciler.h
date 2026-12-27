#ifndef SNAPX_PRESENTATION_SCREENSHOTCAPTUREDISPLAYMODELRECONCILER_H
#define SNAPX_PRESENTATION_SCREENSHOTCAPTUREDISPLAYMODELRECONCILER_H

#include "snapx/presentation/screenshottypes.h"

#include <QVector>

class ScreenshotDisplaySession;

class ScreenshotCaptureDisplayModelReconciler final {
  public:
    ScreenshotCaptureDisplayModelReconciler() = delete;

    static void applySnapshots(ScreenshotDisplaySession& displaySession,
                               const QVector<CapturedDisplayModel>& snapshots);
    static void clearCaptureMetadata(CapturedDisplayModel& display);
};

#endif // SNAPX_PRESENTATION_SCREENSHOTCAPTUREDISPLAYMODELRECONCILER_H

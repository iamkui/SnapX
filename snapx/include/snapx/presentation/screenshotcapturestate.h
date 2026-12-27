#ifndef SNAPX_PRESENTATION_SCREENSHOTCAPTURESTATE_H
#define SNAPX_PRESENTATION_SCREENSHOTCAPTURESTATE_H

#include "snapx/presentation/screenshottypes.h"

struct ScreenshotCaptureState {
    ScreenshotSessionState sessionState = ScreenshotSessionState::IdleCold;
    quint64 sessionId = 0;
    bool captureInProgress = false;
    bool layoutDirty = false;
    bool restoreOriginalScreenColors = true;
    bool captureCursor = false;
    bool presentationSuppressed = false;
};

#endif // SNAPX_PRESENTATION_SCREENSHOTCAPTURESTATE_H

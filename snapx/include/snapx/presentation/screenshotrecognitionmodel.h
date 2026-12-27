#ifndef SNAPX_PRESENTATION_SCREENSHOTRECOGNITIONMODEL_H
#define SNAPX_PRESENTATION_SCREENSHOTRECOGNITIONMODEL_H

#include "snapx/network/apiclient.h"

// These selection identities are local preferences, never chat model names.
[[nodiscard]] inline QString screenshotDedicatedRecognitionModelId() {
    return QStringLiteral("dedicated");
}

[[nodiscard]] inline QString screenshotDefaultVisionRecognitionModelId() {
    return QStringLiteral("snow-shot:vision");
}

struct ScreenshotRecognitionModelState {
    QString selection;
    QVector<SnowShotChatModel> models;
    bool loading = false;
    QString error;
    QString effectiveModel;

    [[nodiscard]] bool operator==(const ScreenshotRecognitionModelState&) const = default;
};

#endif // SNAPX_PRESENTATION_SCREENSHOTRECOGNITIONMODEL_H

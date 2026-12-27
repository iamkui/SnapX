#ifndef SNAPX_IMAGE_SCREENSHOTSELECTIONBORDERTYPE_H
#define SNAPX_IMAGE_SCREENSHOTSELECTIONBORDERTYPE_H

#include <QString>

enum class ScreenshotSelectionBorderType { Shadow, Border };

inline QString screenshotSelectionBorderTypeId(ScreenshotSelectionBorderType type) {
    return type == ScreenshotSelectionBorderType::Border ? QStringLiteral("border")
                                                         : QStringLiteral("shadow");
}

#endif // SNAPX_IMAGE_SCREENSHOTSELECTIONBORDERTYPE_H

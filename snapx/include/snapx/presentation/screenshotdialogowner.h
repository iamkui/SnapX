#ifndef SNAPX_PRESENTATION_SCREENSHOTDIALOGOWNER_H
#define SNAPX_PRESENTATION_SCREENSHOTDIALOGOWNER_H

#include "snapx/presentation/screenshotdisplaysession.h"
#include "snapx/presentation/screenshotgeometry.h"

[[nodiscard]] inline ScreenshotOverlayWindow*
screenshotSelectionDialogOwner(const ScreenshotDisplaySession& displays,
                               const ScreenshotGeometryMapper& geometry, const QRectF& selection,
                               ScreenshotOverlayWindow* keyboardOwner) {
    if (!selection.isEmpty()) {
        const auto* display = geometry.displayForCanvasRect(displays, selection);
        if (auto* overlay = displays.overlayForDisplay(display)) {
            return overlay;
        }
    }
    return keyboardOwner;
}

#endif // SNAPX_PRESENTATION_SCREENSHOTDIALOGOWNER_H

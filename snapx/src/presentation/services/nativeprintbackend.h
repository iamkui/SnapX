#ifndef SNAPX_NATIVEPRINTBACKEND_H
#define SNAPX_NATIVEPRINTBACKEND_H

#include "snapx/presentation/screenshotprintservice.h"

[[nodiscard]] ScreenshotPrintService::Backend screenshotNativePrintBackend(bool legacy);
#ifdef Q_OS_WIN
// Compatibility alias for the Windows legacy Photo Printing Wizard backend.
[[nodiscard]] ScreenshotPrintService::Backend screenshotClassicWindowsPrintBackend();
#endif

#endif

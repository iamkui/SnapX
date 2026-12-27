#ifndef SNAPX_WINDOWS_NATIVEPRINTDIALOG_H
#define SNAPX_WINDOWS_NATIVEPRINTDIALOG_H

#include "snapx/presentation/screenshotprintservice.h"

#include <qt_windows.h>
#include <objbase.h>

// Replace only wizard activation for deterministic tests without UI or printer jobs.
struct ScreenshotWindowsPrintDialogApi {
    decltype(&CoCreateInstance) create = &CoCreateInstance;
};

[[nodiscard]] ScreenshotPrintService::Backend
screenshotLegacyWindowsPrintBackend(ScreenshotWindowsPrintDialogApi api = {});

#endif

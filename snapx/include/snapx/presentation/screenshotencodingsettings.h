#ifndef SNAPX_PRESENTATION_SCREENSHOTENCODINGSETTINGS_H
#define SNAPX_PRESENTATION_SCREENSHOTENCODINGSETTINGS_H

#include "snapx/presentation/screenshotimagefileservice.h"
#include "snapx/storage/settingsadapters.h"

namespace snow_shot::presentation {
// Snapshot at the output request boundary; asynchronous exports own this value.
[[nodiscard]] inline ScreenshotImageEncodingOptions
screenshotEncodingOptions(const storage::ScreenshotSettings& settings) {
    return {settings.imageQuality(),
            ScreenshotImageFileService::compressionLevelForKey(settings.compressionLevel())};
}
} // namespace snow_shot::presentation

#endif // SNAPX_PRESENTATION_SCREENSHOTENCODINGSETTINGS_H

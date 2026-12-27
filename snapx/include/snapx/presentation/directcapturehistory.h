#ifndef SNAPX_PRESENTATION_DIRECTCAPTUREHISTORY_H
#define SNAPX_PRESENTATION_DIRECTCAPTUREHISTORY_H

#include "snapx/presentation/directcaptureworkflow.h"
#include "snapx/storage/capturehistorytypes.h"

namespace snow_shot::presentation {
[[nodiscard]] storage::CaptureHistoryDraft
directCaptureHistoryDraft(const DirectCaptureRequest& request, const DirectCaptureFrame& frame,
                          std::optional<storage::PreparedPngImage> png = {});
}
#endif

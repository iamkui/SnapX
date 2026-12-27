#ifndef SNAPX_PRESENTATION_DIRECTCAPTURENATIVE_H
#define SNAPX_PRESENTATION_DIRECTCAPTURENATIVE_H
#include "snapx/presentation/directcaptureworkflow.h"
namespace snow_shot::presentation {
[[nodiscard]] DirectCaptureFrame captureDirectTarget(const DirectCaptureRequest& request);
}
#endif

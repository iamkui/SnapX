#ifndef SNAPX_PLATFORM_WINDOWCAPTUREEXCLUSION_H
#define SNAPX_PLATFORM_WINDOWCAPTUREEXCLUSION_H

#include <QWidget>

#include <cstdint>
#include <optional>

namespace snow_shot::platform {

[[nodiscard]] bool setWindowExcludedFromCapture(QWidget* window, bool excluded);
[[nodiscard]] std::optional<std::uint32_t> captureWindowId(QWidget* window);

} // namespace snow_shot::platform

#endif // SNAPX_PLATFORM_WINDOWCAPTUREEXCLUSION_H

#pragma once

#include "draw_engine_qt/canvas_types.h"
#include "snapx/presentation/screenshotinteractionstate.h"
#include <array>
#include <optional>

namespace snow_shot::presentation {
struct ScreenshotCanvasActiveToolDescriptor {
    SnowCanvasTool canvasTool;
    ScreenshotActiveTool activeTool;
};
#define SNAPX_CANVAS_TOOL(signal, appTool, canvasTool)                                         \
    ScreenshotCanvasActiveToolDescriptor{SnowCanvasTool::canvasTool, ScreenshotActiveTool::appTool},
inline constexpr std::array screenshotCanvasActiveTools{
#include "snapx/presentation/screenshotcanvastools.inc"
};
#undef SNAPX_CANVAS_TOOL

[[nodiscard]] inline std::optional<ScreenshotActiveTool>
activeToolForCanvasTool(SnowCanvasTool tool) {
    for (const auto& descriptor : screenshotCanvasActiveTools) {
        if (descriptor.canvasTool == tool)
            return descriptor.activeTool;
    }
    return std::nullopt;
}
} // namespace snow_shot::presentation

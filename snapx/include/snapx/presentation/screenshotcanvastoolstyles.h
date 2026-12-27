#ifndef SNAPX_PRESENTATION_SCREENSHOTCANVASTOOLSTYLES_H
#define SNAPX_PRESENTATION_SCREENSHOTCANVASTOOLSTYLES_H

#include "draw_engine_qt/canvas_style_edit.h"

class SnowCanvasWidget;

namespace snow_shot::presentation {

[[nodiscard]] SnowCanvasStyleDefaults screenshotCanvasToolStyleDefaults();
[[nodiscard]] bool persistScreenshotCanvasToolStyles(const SnowCanvasStyleDefaults& defaults);
[[nodiscard]] bool persistScreenshotCanvasStyleEdit(const SnowCanvasStyleEdit& edit);
void applyScreenshotCanvasToolStyles(SnowCanvasWidget& canvas,
                                     const SnowCanvasStyleDefaults& defaults);

} // namespace snow_shot::presentation

#endif // SNAPX_PRESENTATION_SCREENSHOTCANVASTOOLSTYLES_H

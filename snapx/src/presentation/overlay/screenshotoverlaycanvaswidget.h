#ifndef SNAPX_PRESENTATION_SCREENSHOTOVERLAYCANVASWIDGET_H
#define SNAPX_PRESENTATION_SCREENSHOTOVERLAYCANVASWIDGET_H

#include "draw_engine_qt/canvas_widget.h"

class QPaintEvent;
class SnowCanvasRuntime;

class ScreenshotOverlayCanvasWidget final : public SnowCanvasWidget {
  public:
    explicit ScreenshotOverlayCanvasWidget(SnowCanvasRuntime& runtime, QWidget* parent = nullptr);

  protected:
    void paintEvent(QPaintEvent* event) override;
};

#endif // SNAPX_PRESENTATION_SCREENSHOTOVERLAYCANVASWIDGET_H

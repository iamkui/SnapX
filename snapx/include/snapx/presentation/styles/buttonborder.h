#ifndef SNAPX_PRESENTATION_STYLES_BUTTONBORDER_H
#define SNAPX_PRESENTATION_STYLES_BUTTONBORDER_H

#include <QColor>
#include <QSize>

class QPainter;

namespace snow_shot::presentation::styles {
enum class BorderPattern {
    Solid,
    Dashed,
};

struct ButtonBorderSpec {
    QColor color;
    int width = 1;
    int radius = 0;
    BorderPattern pattern = BorderPattern::Solid;
};

void drawButtonBorder(QPainter* painter, const QSize& logicalSize, const ButtonBorderSpec& spec);
} // namespace snow_shot::presentation::styles

#endif // SNAPX_PRESENTATION_STYLES_BUTTONBORDER_H

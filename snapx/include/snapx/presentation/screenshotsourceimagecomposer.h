#ifndef SNAPX_PRESENTATION_SCREENSHOTSOURCEIMAGECOMPOSER_H
#define SNAPX_PRESENTATION_SCREENSHOTSOURCEIMAGECOMPOSER_H

#include <QImage>
#include <QRect>

class ScreenshotDisplaySession;

[[nodiscard]] QImage
composeScreenshotSourceSelection(const ScreenshotDisplaySession& displaySession,
                                 const QRect& selection);

#endif // SNAPX_PRESENTATION_SCREENSHOTSOURCEIMAGECOMPOSER_H

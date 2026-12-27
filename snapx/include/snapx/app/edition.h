#ifndef SNAPX_APP_EDITION_H
#define SNAPX_APP_EDITION_H

#include <QCoreApplication>
#include <QString>

#ifndef SNAPX_EDITION_MINI
#define SNAPX_EDITION_MINI 0
#endif
#ifndef SNAPX_ENABLE_QR_RECOGNITION
#define SNAPX_ENABLE_QR_RECOGNITION (!SNAPX_EDITION_MINI)
#endif
#ifndef SNAPX_ENABLE_DOCUMENT_RECOGNITION
#define SNAPX_ENABLE_DOCUMENT_RECOGNITION 0
#endif
#ifndef SNAPX_ENABLE_TABLE_RECOGNITION
#define SNAPX_ENABLE_TABLE_RECOGNITION (!SNAPX_EDITION_MINI)
#endif
#ifndef SNAPX_ENABLE_IMAGE_CONVERSION
#define SNAPX_ENABLE_IMAGE_CONVERSION 0
#endif
#ifndef SNAPX_ENABLE_LATEX_RECOGNITION
#define SNAPX_ENABLE_LATEX_RECOGNITION 0
#endif
#ifndef SNAPX_ENABLE_TEXT_TRANSLATION
#define SNAPX_ENABLE_TEXT_TRANSLATION (!SNAPX_EDITION_MINI)
#endif
#ifndef SNAPX_ENABLE_API_CONFIGURATION
#define SNAPX_ENABLE_API_CONFIGURATION (!SNAPX_EDITION_MINI)
#endif
#ifndef SNAPX_ENABLE_EXTENDED_FEATURES
#define SNAPX_ENABLE_EXTENDED_FEATURES (!SNAPX_EDITION_MINI)
#endif

namespace snow_shot::app::edition {
inline constexpr bool isMini = SNAPX_EDITION_MINI != 0;
inline constexpr bool qrRecognition = SNAPX_ENABLE_QR_RECOGNITION != 0;
inline constexpr bool documentRecognition = SNAPX_ENABLE_DOCUMENT_RECOGNITION != 0;
inline constexpr bool tableRecognition = SNAPX_ENABLE_TABLE_RECOGNITION != 0;
inline constexpr bool imageConversion = SNAPX_ENABLE_IMAGE_CONVERSION != 0;
inline constexpr bool latexRecognition = SNAPX_ENABLE_LATEX_RECOGNITION != 0;
inline constexpr bool textTranslation = SNAPX_ENABLE_TEXT_TRANSLATION != 0;
inline constexpr bool apiConfiguration = SNAPX_ENABLE_API_CONFIGURATION != 0;
inline constexpr bool extendedFeatures = SNAPX_ENABLE_EXTENDED_FEATURES != 0;

[[nodiscard]] inline QString productName() {
    return isMini ? QStringLiteral("SnapX Mini") : QStringLiteral("SnapX");
}
[[nodiscard]] inline QString applicationName() {
    return isMini ? QStringLiteral("snapx_mini") : QStringLiteral("snapx");
}
[[nodiscard]] inline QString registryName() {
    return isMini ? QStringLiteral("SnapXMini") : QStringLiteral("SnapX");
}
[[nodiscard]] inline QString executableName() {
#ifdef Q_OS_WIN
    return applicationName() + QStringLiteral(".exe");
#else
    return applicationName();
#endif
}
[[nodiscard]] inline QString productId() {
    return isMini ? QStringLiteral("snapx-mini") : QStringLiteral("snapx");
}
[[nodiscard]] inline QString portableMarkerName() {
    return isMini ? QStringLiteral("__mini_data_directory") : QStringLiteral("__data_directory");
}
[[nodiscard]] inline QString updaterName() {
#ifdef Q_OS_WIN
    return productId() + QStringLiteral("-updater.exe");
#else
    return productId() + QStringLiteral("-updater");
#endif
}
[[nodiscard]] inline QString mcpName() {
#ifdef Q_OS_WIN
    return productId() + QStringLiteral("-mcp.exe");
#else
    return productId() + QStringLiteral("-mcp");
#endif
}
[[nodiscard]] inline QString bundleId() {
    return QStringLiteral("com.snapx.") + applicationName();
}
} // namespace snow_shot::app::edition

#endif // SNAPX_APP_EDITION_H

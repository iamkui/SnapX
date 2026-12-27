#ifndef SNAPX_APP_EDITIONFEATURES_H
#define SNAPX_APP_EDITIONFEATURES_H

#include "snapx/app/edition.h"

#include <QString>

namespace snow_shot::app {
[[nodiscard]] inline bool editionActionToolAvailable(const QString& id) {
    if (id == QStringLiteral("pin-window-to-screen")) {
        return false;
    }
    if (id == QStringLiteral("airdrop")) {
#ifdef Q_OS_MACOS
        return true;
#else
        return false;
#endif
    }
    if (id == QStringLiteral("barcode-recognition"))
        return edition::qrRecognition;
    if (id == QStringLiteral("document-recognition"))
        return edition::documentRecognition;
    if (id == QStringLiteral("table-recognition"))
        return edition::tableRecognition;
    if (id == QStringLiteral("latex-recognition"))
        return edition::latexRecognition;
    if (id == QStringLiteral("convert-to-markdown") || id == QStringLiteral("convert-to-html"))
        return edition::imageConversion;
    if (id == QStringLiteral("text-translation"))
        return edition::textTranslation;
    return true;
}

[[nodiscard]] inline bool editionRecognitionModeAvailable(int mode) {
    switch (mode) {
    case 0:
        return true;
    case 1:
        return edition::tableRecognition;
    case 2:
        return edition::qrRecognition;
    case 3:
    case 4:
        return edition::imageConversion;
    case 5:
        return edition::latexRecognition;
    case 6:
        return edition::documentRecognition;
    default:
        return false;
    }
}

[[nodiscard]] inline bool editionConfigurationKeyAvailable(const QString& key) {
    if constexpr (!edition::apiConfiguration) {
        if (key.startsWith(QStringLiteral("api_configuration/")))
            return false;
    }
    if constexpr (!edition::extendedFeatures) {
        if (key.startsWith(QStringLiteral("extended_features/")))
            return false;
    }
    if constexpr (!edition::textTranslation) {
        if (key == QStringLiteral("interface/translation_window_size") ||
            key.startsWith(QStringLiteral("screenshot_translation/")) ||
            key.endsWith(QStringLiteral("/screenshot_translation")) ||
            key.endsWith(QStringLiteral("/translate_selected_text")) ||
            key.endsWith(QStringLiteral("/text_translation")))
            return false;
    }
    if constexpr (!edition::qrRecognition) {
        if (key == QStringLiteral("screenshot/auto_recognize_qr_code") ||
            key.endsWith(QStringLiteral("/qr_code_recognition")))
            return false;
    }
    if constexpr (!edition::tableRecognition) {
        if (key.endsWith(QStringLiteral("/table_recognition")))
            return false;
    }
    if constexpr (!edition::tableRecognition && !edition::qrRecognition) {
        if (key == QStringLiteral("screenshot_toolbar/table_qr_tool"))
            return false;
    }
    if constexpr (!edition::imageConversion) {
        if (key.startsWith(QStringLiteral("screenshot_conversion/")))
            return false;
    }
    return true;
}
} // namespace snow_shot::app

#endif // SNAPX_APP_EDITIONFEATURES_H

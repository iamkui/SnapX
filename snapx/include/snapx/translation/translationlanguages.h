#ifndef SNAPX_TRANSLATION_TRANSLATIONLANGUAGES_H
#define SNAPX_TRANSLATION_TRANSLATIONLANGUAGES_H

#include "snapx/network/apiclient.h"
#include "snapx/translation/translationlanguagecatalog.h"

#include <QLocale>
#include <QCoreApplication>

namespace snow_shot::translation {
[[nodiscard]] QString translationLanguageName(const QString& code);
[[nodiscard]] QString defaultTranslationTargetLanguage(const QLocale& locale);
// Returns an index into the original catalog. Custom vision models also support translation.
[[nodiscard]] int translationModelIndex(const QVector<SnowShotChatModel>& models,
                                        const QString& preferredId);
[[nodiscard]] inline QString translationModelGroup(const SnowShotChatModel& model) {
    return model.translationMode == QStringLiteral("default")
               ? QCoreApplication::translate("TranslationService", "General models")
               : QCoreApplication::translate("TranslationService", "Translation models");
}
} // namespace snow_shot::translation

#endif

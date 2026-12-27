#ifndef SNAPX_PRESENTATION_COMPONENTS_TRANSLATIONSERVICEOPTIONS_H
#define SNAPX_PRESENTATION_COMPONENTS_TRANSLATIONSERVICEOPTIONS_H

#include "snapx/translation/freetranslation.h"
#include "snapx/translation/translationlanguages.h"
#include "widgets/select.h"

#include <QCoreApplication>

namespace snow_shot::presentation {
inline QVector<adqt::widgets::AdSelect::Option>
translationServiceOptions(const QVector<SnowShotChatModel>& models) {
    QVector<adqt::widgets::AdSelect::Option> options;
    options.reserve(models.size());
    for (const auto& model : models) {
        QString label = model.name;
        if (model.id == translation::freeTranslationId)
            label = QCoreApplication::translate("snow_shot::translation::TranslationService",
                                                "Free translation");
        options.append({model.id, label, false, {}});
    }
    return options;
}
} // namespace snow_shot::presentation

#endif

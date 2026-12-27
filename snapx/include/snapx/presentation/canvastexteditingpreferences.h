// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef SNAPX_PRESENTATION_CANVASTEXTEDITINGPREFERENCES_H
#define SNAPX_PRESENTATION_CANVASTEXTEDITINGPREFERENCES_H

#include "snapx/storage/applicationstorage.h"
#include "snapx/storage/settingsadapters.h"
#include "draw_engine_qt/canvas_widget.h"

namespace snow_shot::presentation {

inline void bindCanvasTextEditingPreferences(SnowCanvasWidget& canvas) {
    auto& applicationStorage = storage::ApplicationStorage::instance();
    if (!applicationStorage.isInitialized()) {
        return;
    }
    canvas.setDeleteTextAfterCursor(storage::DrawingSettings().deleteTextAfterCursor());
    QObject::connect(&applicationStorage.configuration(),
                     &storage::ConfigurationStore::valueChanged, &canvas,
                     [&canvas](const QString& key, const QJsonValue& value) {
                         if (key == QStringLiteral("drawing/delete_text_after_cursor")) {
                             canvas.setDeleteTextAfterCursor(value.toBool());
                         }
                     });
}

} // namespace snow_shot::presentation

#endif // SNAPX_PRESENTATION_CANVASTEXTEDITINGPREFERENCES_H

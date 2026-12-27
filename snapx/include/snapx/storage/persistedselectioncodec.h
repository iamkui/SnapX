#ifndef SNAPX_STORAGE_PERSISTEDSELECTIONCODEC_H
#define SNAPX_STORAGE_PERSISTEDSELECTIONCODEC_H

#include "snapx/storage/capturehistorytypes.h"

#include <QJsonObject>
#include <QJsonValue>

namespace snow_shot::storage {
struct PersistedSelectionNormalization {
    PersistedSelection value;
    bool valid = false;
    bool changed = false;
};

[[nodiscard]] QJsonObject persistedSelectionToJson(const PersistedSelection& selection);
[[nodiscard]] PersistedSelectionNormalization normalizePersistedSelection(const QJsonValue& value);
} // namespace snow_shot::storage

#endif // SNAPX_STORAGE_PERSISTEDSELECTIONCODEC_H

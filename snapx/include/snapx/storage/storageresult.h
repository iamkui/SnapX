#ifndef SNAPX_STORAGE_STORAGERESULT_H
#define SNAPX_STORAGE_STORAGERESULT_H

#include <QString>

#include <utility>

namespace snow_shot::storage {
struct StorageResult {
    bool success = false;
    QString error;

    [[nodiscard]] static StorageResult ok() {
        return {true, {}};
    }
    [[nodiscard]] static StorageResult failure(QString message) {
        return {false, std::move(message)};
    }
};
} // namespace snow_shot::storage

#endif // SNAPX_STORAGE_STORAGERESULT_H

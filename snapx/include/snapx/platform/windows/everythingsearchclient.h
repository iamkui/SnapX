#ifndef SNAPX_PLATFORM_WINDOWS_EVERYTHINGSEARCHCLIENT_H
#define SNAPX_PLATFORM_WINDOWS_EVERYTHINGSEARCHCLIENT_H

#include <QDateTime>
#include <QString>
#include <QVector>

namespace snow_shot::platform::windows {

struct EverythingSearchOptions {
    bool matchCase = false;
    bool matchWholeWord = false;
    bool matchPath = false;
    bool regex = false;
    quint32 maxResults = 80;
};

struct EverythingSearchEntry {
    QString name;
    QString directory;
    QString fullPath;
    bool isFolder = false;
    qint64 sizeBytes = -1;
    QDateTime modifiedLocal;
};

struct EverythingSearchResult {
    bool available = false;
    bool succeeded = false;
    quint32 totalItems = 0;
    qint64 elapsedMs = 0;
    QVector<EverythingSearchEntry> entries;
};

class EverythingSearchClient final {
  public:
    [[nodiscard]] static bool isAvailable();
    [[nodiscard]] static EverythingSearchResult search(const QString& query,
                                                       const EverythingSearchOptions& options = {});
};

} // namespace snow_shot::platform::windows

#endif // SNAPX_PLATFORM_WINDOWS_EVERYTHINGSEARCHCLIENT_H

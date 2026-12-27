#ifndef SNAPX_STORAGE_CLIPBOARDHISTORYSERVICE_H
#define SNAPX_STORAGE_CLIPBOARDHISTORYSERVICE_H

#include <QColor>
#include <QDateTime>
#include <QImage>
#include <QMimeData>
#include <QObject>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVector>

namespace snow_shot::storage {

struct ClipboardHistoryRecord {
    enum class Kind {
        Text,
        Image,
        Urls,
    };

    enum class TextSubkind {
        Plain,
        Link,
        Color,
        Path,
    };

    QString id;
    QDateTime createdUtc;
    QDateTime retentionAnchorUtc;
    Kind kind = Kind::Text;
    QString text;
    QString html;
    QStringList urls;
    QSize imageSize;
    QString imageFileName;
    QString contentHash;
    quint64 byteSize = 0;
    bool pinned = false;

    [[nodiscard]] TextSubkind textSubkind() const;
    [[nodiscard]] static QColor parseColorSwatch(const QString& value);
};

class ClipboardHistoryService final : public QObject {
    Q_OBJECT

  public:
    static ClipboardHistoryService& instance();

    void initialize();
    void startMonitoring();
    void stopMonitoring();
    [[nodiscard]] bool isMonitoring() const { return m_monitoring; }
    [[nodiscard]] bool isPaused() const { return m_paused; }
    void setPaused(bool paused);

    [[nodiscard]] QVector<ClipboardHistoryRecord> records() const;
    [[nodiscard]] QImage loadImage(const ClipboardHistoryRecord& record) const;
    [[nodiscard]] QString imageFilePath(const ClipboardHistoryRecord& record) const;

    bool copyToClipboard(const QString& id);
    bool copyMultipleToClipboard(const QVector<QString>& ids);
    [[nodiscard]] QMimeData* createDragMimeData(const QVector<QString>& ids) const;
    bool togglePin(const QString& id);
    bool remove(const QString& id);
    bool removeMany(const QVector<QString>& ids);
    bool clear(bool keepPinned = true);

  signals:
    void historyChanged();
    void pausedChanged(bool paused);

  private:
    explicit ClipboardHistoryService(QObject* parent = nullptr);
    ~ClipboardHistoryService() override = default;

    void handleClipboardChanged();
    void loadFromDisk();
    void saveToDisk() const;
    [[nodiscard]] QString baseDirectory() const;
    [[nodiscard]] QString imagesDirectory() const;
    void sortPinnedFirst();
    void pruneExcess();

    bool m_initialized = false;
    bool m_monitoring = false;
    bool m_paused = false;
    QString m_ignoreNextHash;
    QVector<ClipboardHistoryRecord> m_records;
};

} // namespace snow_shot::storage

#endif // SNAPX_STORAGE_CLIPBOARDHISTORYSERVICE_H

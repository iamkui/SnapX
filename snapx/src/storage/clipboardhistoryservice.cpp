#include "snapx/storage/clipboardhistoryservice.h"

#include "snapx/storage/applicationstorage.h"
#include "snapx/storage/configurationstore.h"

#include <QBuffer>
#include <QClipboard>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

#include <algorithm>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cwchar>
#endif

namespace snow_shot::storage {
namespace {
#ifdef Q_OS_WIN
QString readWindowsClipboardUnicodeText() {
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT)) {
        return {};
    }
    bool opened = false;
    for (int attempt = 0; attempt < 3; ++attempt) {
        if (OpenClipboard(nullptr)) {
            opened = true;
            break;
        }
        Sleep(2);
    }
    if (!opened) {
        return {};
    }
    QString text;
    if (HANDLE handle = GetClipboardData(CF_UNICODETEXT)) {
        const SIZE_T bytes = GlobalSize(handle);
        if (bytes >= sizeof(wchar_t)) {
            if (const auto* ptr = static_cast<const wchar_t*>(GlobalLock(handle))) {
                const size_t maxChars = bytes / sizeof(wchar_t);
                const size_t len = wcsnlen(ptr, maxChars);
                text = QString::fromWCharArray(ptr, static_cast<int>(len));
                GlobalUnlock(handle);
            }
        }
    }
    CloseClipboard();
    return text;
}
#endif

QString safeImageFilePath(const QString& imagesDir, const QString& fileName) {
    if (imagesDir.isEmpty() || fileName.isEmpty() || fileName == QStringLiteral(".") ||
        fileName == QStringLiteral("..") || fileName.contains(QLatin1Char('/')) ||
        fileName.contains(QLatin1Char('\\')) || fileName.contains(QLatin1Char(':')) ||
        QFileInfo(fileName).fileName() != fileName) {
        return {};
    }
    return QDir(imagesDir).filePath(fileName);
}

QString kindToString(ClipboardHistoryRecord::Kind kind) {
    switch (kind) {
    case ClipboardHistoryRecord::Kind::Text:
        return QStringLiteral("text");
    case ClipboardHistoryRecord::Kind::Image:
        return QStringLiteral("image");
    case ClipboardHistoryRecord::Kind::Urls:
        return QStringLiteral("urls");
    }
    return QStringLiteral("text");
}

ClipboardHistoryRecord::Kind stringToKind(const QString& value) {
    if (value == QLatin1String("image")) {
        return ClipboardHistoryRecord::Kind::Image;
    }
    if (value == QLatin1String("urls")) {
        return ClipboardHistoryRecord::Kind::Urls;
    }
    return ClipboardHistoryRecord::Kind::Text;
}

QString sha256Hex(const QByteArray& data) {
    return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
}
} // namespace

QColor ClipboardHistoryRecord::parseColorSwatch(const QString& value) {
    const QString trimmed = value.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > 48) {
        return {};
    }
    if (trimmed.startsWith(QLatin1Char('#'))) {
        const QString hex = trimmed.mid(1);
        if (hex.size() == 3 || hex.size() == 4 || hex.size() == 6 || hex.size() == 8) {
            const QColor c(trimmed);
            if (c.isValid()) {
                return c;
            }
        }
        return {};
    }
    static const QRegularExpression rgbRe(
        QStringLiteral(R"(^rgba?\(\s*(\d{1,3})\s*,\s*(\d{1,3})\s*,\s*(\d{1,3})(?:\s*,\s*([0-9.]+%?))?\s*\)$)"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m = rgbRe.match(trimmed);
    if (m.hasMatch()) {
        const int r = m.captured(1).toInt();
        const int g = m.captured(2).toInt();
        const int b = m.captured(3).toInt();
        if (r <= 255 && g <= 255 && b <= 255) {
            int a = 255;
            const QString alphaStr = m.captured(4);
            if (!alphaStr.isEmpty()) {
                if (alphaStr.endsWith(QLatin1Char('%'))) {
                    a = qRound(std::clamp(alphaStr.chopped(1).toDouble(), 0.0, 100.0) * 2.55);
                } else {
                    const double val = alphaStr.toDouble();
                    a = val <= 1.0 ? qRound(std::clamp(val, 0.0, 1.0) * 255.0)
                                   : std::clamp(qRound(val), 0, 255);
                }
            }
            return QColor(r, g, b, a);
        }
    }
    return {};
}

ClipboardHistoryRecord::TextSubkind ClipboardHistoryRecord::textSubkind() const {
    if (kind != Kind::Text) {
        return TextSubkind::Plain;
    }
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        return TextSubkind::Plain;
    }
    if ((trimmed.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) ||
         trimmed.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)) &&
        !std::any_of(trimmed.cbegin(), trimmed.cend(), [](QChar ch) { return ch.isSpace(); })) {
        return TextSubkind::Link;
    }
    if (parseColorSwatch(trimmed).isValid()) {
        return TextSubkind::Color;
    }
    if (!trimmed.contains(QLatin1Char('\n')) && !trimmed.contains(QLatin1Char('\r'))) {
        const bool winDrive = trimmed.size() >= 3 && trimmed.at(0).isLetter() &&
                              trimmed.at(1) == QLatin1Char(':') &&
                              (trimmed.at(2) == QLatin1Char('\\') || trimmed.at(2) == QLatin1Char('/'));
        const bool uncPath = trimmed.startsWith(QStringLiteral("\\\\"));
        const bool posixPath = trimmed.startsWith(QLatin1Char('/')) && trimmed.size() > 1;
        if (winDrive || uncPath || posixPath) {
            return TextSubkind::Path;
        }
    }
    return TextSubkind::Plain;
}

ClipboardHistoryService& ClipboardHistoryService::instance() {
    static ClipboardHistoryService service;
    return service;
}

ClipboardHistoryService::ClipboardHistoryService(QObject* parent) : QObject(parent) {}

void ClipboardHistoryService::initialize() {
    if (m_initialized) {
        return;
    }
    m_initialized = true;
    auto& storage = ApplicationStorage::instance();
    if (!storage.isInitialized()) {
        static_cast<void>(storage.initialize());
    }
    const QString imagesDir = imagesDirectory();
    if (!imagesDir.isEmpty()) {
        QDir().mkpath(imagesDir);
        loadFromDisk();
    }
    pruneExcess();
    connect(&storage.configuration(), &ConfigurationStore::valueChanged, this,
            [this](const QString& key, const QJsonValue&) {
                if (key.startsWith(QStringLiteral("capture_history/")) ||
                    key.startsWith(QStringLiteral("history/"))) {
                    const int before = m_records.size();
                    pruneExcess();
                    if (m_records.size() != before) {
                        saveToDisk();
                        emit historyChanged();
                    }
                }
            });
}

void ClipboardHistoryService::startMonitoring() {
    initialize();
    if (m_monitoring) {
        return;
    }
    if (QClipboard* clipboard = QGuiApplication::clipboard()) {
        connect(clipboard, &QClipboard::dataChanged, this,
                &ClipboardHistoryService::handleClipboardChanged, Qt::UniqueConnection);
        m_monitoring = true;
        handleClipboardChanged();
    }
}

void ClipboardHistoryService::stopMonitoring() {
    if (!m_monitoring) {
        return;
    }
    if (QClipboard* clipboard = QGuiApplication::clipboard()) {
        disconnect(clipboard, &QClipboard::dataChanged, this,
                   &ClipboardHistoryService::handleClipboardChanged);
    }
    m_monitoring = false;
}

void ClipboardHistoryService::setPaused(bool paused) {
    if (m_paused == paused) {
        return;
    }
    m_paused = paused;
    emit pausedChanged(m_paused);
}

QVector<ClipboardHistoryRecord> ClipboardHistoryService::records() const {
    return m_records;
}

QString ClipboardHistoryService::imageFilePath(const ClipboardHistoryRecord& record) const {
    if (record.kind != ClipboardHistoryRecord::Kind::Image) {
        return {};
    }
    return safeImageFilePath(imagesDirectory(), record.imageFileName);
}

QImage ClipboardHistoryService::loadImage(const ClipboardHistoryRecord& record) const {
    const QString path = imageFilePath(record);
    if (path.isEmpty()) {
        return {};
    }
    QImage image;
    image.load(path, "PNG");
    return image;
}

QMimeData* ClipboardHistoryService::createDragMimeData(const QVector<QString>& ids) const {
    if (ids.isEmpty()) {
        return nullptr;
    }
    QVector<ClipboardHistoryRecord> selected;
    selected.reserve(ids.size());
    for (const QString& id : ids) {
        for (const ClipboardHistoryRecord& rec : m_records) {
            if (rec.id == id) {
                selected.push_back(rec);
                break;
            }
        }
    }
    if (selected.isEmpty()) {
        return nullptr;
    }
    auto* mimeData = new QMimeData();
    if (selected.size() == 1) {
        const ClipboardHistoryRecord& rec = selected.first();
        if (rec.kind == ClipboardHistoryRecord::Kind::Image) {
            const QImage image = loadImage(rec);
            if (!image.isNull()) {
                mimeData->setImageData(image);
            }
            const QString imgPath = imageFilePath(rec);
            if (QFile::exists(imgPath)) {
                mimeData->setUrls({QUrl::fromLocalFile(imgPath)});
            }
        } else if (rec.kind == ClipboardHistoryRecord::Kind::Urls) {
            QList<QUrl> urls;
            for (const QString& u : rec.urls) {
                urls.push_back(QUrl(u));
            }
            mimeData->setUrls(urls);
            if (!rec.text.isEmpty()) {
                mimeData->setText(rec.text);
            }
        } else {
            mimeData->setText(rec.text);
            if (!rec.html.isEmpty()) {
                mimeData->setHtml(rec.html);
            }
        }
        return mimeData;
    }

    QStringList textParts;
    QList<QUrl> urlList;
    for (const ClipboardHistoryRecord& rec : selected) {
        if (rec.kind == ClipboardHistoryRecord::Kind::Text) {
            textParts.push_back(rec.text);
        } else if (rec.kind == ClipboardHistoryRecord::Kind::Image) {
            const QString imgPath = imageFilePath(rec);
            if (QFile::exists(imgPath)) {
                urlList.push_back(QUrl::fromLocalFile(imgPath));
            }
        } else if (rec.kind == ClipboardHistoryRecord::Kind::Urls) {
            for (const QString& u : rec.urls) {
                urlList.push_back(QUrl(u));
            }
            textParts.push_back(rec.text);
        }
    }
    if (!urlList.isEmpty()) {
        mimeData->setUrls(urlList);
    }
    if (!textParts.isEmpty()) {
        mimeData->setText(textParts.join(QLatin1Char('\n')));
    }
    return mimeData;
}

bool ClipboardHistoryService::copyToClipboard(const QString& id) {
    return copyMultipleToClipboard({id});
}

bool ClipboardHistoryService::copyMultipleToClipboard(const QVector<QString>& ids) {
    QClipboard* clipboard = QGuiApplication::clipboard();
    if (!clipboard || ids.isEmpty()) {
        return false;
    }
    QMimeData* mimeData = createDragMimeData(ids);
    if (!mimeData) {
        return false;
    }
    if (ids.size() == 1) {
        for (const ClipboardHistoryRecord& record : m_records) {
            if (record.id == ids.first()) {
                m_ignoreNextHash = record.contentHash;
                break;
            }
        }
    } else if (mimeData->hasText()) {
        m_ignoreNextHash = sha256Hex(QStringLiteral("txt:%1").arg(mimeData->text()).toUtf8());
    }
    clipboard->setMimeData(mimeData);
    return true;
}

bool ClipboardHistoryService::togglePin(const QString& id) {
    for (int i = 0; i < m_records.size(); ++i) {
        if (m_records.at(i).id == id) {
            ClipboardHistoryRecord record = m_records.takeAt(i);
            record.pinned = !record.pinned;
            if (record.pinned) {
                record.retentionAnchorUtc = QDateTime();
                m_records.prepend(std::move(record));
            } else {
                record.retentionAnchorUtc = QDateTime::currentDateTimeUtc();
                int insertPos = 0;
                while (insertPos < m_records.size() && m_records.at(insertPos).pinned) {
                    ++insertPos;
                }
                m_records.insert(insertPos, std::move(record));
                pruneExcess();
            }
            saveToDisk();
            emit historyChanged();
            return true;
        }
    }
    return false;
}

bool ClipboardHistoryService::remove(const QString& id) {
    for (int i = 0; i < m_records.size(); ++i) {
        if (m_records.at(i).id == id) {
            const QString fileName = m_records.at(i).imageFileName;
            m_records.removeAt(i);
            if (const QString imagePath = safeImageFilePath(imagesDirectory(), fileName);
                !imagePath.isEmpty()) {
                QFile::remove(imagePath);
            }
            saveToDisk();
            emit historyChanged();
            return true;
        }
    }
    return false;
}

bool ClipboardHistoryService::removeMany(const QVector<QString>& ids) {
    if (ids.isEmpty()) {
        return false;
    }
    bool changed = false;
    for (int i = m_records.size() - 1; i >= 0; --i) {
        if (ids.contains(m_records.at(i).id)) {
            const QString fileName = m_records.at(i).imageFileName;
            m_records.removeAt(i);
            if (const QString imagePath = safeImageFilePath(imagesDirectory(), fileName);
                !imagePath.isEmpty()) {
                QFile::remove(imagePath);
            }
            changed = true;
        }
    }
    if (changed) {
        saveToDisk();
        emit historyChanged();
    }
    return changed;
}

bool ClipboardHistoryService::clear(bool keepPinned) {
    if (m_records.isEmpty()) {
        return true;
    }
    bool changed = false;
    for (int i = m_records.size() - 1; i >= 0; --i) {
        if (keepPinned && m_records.at(i).pinned) {
            continue;
        }
        const ClipboardHistoryRecord removed = m_records.takeAt(i);
        if (const QString imagePath = safeImageFilePath(imagesDirectory(), removed.imageFileName);
            !imagePath.isEmpty()) {
            QFile::remove(imagePath);
        }
        changed = true;
    }
    if (changed) {
        saveToDisk();
        emit historyChanged();
    }
    return true;
}

void ClipboardHistoryService::handleClipboardChanged() {
    if (m_paused || ApplicationStorage::instance().captureHistoryPolicy().mode ==
                        CaptureHistoryMode::Disabled) {
        return;
    }
    QClipboard* clipboard = QGuiApplication::clipboard();
    if (!clipboard) {
        return;
    }
    const QMimeData* mimeData = clipboard->mimeData();
    if (!mimeData) {
        return;
    }

    ClipboardHistoryRecord entry;
    entry.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    entry.createdUtc = QDateTime::currentDateTimeUtc();

    QByteArray pngBytes;
    if (mimeData->hasImage()) {
        QImage image = qvariant_cast<QImage>(mimeData->imageData());
        if (image.isNull()) {
            image = clipboard->image();
        }
        if (image.isNull()) {
            return;
        }
        QBuffer buffer(&pngBytes);
        buffer.open(QIODevice::WriteOnly);
        if (!image.save(&buffer, "PNG")) {
            return;
        }
        entry.kind = ClipboardHistoryRecord::Kind::Image;
        entry.imageSize = image.size();
        entry.imageFileName = entry.id + QStringLiteral(".png");
        entry.byteSize = static_cast<quint64>(pngBytes.size());
        entry.contentHash = sha256Hex("img:" + pngBytes);
    } else if (mimeData->hasUrls()) {
        const QList<QUrl> urls = mimeData->urls();
        QStringList urlStrings;
        QStringList displayLines;
        for (const QUrl& url : urls) {
            if (!url.isValid()) {
                continue;
            }
            urlStrings.push_back(url.toString());
            displayLines.push_back(url.isLocalFile() ? url.toLocalFile() : url.toString());
        }
        if (urlStrings.isEmpty()) {
            return;
        }
        entry.kind = ClipboardHistoryRecord::Kind::Urls;
        entry.urls = std::move(urlStrings);
        entry.text = displayLines.join(QLatin1Char('\n'));
        entry.byteSize = static_cast<quint64>(entry.text.toUtf8().size());
        entry.contentHash = sha256Hex(QStringLiteral("urls:%1").arg(entry.urls.join(u'|')).toUtf8());
    } else if (mimeData->hasText()) {
        QString text;
#ifdef Q_OS_WIN
        text = readWindowsClipboardUnicodeText();
#endif
        if (text.isEmpty()) {
            text = mimeData->text();
        }
        if (text.isEmpty()) {
            return;
        }
        entry.kind = ClipboardHistoryRecord::Kind::Text;
        entry.text = text;
        entry.byteSize = static_cast<quint64>(text.toUtf8().size());
        if (mimeData->hasHtml()) {
            entry.html = mimeData->html();
        }
        entry.contentHash = sha256Hex(QStringLiteral("txt:%1").arg(text).toUtf8());
    } else {
        return;
    }

    if (!m_ignoreNextHash.isEmpty() && m_ignoreNextHash == entry.contentHash) {
        m_ignoreNextHash.clear();
        return;
    }
    m_ignoreNextHash.clear();

    if (entry.kind == ClipboardHistoryRecord::Kind::Image) {
        const QString imagesDir = imagesDirectory();
        if (imagesDir.isEmpty()) {
            return;
        }
        QDir().mkpath(imagesDir);
        const QString imagePath = QDir(imagesDir).filePath(entry.imageFileName);
        QFile imageFile(imagePath);
        if (!imageFile.open(QIODevice::WriteOnly)) {
            return;
        }
        const qint64 written = imageFile.write(pngBytes);
        const bool flushed = imageFile.flush();
        imageFile.close();
        if (written != pngBytes.size() || !flushed) {
            QFile::remove(imagePath);
            return;
        }
    }

    // Deduplicate: if identical content exists, preserve pinned state and remove old record.
    for (int i = 0; i < m_records.size(); ++i) {
        if (m_records.at(i).contentHash == entry.contentHash) {
            entry.pinned = m_records.at(i).pinned;
            if (!m_records.at(i).imageFileName.isEmpty() && !imagesDirectory().isEmpty()) {
                QFile::remove(QDir(imagesDirectory()).filePath(m_records.at(i).imageFileName));
            }
            m_records.removeAt(i);
            break;
        }
    }

    if (entry.pinned) {
        m_records.prepend(std::move(entry));
    } else {
        int insertPos = 0;
        while (insertPos < m_records.size() && m_records.at(insertPos).pinned) {
            ++insertPos;
        }
        m_records.insert(insertPos, std::move(entry));
    }
    pruneExcess();
    saveToDisk();
    emit historyChanged();
}

void ClipboardHistoryService::sortPinnedFirst() {
    std::stable_partition(m_records.begin(), m_records.end(),
                          [](const ClipboardHistoryRecord& r) { return r.pinned; });
}

void ClipboardHistoryService::pruneExcess() {
    const CaptureHistoryPolicy policy = ApplicationStorage::instance().captureHistoryPolicy();
    if (!policy.keepPermanently) {
        const QDateTime cutoff =
            QDateTime::currentDateTimeUtc().addDays(-std::max(1, policy.retentionDays));
        for (int i = m_records.size() - 1; i >= 0; --i) {
            const ClipboardHistoryRecord& rec = m_records.at(i);
            if (rec.pinned) {
                continue;
            }
            const QDateTime effectiveTime =
                rec.retentionAnchorUtc.isValid() ? rec.retentionAnchorUtc : rec.createdUtc;
            if (effectiveTime.isValid() && effectiveTime < cutoff) {
                const ClipboardHistoryRecord removed = m_records.takeAt(i);
                if (const QString imagePath =
                        safeImageFilePath(imagesDirectory(), removed.imageFileName);
                    !imagePath.isEmpty()) {
                    QFile::remove(imagePath);
                }
            }
        }
    }
    const int maxCount = std::max(1, policy.maxEntries);
    int unpinnedCount = 0;
    for (const auto& rec : m_records) {
        if (!rec.pinned) {
            ++unpinnedCount;
        }
    }
    while (unpinnedCount > maxCount) {
        int removeIdx = m_records.size() - 1;
        while (removeIdx >= 0 && m_records.at(removeIdx).pinned) {
            --removeIdx;
        }
        if (removeIdx < 0) {
            break;
        }
        const ClipboardHistoryRecord removed = m_records.takeAt(removeIdx);
        if (const QString imagePath = safeImageFilePath(imagesDirectory(), removed.imageFileName);
            !imagePath.isEmpty()) {
            QFile::remove(imagePath);
        }
        --unpinnedCount;
    }
}

void ClipboardHistoryService::loadFromDisk() {
    m_records.clear();
    const QString path = QDir(baseDirectory()).filePath(QStringLiteral("records.json"));
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isArray()) {
        return;
    }
    const QJsonArray array = doc.array();
    m_records.reserve(array.size());
    for (const QJsonValue& value : array) {
        if (!value.isObject()) {
            continue;
        }
        const QJsonObject obj = value.toObject();
        ClipboardHistoryRecord record;
        record.id = obj.value(QStringLiteral("id")).toString();
        record.createdUtc =
            QDateTime::fromString(obj.value(QStringLiteral("createdUtc")).toString(), Qt::ISODateWithMs);
        record.kind = stringToKind(obj.value(QStringLiteral("kind")).toString());
        record.text = obj.value(QStringLiteral("text")).toString();
        record.html = obj.value(QStringLiteral("html")).toString();
        const QJsonArray urls = obj.value(QStringLiteral("urls")).toArray();
        for (const QJsonValue& urlVal : urls) {
            record.urls.push_back(urlVal.toString());
        }
        record.imageSize = QSize(obj.value(QStringLiteral("width")).toInt(),
                                 obj.value(QStringLiteral("height")).toInt());
        const QString rawImageFileName = obj.value(QStringLiteral("imageFileName")).toString();
        if (!safeImageFilePath(imagesDirectory(), rawImageFileName).isEmpty()) {
            record.imageFileName = rawImageFileName;
        }
        record.contentHash = obj.value(QStringLiteral("contentHash")).toString();
        record.byteSize = static_cast<quint64>(obj.value(QStringLiteral("byteSize")).toInteger(0));
        if (record.byteSize == 0) {
            if (const QString imagePath = safeImageFilePath(imagesDirectory(), record.imageFileName);
                record.kind == ClipboardHistoryRecord::Kind::Image && !imagePath.isEmpty()) {
                record.byteSize = static_cast<quint64>(QFileInfo(imagePath).size());
            } else {
                record.byteSize = static_cast<quint64>(record.text.toUtf8().size());
            }
        }
        record.pinned = obj.value(QStringLiteral("pinned")).toBool(false);
        if (!record.pinned) {
            const QString anchorStr = obj.value(QStringLiteral("retentionAnchorUtc")).toString();
            if (!anchorStr.isEmpty()) {
                record.retentionAnchorUtc = QDateTime::fromString(anchorStr, Qt::ISODateWithMs);
            }
        }
        if (!record.id.isEmpty()) {
            m_records.push_back(std::move(record));
        }
    }
    sortPinnedFirst();
}

void ClipboardHistoryService::saveToDisk() const {
    const QString dir = baseDirectory();
    if (dir.isEmpty()) {
        return;
    }
    QDir().mkpath(dir);
    QJsonArray array;
    for (const ClipboardHistoryRecord& record : m_records) {
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), record.id);
        obj.insert(QStringLiteral("createdUtc"), record.createdUtc.toString(Qt::ISODateWithMs));
        obj.insert(QStringLiteral("kind"), kindToString(record.kind));
        if (!record.text.isEmpty()) {
            obj.insert(QStringLiteral("text"), record.text);
        }
        if (!record.html.isEmpty()) {
            obj.insert(QStringLiteral("html"), record.html);
        }
        if (!record.urls.isEmpty()) {
            QJsonArray urls;
            for (const QString& u : record.urls) {
                urls.append(u);
            }
            obj.insert(QStringLiteral("urls"), urls);
        }
        if (record.imageSize.isValid()) {
            obj.insert(QStringLiteral("width"), record.imageSize.width());
            obj.insert(QStringLiteral("height"), record.imageSize.height());
        }
        if (!record.imageFileName.isEmpty()) {
            obj.insert(QStringLiteral("imageFileName"), record.imageFileName);
        }
        if (!record.contentHash.isEmpty()) {
            obj.insert(QStringLiteral("contentHash"), record.contentHash);
        }
        if (record.byteSize > 0) {
            obj.insert(QStringLiteral("byteSize"), static_cast<qint64>(record.byteSize));
        }
        if (record.pinned) {
            obj.insert(QStringLiteral("pinned"), true);
        } else if (record.retentionAnchorUtc.isValid()) {
            obj.insert(QStringLiteral("retentionAnchorUtc"),
                       record.retentionAnchorUtc.toString(Qt::ISODateWithMs));
        }
        array.append(obj);
    }
    const QString path = QDir(dir).filePath(QStringLiteral("records.json"));
    const QByteArray payload = QJsonDocument(array).toJson(QJsonDocument::Compact);
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly)) {
        if (file.write(payload) == payload.size()) {
            static_cast<void>(file.commit());
        } else {
            file.cancelWriting();
        }
    }
}

QString ClipboardHistoryService::baseDirectory() const {
    const QString configDir = ApplicationStorage::instance().configurationDirectory();
    if (configDir.isEmpty()) {
        return {};
    }
    return QDir(configDir).filePath(QStringLiteral("clipboard-history"));
}

QString ClipboardHistoryService::imagesDirectory() const {
    const QString dir = baseDirectory();
    if (dir.isEmpty()) {
        return {};
    }
    return QDir(dir).filePath(QStringLiteral("images"));
}

} // namespace snow_shot::storage


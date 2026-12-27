#include "snapx/presentation/styles/uistyleconfig.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileSystemWatcher>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTimer>

#include <algorithm>

namespace snow_shot::presentation::styles {
namespace {
int readInt(const QJsonObject& obj, const QString& key, int fallback, int minVal = 0,
            int maxVal = 2000) {
    if (!obj.contains(key) || !obj.value(key).isDouble()) {
        return fallback;
    }
    return std::clamp(obj.value(key).toInt(fallback), minVal, maxVal);
}

QString readString(const QJsonObject& obj, const QString& key, const QString& fallback) {
    if (!obj.contains(key) || !obj.value(key).isString()) {
        return fallback;
    }
    return obj.value(key).toString();
}

QJsonObject toJson(const UiStyleValues& v) {
    QJsonObject shortcuts;
    shortcuts.insert(QStringLiteral("rowHeight"), v.shortcuts.rowHeight);
    shortcuts.insert(QStringLiteral("rowPaddingHorizontal"), v.shortcuts.rowPaddingHorizontal);
    shortcuts.insert(QStringLiteral("rowPaddingVertical"), v.shortcuts.rowPaddingVertical);
    shortcuts.insert(QStringLiteral("dividedRowSpacing"), v.shortcuts.dividedRowSpacing);
    shortcuts.insert(QStringLiteral("autoDisableRowSpacing"), v.shortcuts.autoDisableRowSpacing);
    shortcuts.insert(QStringLiteral("cardPaddingHorizontal"), v.shortcuts.cardPaddingHorizontal);
    shortcuts.insert(QStringLiteral("cardPaddingVertical"), v.shortcuts.cardPaddingVertical);
    shortcuts.insert(QStringLiteral("dividerColor"), v.shortcuts.dividerColor);

    QJsonObject clipboard;
    clipboard.insert(QStringLiteral("windowWidth"), v.clipboard.windowWidth);
    clipboard.insert(QStringLiteral("windowHeight"), v.clipboard.windowHeight);
    clipboard.insert(QStringLiteral("windowRadius"), v.clipboard.windowRadius);
    clipboard.insert(QStringLiteral("windowBackground"), v.clipboard.windowBackground);
    clipboard.insert(QStringLiteral("pagePaddingHorizontal"), v.clipboard.pagePaddingHorizontal);
    clipboard.insert(QStringLiteral("pagePaddingTop"), v.clipboard.pagePaddingTop);
    clipboard.insert(QStringLiteral("pagePaddingBottom"), v.clipboard.pagePaddingBottom);
    clipboard.insert(QStringLiteral("listSpacing"), v.clipboard.listSpacing);
    clipboard.insert(QStringLiteral("cardPaddingHorizontal"), v.clipboard.cardPaddingHorizontal);
    clipboard.insert(QStringLiteral("cardPaddingVertical"), v.clipboard.cardPaddingVertical);
    clipboard.insert(QStringLiteral("cardRadius"), v.clipboard.cardRadius);
    clipboard.insert(QStringLiteral("cardBackground"), v.clipboard.cardBackground);
    clipboard.insert(QStringLiteral("cardBorderColor"), v.clipboard.cardBorderColor);
    clipboard.insert(QStringLiteral("thumbMaxHeight"), v.clipboard.thumbMaxHeight);

    QJsonObject pinnedContextMenu;
    pinnedContextMenu.insert(QStringLiteral("minimumWidth"), v.pinnedContextMenu.minimumWidth);
    pinnedContextMenu.insert(QStringLiteral("itemHeight"), v.pinnedContextMenu.itemHeight);
    pinnedContextMenu.insert(QStringLiteral("horizontalPadding"),
                             v.pinnedContextMenu.horizontalPadding);
    pinnedContextMenu.insert(QStringLiteral("iconSize"), v.pinnedContextMenu.iconSize);
    pinnedContextMenu.insert(QStringLiteral("iconTextGap"), v.pinnedContextMenu.iconTextGap);
    pinnedContextMenu.insert(QStringLiteral("menuPadding"), v.pinnedContextMenu.menuPadding);
    pinnedContextMenu.insert(QStringLiteral("shortcutGap"), v.pinnedContextMenu.shortcutGap);
    pinnedContextMenu.insert(QStringLiteral("trailingColumnGap"),
                             v.pinnedContextMenu.trailingColumnGap);

    QJsonObject root;
    root.insert(QStringLiteral("shortcuts"), shortcuts);
    root.insert(QStringLiteral("clipboard"), clipboard);
    root.insert(QStringLiteral("pinnedContextMenu"), pinnedContextMenu);
    return root;
}
} // namespace

UiStyleConfig& UiStyleConfig::instance() {
    static UiStyleConfig s_instance;
    return s_instance;
}

UiStyleConfig::UiStyleConfig(QObject* parent) : QObject(parent) {
    const QString appDir = QCoreApplication::applicationDirPath();
    m_configPath = QDir(appDir).filePath(QStringLiteral("ui-style-overrides.json"));
    m_watcher = new QFileSystemWatcher(this);
    m_reloadTimer = new QTimer(this);
    m_reloadTimer->setSingleShot(true);
    m_reloadTimer->setInterval(80);
    connect(m_reloadTimer, &QTimer::timeout, this, &UiStyleConfig::reload);
    connect(m_watcher, &QFileSystemWatcher::fileChanged, this, [this](const QString&) {
        ensureWatcher();
        m_reloadTimer->start();
    });
    ensureDefaultFileExists();
    reload();
    ensureWatcher();
}

void UiStyleConfig::ensureDefaultFileExists() const {
    if (m_configPath.isEmpty() || QFile::exists(m_configPath)) {
        return;
    }
    QSaveFile file(m_configPath);
    if (file.open(QIODevice::WriteOnly)) {
        const UiStyleValues defaults;
        file.write(QJsonDocument(toJson(defaults)).toJson(QJsonDocument::Indented));
        file.commit();
    }
}

void UiStyleConfig::ensureWatcher() {
    if (m_watcher && !m_configPath.isEmpty() && QFile::exists(m_configPath) &&
        !m_watcher->files().contains(m_configPath)) {
        m_watcher->addPath(m_configPath);
    }
}

void UiStyleConfig::reload() {
    UiStyleValues next;
    QFile file(m_configPath);
    if (file.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        if (doc.isObject()) {
            const QJsonObject root = doc.object();

            const QJsonObject sc = root.value(QStringLiteral("shortcuts")).toObject();
            next.shortcuts.rowHeight = readInt(sc, QStringLiteral("rowHeight"), next.shortcuts.rowHeight, 24, 96);
            next.shortcuts.rowPaddingHorizontal = readInt(sc, QStringLiteral("rowPaddingHorizontal"), next.shortcuts.rowPaddingHorizontal, 0, 48);
            next.shortcuts.rowPaddingVertical = readInt(sc, QStringLiteral("rowPaddingVertical"), next.shortcuts.rowPaddingVertical, 0, 24);
            next.shortcuts.dividedRowSpacing = readInt(sc, QStringLiteral("dividedRowSpacing"), next.shortcuts.dividedRowSpacing, 0, 40);
            next.shortcuts.autoDisableRowSpacing = readInt(sc, QStringLiteral("autoDisableRowSpacing"), next.shortcuts.autoDisableRowSpacing, 0, 40);
            next.shortcuts.cardPaddingHorizontal = readInt(sc, QStringLiteral("cardPaddingHorizontal"), next.shortcuts.cardPaddingHorizontal, 0, 48);
            next.shortcuts.cardPaddingVertical = readInt(sc, QStringLiteral("cardPaddingVertical"), next.shortcuts.cardPaddingVertical, 0, 48);
            next.shortcuts.dividerColor = readString(sc, QStringLiteral("dividerColor"), next.shortcuts.dividerColor);

            const QJsonObject cb = root.value(QStringLiteral("clipboard")).toObject();
            next.clipboard.windowWidth = readInt(cb, QStringLiteral("windowWidth"), next.clipboard.windowWidth, 300, 1200);
            next.clipboard.windowHeight = readInt(cb, QStringLiteral("windowHeight"), next.clipboard.windowHeight, 300, 1400);
            next.clipboard.windowRadius = readInt(cb, QStringLiteral("windowRadius"), next.clipboard.windowRadius, 0, 32);
            next.clipboard.windowBackground = readString(cb, QStringLiteral("windowBackground"), next.clipboard.windowBackground);
            next.clipboard.pagePaddingHorizontal = readInt(cb, QStringLiteral("pagePaddingHorizontal"), next.clipboard.pagePaddingHorizontal, 0, 48);
            next.clipboard.pagePaddingTop = readInt(cb, QStringLiteral("pagePaddingTop"), next.clipboard.pagePaddingTop, 0, 48);
            next.clipboard.pagePaddingBottom = readInt(cb, QStringLiteral("pagePaddingBottom"), next.clipboard.pagePaddingBottom, 0, 48);
            next.clipboard.listSpacing = readInt(cb, QStringLiteral("listSpacing"), next.clipboard.listSpacing, 0, 32);
            next.clipboard.cardPaddingHorizontal = readInt(cb, QStringLiteral("cardPaddingHorizontal"), next.clipboard.cardPaddingHorizontal, 0, 32);
            next.clipboard.cardPaddingVertical = readInt(cb, QStringLiteral("cardPaddingVertical"), next.clipboard.cardPaddingVertical, 0, 32);
            next.clipboard.cardRadius = readInt(cb, QStringLiteral("cardRadius"), next.clipboard.cardRadius, 0, 24);
            next.clipboard.cardBackground = readString(cb, QStringLiteral("cardBackground"), next.clipboard.cardBackground);
            next.clipboard.cardBorderColor = readString(cb, QStringLiteral("cardBorderColor"), next.clipboard.cardBorderColor);
            next.clipboard.thumbMaxHeight = readInt(cb, QStringLiteral("thumbMaxHeight"), next.clipboard.thumbMaxHeight, 40, 400);

            const QJsonObject pm = root.value(QStringLiteral("pinnedContextMenu")).toObject();
            next.pinnedContextMenu.minimumWidth = readInt(pm, QStringLiteral("minimumWidth"), next.pinnedContextMenu.minimumWidth, 120, 400);
            next.pinnedContextMenu.itemHeight = readInt(pm, QStringLiteral("itemHeight"), next.pinnedContextMenu.itemHeight, 20, 48);
            next.pinnedContextMenu.horizontalPadding = readInt(pm, QStringLiteral("horizontalPadding"), next.pinnedContextMenu.horizontalPadding, 0, 32);
            next.pinnedContextMenu.iconSize = readInt(pm, QStringLiteral("iconSize"), next.pinnedContextMenu.iconSize, 10, 24);
            next.pinnedContextMenu.iconTextGap = readInt(pm, QStringLiteral("iconTextGap"), next.pinnedContextMenu.iconTextGap, 0, 24);
            next.pinnedContextMenu.menuPadding = readInt(pm, QStringLiteral("menuPadding"), next.pinnedContextMenu.menuPadding, 0, 16);
            next.pinnedContextMenu.shortcutGap = readInt(pm, QStringLiteral("shortcutGap"), next.pinnedContextMenu.shortcutGap, 0, 48);
            next.pinnedContextMenu.trailingColumnGap = readInt(pm, QStringLiteral("trailingColumnGap"), next.pinnedContextMenu.trailingColumnGap, 0, 24);
        }
    }
    m_values = next;
    ensureWatcher();
    emit styleChanged();
}

} // namespace snow_shot::presentation::styles


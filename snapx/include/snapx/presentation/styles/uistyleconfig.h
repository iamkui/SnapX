#ifndef SNAPX_PRESENTATION_STYLES_UISTYLECONFIG_H
#define SNAPX_PRESENTATION_STYLES_UISTYLECONFIG_H

#include <QColor>
#include <QObject>
#include <QString>

class QFileSystemWatcher;
class QTimer;

namespace snow_shot::presentation::styles {

struct UiStyleValues {
    struct ShortcutsStyle {
        int rowHeight = 40;
        int rowPaddingHorizontal = 12;
        int rowPaddingVertical = 4;
        int dividedRowSpacing = 2;
        int autoDisableRowSpacing = 8;
        int cardPaddingHorizontal = 24;
        int cardPaddingVertical = 16;
        QString dividerColor = QStringLiteral("#e2e8f0");
    } shortcuts;

    struct ClipboardStyle {
        int windowWidth = 460;
        int windowHeight = 560;
        int windowRadius = 10;
        QString windowBackground = QStringLiteral("#FFFFFF");
        int pagePaddingHorizontal = 14;
        int pagePaddingTop = 12;
        int pagePaddingBottom = 10;
        int listSpacing = 4;
        int cardPaddingHorizontal = 10;
        int cardPaddingVertical = 8;
        int cardRadius = 8;
        QString cardBackground;
        QString cardBorderColor;
        int thumbMaxHeight = 120;
    } clipboard;

    struct PinnedContextMenuStyle {
        int minimumWidth = 170;
        int itemHeight = 28;
        int horizontalPadding = 8;
        int iconSize = 13;
        int iconTextGap = 6;
        int menuPadding = 3;
        int shortcutGap = 8;
        int trailingColumnGap = 4;
    } pinnedContextMenu;
};

class UiStyleConfig final : public QObject {
    Q_OBJECT

  public:
    static UiStyleConfig& instance();

    const UiStyleValues& values() const { return m_values; }
    QString configFilePath() const { return m_configPath; }
    void reload();

  signals:
    void styleChanged();

  private:
    explicit UiStyleConfig(QObject* parent = nullptr);
    void ensureDefaultFileExists() const;
    void ensureWatcher();

    UiStyleValues m_values;
    QString m_configPath;
    QFileSystemWatcher* m_watcher = nullptr;
    QTimer* m_reloadTimer = nullptr;
};

} // namespace snow_shot::presentation::styles

#endif // SNAPX_PRESENTATION_STYLES_UISTYLECONFIG_H


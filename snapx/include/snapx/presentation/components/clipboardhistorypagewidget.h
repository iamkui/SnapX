#ifndef SNAPX_PRESENTATION_COMPONENTS_CLIPBOARDHISTORYPAGEWIDGET_H
#define SNAPX_PRESENTATION_COMPONENTS_CLIPBOARDHISTORYPAGEWIDGET_H

#include "snapx/presentation/styles/themecolorscheme.h"
#include "snapx/storage/clipboardhistoryservice.h"

#include <QCache>
#include <QPoint>
#include <QSet>
#include <QTimer>
#include <QVector>
#include <QWidget>

class QEvent;
class QGraphicsOpacityEffect;
class QHBoxLayout;
class QLabel;
class QMenu;
class QPropertyAnimation;
class QResizeEvent;
class QScrollArea;
class QShowEvent;
class QVBoxLayout;
namespace adqt::widgets {
class AdButton;
class AdLineEdit;
class AdScrollArea;
} // namespace adqt::widgets

class ClipboardHistoryPageWidget final : public QWidget {
    Q_OBJECT

  public:
    enum class Category {
        All,
        Text,
        Color,
        Image,
        File,
        Favorites,
    };

    explicit ClipboardHistoryPageWidget(QWidget* parent = nullptr);
    ~ClipboardHistoryPageWidget() override;

    void refresh();
    void clearThumbnailCache();
    void trimMemory();
    void applyTheme(const snow_shot::presentation::styles::ThemeColorScheme& scheme);
    void retranslateUi();
    void setPinnedWindowState(bool pinned);
    void focusSearchInput();
    [[nodiscard]] bool hasActiveOverlay() const { return m_overlayActive; }

  signals:
    void itemActivated(const QString& recordId, bool pasteToPreviousWindow);
    void itemsActivated(const QVector<QString>& recordIds, bool pasteToPreviousWindow);
    void pinToScreenRequested();
    void toggleWindowPinRequested();
    void closeWindowRequested();
    void dragOutStateChanged(bool dragging);

  protected:
    void changeEvent(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

  private:
    void rebuildCategories();
    void rebuildList();
    void appendCardBatch(QVector<snow_shot::storage::ClipboardHistoryRecord> records, int startIndex,
                         int viewportW, quint64 generation);
    void syncCardSelectionVisuals();
    void updateBottomBar();
    void updatePausedBanner();
    void selectRecord(const QString& id, Qt::KeyboardModifiers modifiers);
    void clearSelection();
    void activateSingleRecord(const QString& id);
    void copySelectedRecords(bool pasteIfAllowed);
    void previewRecord(const QString& id);
    void pinRecordToScreen(const QString& id);
    void toggleFavoriteRecord(const QString& id);
    void deleteRecord(const QString& id);
    void deleteSelectedRecords();
    void openCombineExport();
    void confirmClearAll(bool active);
    void moveCategoryOrder(Category cat, int delta);
    void moveCategoryToIndex(Category cat, int targetIndex);
    void loadCategoryOrder();
    void saveCategoryOrder() const;
    [[nodiscard]] bool matchesCategory(const snow_shot::storage::ClipboardHistoryRecord& rec,
                                         Category cat) const;
    [[nodiscard]] QVector<QString> orderedSelectedIds() const;
    [[nodiscard]] const snow_shot::storage::ClipboardHistoryRecord* findRecord(const QString& id) const;

    QWidget* m_topBar = nullptr;
    adqt::widgets::AdLineEdit* m_searchEdit = nullptr;
    adqt::widgets::AdButton* m_pinWindowButton = nullptr;
    adqt::widgets::AdButton* m_closeWindowButton = nullptr;

    QWidget* m_pausedBanner = nullptr;
    QLabel* m_pausedLabel = nullptr;
    adqt::widgets::AdButton* m_resumeButton = nullptr;

    adqt::widgets::AdScrollArea* m_categoryScroll = nullptr;
    QWidget* m_categoryContainer = nullptr;
    QHBoxLayout* m_categoryLayout = nullptr;
    QVector<Category> m_categoryOrder;
    Category m_activeCategory = Category::All;

    QScrollArea* m_scrollArea = nullptr;
    QWidget* m_listContainer = nullptr;
    QVBoxLayout* m_listLayout = nullptr;
    QLabel* m_emptyLabel = nullptr;

    QWidget* m_bottomBar = nullptr;
    QWidget* m_normalFooter = nullptr;
    QLabel* m_countLabel = nullptr;
    adqt::widgets::AdButton* m_pasteModeButton = nullptr;
    adqt::widgets::AdButton* m_refreshButton = nullptr;
    adqt::widgets::AdButton* m_pauseButton = nullptr;
    adqt::widgets::AdButton* m_clearButton = nullptr;

    QWidget* m_confirmFooter = nullptr;
    QLabel* m_confirmLabel = nullptr;
    adqt::widgets::AdButton* m_confirmYesButton = nullptr;
    adqt::widgets::AdButton* m_confirmNoButton = nullptr;

    QWidget* m_batchFooter = nullptr;
    adqt::widgets::AdButton* m_selectAllButton = nullptr;
    QLabel* m_selectedCountLabel = nullptr;
    adqt::widgets::AdButton* m_combineCopyButton = nullptr;
    adqt::widgets::AdButton* m_combineExportButton = nullptr;
    adqt::widgets::AdButton* m_deleteSelectedButton = nullptr;

    QTimer* m_searchDebounce = nullptr;
    QPropertyAnimation* m_pausedAnim = nullptr;
    QWidget* m_activeFooter = nullptr;
    int m_lastViewportWidth = 0;
    quint64 m_rebuildGeneration = 0;
    bool m_historyDirty = true;
    int m_thumbCacheWidth = 0;
    QCache<QString, QPixmap> m_thumbCache{16 * 1024 * 1024};
    snow_shot::presentation::styles::ThemeColorScheme m_scheme;
    QVector<snow_shot::storage::ClipboardHistoryRecord> m_records;
    QVector<QString> m_filteredIds;
    QVector<QString> m_selectedOrder;
    QSet<QString> m_selectedIds;
    QString m_focusedId;
    QString m_lastAnchorId;
    bool m_windowPinned = false;
    bool m_pasteAfterCopy = true;
    bool m_confirmingClear = false;
    bool m_overlayActive = false;
    bool m_topDragging = false;
    QPoint m_topDragOffset;
    Category m_dragCategory = Category::All;
    QPoint m_dragCategoryStart;
    bool m_draggingCategory = false;
};

#endif // SNAPX_PRESENTATION_COMPONENTS_CLIPBOARDHISTORYPAGEWIDGET_H

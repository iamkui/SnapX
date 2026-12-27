#ifndef SNAPX_PRESENTATION_COMPONENTS_HISTORYENTRYCARD_H
#define SNAPX_PRESENTATION_COMPONENTS_HISTORYENTRYCARD_H

#include "snapx/presentation/styles/themecolorscheme.h"

#include <QFrame>
#include <QPointer>
#include <QUrl>
#include <memory>
#include <optional>

class QBoxLayout;
class QHBoxLayout;
class QLabel;
class QVBoxLayout;

namespace adqt::widgets {
class AdButton;
class AdCheckbox;
class AdImageLoader;
} // namespace adqt::widgets

namespace snow_shot::presentation::components {

// The common entry surface for Screenshot History and Pin to Screen Management.
class HistoryEntryCard : public QFrame {
    Q_OBJECT

  public:
    enum class ViewMode {
        Grid,
        List,
    };

    static constexpr int kPreviewWidth = 260;
    static constexpr int kPreviewHeight = 156;

    explicit HistoryEntryCard(QWidget* parent = nullptr);
    ~HistoryEntryCard() override;

    void setViewMode(ViewMode mode);
    [[nodiscard]] ViewMode viewMode() const { return m_viewMode; }

    [[nodiscard]] adqt::widgets::AdCheckbox* selectionCheckbox() const;
    [[nodiscard]] QLabel* dateLabel() const;
    [[nodiscard]] QLabel* sourceLabel() const;
    [[nodiscard]] QLabel* summaryLabel() const;
    [[nodiscard]] QLabel* metadataLabel() const;
    [[nodiscard]] QWidget* detailsWidget() const;
    [[nodiscard]] static int minimumHeightForWidth(int availableWidth);

    void addAction(adqt::widgets::AdButton* button);
    void setPreviewWidget(QWidget* preview);
    void setDragImage(adqt::widgets::AdImageLoader* loader, const QUrl& source);
    void applyTheme(const styles::ThemeColorScheme& scheme);
    void updateBackgroundStyle();

  signals:
    // The gesture is destroyed when the originating press ends or its card disappears.
    void imageDragRequested(QObject* gesture, const QImage& image);

  protected:
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

  private:
    void updateResponsiveLayout();
    void updateSelectionCheckboxOverlay();
    void endDragGesture();
    void loadDragImage();

    QBoxLayout* m_layout = nullptr;
    QWidget* m_details = nullptr;
    QVBoxLayout* m_detailsLayout = nullptr;
    QHBoxLayout* m_topRow = nullptr;
    QHBoxLayout* m_bottomRow = nullptr;
    adqt::widgets::AdCheckbox* m_selectionCheckbox = nullptr;
    QLabel* m_dateLabel = nullptr;
    QLabel* m_sourceLabel = nullptr;
    QLabel* m_summaryLabel = nullptr;
    QLabel* m_metadataLabel = nullptr;
    QHBoxLayout* m_actions = nullptr;
    QWidget* m_preview = nullptr;
    ViewMode m_viewMode = ViewMode::List;
    bool m_hovered = false;
    QPointer<adqt::widgets::AdImageLoader> m_dragLoader;
    QUrl m_dragSource;
    std::optional<QPoint> m_dragOrigin;
    std::unique_ptr<QObject> m_dragGesture;
    styles::ThemeColorScheme m_scheme;
};

} // namespace snow_shot::presentation::components

#endif // SNAPX_PRESENTATION_COMPONENTS_HISTORYENTRYCARD_H

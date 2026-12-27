#ifndef SNAPX_PRESENTATION_COMPONENTS_SIDEBARWIDGET_H
#define SNAPX_PRESENTATION_COMPONENTS_SIDEBARWIDGET_H

#include <QColor>
#include <QFrame>
#include <QString>
#include <QVector>

#include "snapx/presentation/settings/settingsregistry.h"

class QEvent;
class QPaintEvent;
class QVariantAnimation;
class SidebarNavCanvas;
namespace adqt::widgets {
class AdButton;
class AdScrollArea;
} // namespace adqt::widgets
namespace snow_shot::presentation::styles {
struct ThemeColorScheme;
}

class SidebarWidget : public QFrame {
    Q_OBJECT

  public:
    explicit SidebarWidget(const snow_shot::presentation::settings::SettingsRegistry& registry,
                           QWidget* parent = nullptr);
    [[nodiscard]] QString currentRoute() const;
    [[nodiscard]] bool isCollapsed() const;
    void setCurrentRoute(const QString& routeKey);
    void setCollapsed(bool collapsed);
    void applyTheme(const snow_shot::presentation::styles::ThemeColorScheme& scheme);
    void setSkinMaskOpacity(qreal opacity, bool skinActive = false);

  signals:
    void collapsedChanged(bool collapsed);
    void routeSelected(const QString& routeKey);
    void locationRequested(const snow_shot::presentation::settings::SettingsLocation& location);

  protected:
    void changeEvent(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

  private:
    void rebuildNavigationModel();
    void applyRouteSelection(const QString& routeKey, bool revealAncestors = true);
    QString normalizeRouteKey(const QString& routeKey) const;
    void syncCollapsedPresentation();
    void setSkinChildrenTransparent(bool transparent);

    QString m_currentRoute;
    QStringList m_leafRoutes;
    bool m_isCollapsed = false;
    QFrame* m_collapseTrigger = nullptr;
    adqt::widgets::AdButton* m_collapseButton = nullptr;
    SidebarNavCanvas* m_navCanvas = nullptr;
    adqt::widgets::AdScrollArea* m_menuScroll = nullptr;
    QVariantAnimation* m_widthAnim = nullptr;
    const snow_shot::presentation::settings::SettingsRegistry& m_registry;
    qreal m_skinMaskOpacity = 1.0;
    bool m_skinActive = false;
    bool m_originalScrollAutoFillBackground = false;
    bool m_originalViewportAutoFillBackground = false;
    QColor m_borderColor;
};

#endif // SNAPX_PRESENTATION_COMPONENTS_SIDEBARWIDGET_H

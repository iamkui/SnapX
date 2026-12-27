#include "snapx/presentation/components/sidebarwidget.h"

#include "snapx/presentation/styles/thememanager.h"
#include "snapx/presentation/styles/themecolorscheme.h"
#include "snapx/storage/applicationstorage.h"
#include "snapx/storage/settingsadapters.h"

#include "antd_icons.h"
#include "icon_renderer.h"
#include "widgets/button.h"
#include "widgets/scroll_area.h"

#include <QEvent>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QSize>
#include <QSizePolicy>
#include <QToolTip>
#include <QVariantAnimation>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <variant>

namespace {
namespace outlined_icons = adqt::icons::antd::outlined;

constexpr int SIDEBAR_EXPANDED_WIDTH = 204;
constexpr int SIDEBAR_COLLAPSED_WIDTH = 64;
constexpr int COLLAPSE_TRIGGER_HEIGHT = 42;
constexpr int COLLAPSE_TRIGGER_ICON_SIZE = 19;

constexpr int GROUP_HEADER_HEIGHT = 24;
constexpr int GROUP_TOP_GAP = 10;
constexpr int ITEM_HEIGHT = 34;
constexpr int ITEM_GAP = 2;
constexpr int HORIZONTAL_PADDING = 8;

void applyWindowSurface(QWidget* widget, const QColor& color, bool fillBase = false) {
    if (widget == nullptr) {
        return;
    }

    QPalette palette = widget->palette();
    palette.setColor(QPalette::Window, color);
    if (fillBase) {
        palette.setColor(QPalette::Base, color);
    }
    widget->setPalette(palette);
}

QPixmap renderTintedIcon(const adqt::icons::IconRef& icon, int logicalSize, const QColor& color,
                         qreal dpr) {
    if (!adqt::icons::isValid(icon) || logicalSize <= 0) {
        return {};
    }
    adqt::icons::IconRenderRequest request;
    request.logicalSize = QSize(logicalSize, logicalSize);
    request.devicePixelRatio = dpr;
    const QPixmap base = adqt::icons::renderIconPixmap(icon, request);
    if (base.isNull()) {
        return {};
    }
    QPixmap tinted(base.size());
    tinted.setDevicePixelRatio(base.devicePixelRatio());
    tinted.fill(Qt::transparent);
    QPainter p(&tinted);
    p.drawPixmap(0, 0, base);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(tinted.rect(), color);
    p.end();
    return tinted;
}
} // namespace

class SidebarNavCanvas final : public QWidget {
  public:
    struct NavEntry {
        bool isGroup = false;
        QString title;
        QString tooltip;
        QString route;
        adqt::icons::IconRef icon;
        QRect rect;
    };

    explicit SidebarNavCanvas(QWidget* parent = nullptr) : QWidget(parent) {
        setMouseTracking(true);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    }

    void setEntries(QVector<NavEntry> entries) {
        m_entries = std::move(entries);
        relayout();
        update();
    }

    void setCurrentRoute(const QString& route) {
        if (m_currentRoute != route) {
            m_currentRoute = route;
            update();
        }
    }

    void setCollapsed(bool collapsed) {
        if (m_collapsed != collapsed) {
            m_collapsed = collapsed;
            relayout();
            update();
        }
    }

    void setTheme(const snow_shot::presentation::styles::ThemeColorScheme& scheme) {
        m_scheme = scheme;
        update();
    }

    std::function<void(const QString&)> onRouteClicked;

  protected:
    void resizeEvent(QResizeEvent* event) override {
        QWidget::resizeEvent(event);
        relayout();
    }

    void leaveEvent(QEvent* event) override {
        QWidget::leaveEvent(event);
        if (m_hoverIndex != -1) {
            m_hoverIndex = -1;
            update();
        }
    }

    void mouseMoveEvent(QMouseEvent* event) override {
        const int idx = hitTest(event->pos());
        if (idx != m_hoverIndex) {
            m_hoverIndex = idx;
            setCursor(idx >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
            update();
        }
        if (idx >= 0 && m_collapsed) {
            QToolTip::showText(event->globalPosition().toPoint(), m_entries[idx].tooltip, this);
        }
        QWidget::mouseMoveEvent(event);
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton) {
            const int idx = hitTest(event->pos());
            if (idx >= 0 && onRouteClicked) {
                onRouteClicked(m_entries[idx].route);
            }
        }
        QWidget::mousePressEvent(event);
    }

    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const bool dark =
            m_scheme.appearance == snow_shot::presentation::styles::ThemeAppearance::Dark;
        const QColor primary = m_scheme.map.colorPrimary.isValid()
                                   ? m_scheme.map.colorPrimary
                                   : QColor(0x25, 0x63, 0xEB);
        const QColor textNormal = m_scheme.map.colorTextSecondary;
        const QColor textHover = m_scheme.map.colorText;
        const QColor textMuted = m_scheme.map.colorTextTertiary;
        const QColor hoverBg = dark ? QColor(255, 255, 255, 14) : QColor(0, 0, 0, 11);
        const QColor activeBg = dark ? QColor(0x27, 0x27, 0x2A) : QColor(0xFF, 0xFF, 0xFF);
        const QColor activeBorder =
            dark ? QColor(255, 255, 255, 22) : QColor(0, 0, 0, 20);

        for (int i = 0; i < m_entries.size(); ++i) {
            const NavEntry& entry = m_entries[i];
            if (entry.isGroup) {
                if (m_collapsed) {
                    continue;
                }
                QFont groupFont = font();
                groupFont.setPixelSize(11);
                groupFont.setWeight(QFont::DemiBold);
                painter.setFont(groupFont);
                painter.setPen(textMuted);
                const QRect textRect = entry.rect.adjusted(10, 4, -8, 0);
                painter.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, entry.title);
                continue;
            }

            const bool active = (entry.route == m_currentRoute);
            const bool hovered = (i == m_hoverIndex);
            const QRectF itemRect(entry.rect);

            if (active) {
                if (!dark) {
                    painter.setPen(Qt::NoPen);
                    painter.setBrush(QColor(0, 0, 0, 10));
                    painter.drawRoundedRect(itemRect.adjusted(0, 1, 0, 1), 8.0, 8.0);
                }
                painter.setPen(QPen(activeBorder, 1.0));
                painter.setBrush(activeBg);
                painter.drawRoundedRect(itemRect, 8.0, 8.0);

                if (!m_collapsed) {
                    painter.setPen(Qt::NoPen);
                    painter.setBrush(primary);
                    const QRectF indicator(itemRect.left() + 3.0, itemRect.top() + 8.0, 3.0,
                                           itemRect.height() - 16.0);
                    painter.drawRoundedRect(indicator, 1.5, 1.5);
                }
            } else if (hovered) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(hoverBg);
                painter.drawRoundedRect(itemRect, 8.0, 8.0);
            }

            const QColor fg = active ? primary : (hovered ? textHover : textNormal);
            const int iconSize = m_collapsed ? 19 : 16;
            const QPixmap iconPix = renderTintedIcon(entry.icon, iconSize, fg, devicePixelRatioF());

            if (m_collapsed) {
                if (!iconPix.isNull()) {
                    const qreal dpr = iconPix.devicePixelRatio() > 0 ? iconPix.devicePixelRatio() : 1.0;
                    const qreal lw = iconPix.width() / dpr;
                    const qreal lh = iconPix.height() / dpr;
                    painter.drawPixmap(QPointF(itemRect.center().x() - lw / 2.0,
                                               itemRect.center().y() - lh / 2.0),
                                       iconPix);
                }
            } else {
                const qreal iconX = itemRect.left() + 12.0;
                if (!iconPix.isNull()) {
                    const qreal dpr = iconPix.devicePixelRatio() > 0 ? iconPix.devicePixelRatio() : 1.0;
                    const qreal lh = iconPix.height() / dpr;
                    painter.drawPixmap(
                        QPointF(iconX, itemRect.center().y() - lh / 2.0), iconPix);
                }

                if (width() >= 110) {
                    QFont itemFont = font();
                    itemFont.setPixelSize(13);
                    itemFont.setWeight(active ? QFont::DemiBold : QFont::Medium);
                    painter.setFont(itemFont);
                    painter.setPen(fg);
                    const QRectF textRect(iconX + 24.0, itemRect.top(),
                                          itemRect.right() - (iconX + 24.0) - 8.0, itemRect.height());
                    if (textRect.width() > 8) {
                        const QString elided = QFontMetrics(itemFont).elidedText(
                            entry.title, Qt::ElideRight, qRound(textRect.width()));
                        painter.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, elided);
                    }
                }
            }
        }
    }

  private:
    int hitTest(const QPoint& pos) const {
        for (int i = 0; i < m_entries.size(); ++i) {
            if (!m_entries[i].isGroup && m_entries[i].rect.contains(pos)) {
                return i;
            }
        }
        return -1;
    }

    void relayout() {
        const int w = std::max(width(), m_collapsed ? SIDEBAR_COLLAPSED_WIDTH : SIDEBAR_EXPANDED_WIDTH);
        int y = 8;
        bool firstGroup = true;
        for (NavEntry& entry : m_entries) {
            if (entry.isGroup) {
                if (!m_collapsed) {
                    if (!firstGroup) {
                        y += GROUP_TOP_GAP;
                    }
                    entry.rect = QRect(HORIZONTAL_PADDING, y, w - HORIZONTAL_PADDING * 2,
                                       GROUP_HEADER_HEIGHT);
                    y += GROUP_HEADER_HEIGHT + 2;
                } else {
                    if (!firstGroup) {
                        y += 8;
                    }
                    entry.rect = QRect();
                }
                firstGroup = false;
            } else {
                entry.rect =
                    QRect(HORIZONTAL_PADDING, y, w - HORIZONTAL_PADDING * 2, ITEM_HEIGHT);
                y += ITEM_HEIGHT + ITEM_GAP;
            }
        }
        setMinimumHeight(y + 8);
    }

    QVector<NavEntry> m_entries;
    QString m_currentRoute;
    bool m_collapsed = false;
    int m_hoverIndex = -1;
    snow_shot::presentation::styles::ThemeColorScheme m_scheme;
};

QString SidebarWidget::currentRoute() const {
    if (!m_currentRoute.isEmpty()) {
        return m_currentRoute;
    }

    const auto& catalog = m_registry.catalog();
    const auto* page = catalog.page(catalog.defaultLocation().pageId);
    return normalizeRouteKey(page != nullptr ? page->route : QStringLiteral("/"));
}

bool SidebarWidget::isCollapsed() const {
    return m_isCollapsed;
}

void SidebarWidget::setCurrentRoute(const QString& routeKey) {
    applyRouteSelection(routeKey);
}

void SidebarWidget::setCollapsed(bool collapsed) {
    const bool changed = m_isCollapsed != collapsed;
    m_isCollapsed = collapsed;

    if (m_navCanvas != nullptr) {
        m_navCanvas->setCollapsed(m_isCollapsed);
    }

    const int targetWidth = m_isCollapsed ? SIDEBAR_COLLAPSED_WIDTH : SIDEBAR_EXPANDED_WIDTH;
    if (isVisible() && m_widthAnim != nullptr && width() != targetWidth) {
        m_widthAnim->stop();
        m_widthAnim->setStartValue(width());
        m_widthAnim->setEndValue(targetWidth);
        m_widthAnim->start();
    } else {
        setFixedWidth(targetWidth);
    }

    syncCollapsedPresentation();

    if (changed) {
        snow_shot::storage::InterfaceSettings().setSidebarCollapsed(m_isCollapsed);
        emit collapsedChanged(m_isCollapsed);
    }
}

QString SidebarWidget::normalizeRouteKey(const QString& routeKey) const {
    if (m_leafRoutes.contains(routeKey)) {
        return routeKey;
    }

    const auto& catalog = m_registry.catalog();
    const auto* defaultPage = catalog.page(catalog.defaultLocation().pageId);
    QString defaultRoute = defaultPage != nullptr ? defaultPage->route : QStringLiteral("/");
    if (m_leafRoutes.contains(defaultRoute)) {
        return defaultRoute;
    }

    if (!m_leafRoutes.isEmpty()) {
        return m_leafRoutes.constFirst();
    }

    return defaultRoute;
}

void SidebarWidget::rebuildNavigationModel() {
    if (m_navCanvas == nullptr) {
        return;
    }

    m_leafRoutes.clear();
    QVector<SidebarNavCanvas::NavEntry> entries;

    const auto appendPage =
        [this, &entries](
            const snow_shot::presentation::settings::SettingsNavigationPageDefinition& navigationPage) {
            const auto* page = m_registry.catalog().page(navigationPage.pageId);
            if (page == nullptr
#if SNAPX_ENABLE_EXTENDED_FEATURES
                || (page->id == QStringLiteral("translation") &&
                    !snow_shot::storage::ExtendedFeaturesSettings().translationPageEnabled())
#endif
            ) {
                return;
            }
            m_leafRoutes.push_back(page->route);
            SidebarNavCanvas::NavEntry entry;
            entry.isGroup = false;
            entry.route = page->route;
            entry.title = navigationPage.title.isValid() ? navigationPage.title.translated()
                                                         : page->title.translated();
            entry.tooltip = page->title.translated();
            entry.icon =
                navigationPage.iconFactory ? navigationPage.iconFactory() : adqt::icons::IconRef();
            entries.push_back(std::move(entry));
        };

    for (const auto& node : m_registry.navigation()) {
        if (const auto* navigationPage =
                std::get_if<snow_shot::presentation::settings::SettingsNavigationPageDefinition>(
                    &node)) {
            appendPage(*navigationPage);
            continue;
        }
        const auto* group =
            std::get_if<snow_shot::presentation::settings::SettingsNavigationGroupDefinition>(
                &node);
        if (group == nullptr) {
            continue;
        }
        SidebarNavCanvas::NavEntry groupEntry;
        groupEntry.isGroup = true;
        groupEntry.title = group->title.translated();
        entries.push_back(std::move(groupEntry));
        for (const auto& navigationPage : group->pages) {
            appendPage(navigationPage);
        }
    }

    m_navCanvas->setEntries(std::move(entries));
}

void SidebarWidget::applyRouteSelection(const QString& routeKey, bool revealAncestors) {
    Q_UNUSED(revealAncestors);
    const QString resolvedRouteKey = normalizeRouteKey(routeKey);
    m_currentRoute = resolvedRouteKey;
    if (m_navCanvas != nullptr) {
        m_navCanvas->setCurrentRoute(resolvedRouteKey);
    }
}

void SidebarWidget::applyTheme(const snow_shot::presentation::styles::ThemeColorScheme& scheme) {
    m_borderColor = scheme.map.colorSplit;
    if (m_navCanvas != nullptr) {
        m_navCanvas->setTheme(scheme);
    }

    const bool dark =
        scheme.appearance == snow_shot::presentation::styles::ThemeAppearance::Dark;
    const QColor background = dark ? QColor(0x10, 0x10, 0x12) : QColor(0xF0, 0xF0, 0xF2);

    if (!m_skinActive) {
        applyWindowSurface(this, background, true);
        applyWindowSurface(m_navCanvas, background);
        applyWindowSurface(m_collapseTrigger, background);
        update();
        return;
    }

    QColor maskedBackground = background;
    if (m_skinMaskOpacity != 1.0) {
        maskedBackground.setAlphaF(background.alphaF() * static_cast<float>(m_skinMaskOpacity));
    }
    QPalette sidebarPalette = palette();
    sidebarPalette.setColor(QPalette::Window, maskedBackground);
    sidebarPalette.setColor(QPalette::Base, background);
    setPalette(sidebarPalette);
    update();
}

void SidebarWidget::setSkinChildrenTransparent(bool transparent) {
    if (m_navCanvas != nullptr) {
        if (transparent) {
            applyWindowSurface(m_navCanvas, Qt::transparent);
        }
        m_navCanvas->setAutoFillBackground(!transparent);
    }
    m_collapseTrigger->setAutoFillBackground(!transparent);
    if (m_menuScroll != nullptr) {
        if (transparent) {
            applyWindowSurface(m_menuScroll, Qt::transparent);
        } else {
            m_menuScroll->setPalette(QPalette());
        }
        m_menuScroll->setAutoFillBackground(transparent ? false
                                                        : m_originalScrollAutoFillBackground);
        if (QWidget* viewport = m_menuScroll->viewport(); viewport != nullptr) {
            if (transparent) {
                applyWindowSurface(viewport, Qt::transparent, true);
            } else {
                viewport->setPalette(QPalette());
            }
            viewport->setAutoFillBackground(transparent ? false
                                                        : m_originalViewportAutoFillBackground);
        }
    }
}

void SidebarWidget::setSkinMaskOpacity(qreal opacity, bool skinActive) {
    const qreal normalized = std::isfinite(opacity) ? std::clamp(opacity, 0.0, 1.0) : 1.0;
    const bool active = skinActive || normalized < 1.0;
    if (m_skinMaskOpacity == normalized && m_skinActive == active) {
        return;
    }
    const bool activeChanged = m_skinActive != active;
    m_skinMaskOpacity = normalized;
    m_skinActive = active;
    if (activeChanged) {
        setSkinChildrenTransparent(active);
    }
    applyTheme(snow_shot::presentation::styles::ThemeManager::instance().themeColorScheme());
}

SidebarWidget::SidebarWidget(const snow_shot::presentation::settings::SettingsRegistry& registry,
                             QWidget* parent)
    : QFrame(parent), m_widthAnim(new QVariantAnimation(this)), m_registry(registry) {
    setAutoFillBackground(true);
    m_widthAnim->setDuration(180);
    m_widthAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_widthAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        setFixedWidth(value.toInt());
    });

    auto* sidebarLayout = new QVBoxLayout(this);
    sidebarLayout->setContentsMargins(0, 0, 1, 0);
    sidebarLayout->setSpacing(0);

    m_navCanvas = new SidebarNavCanvas(this);
    m_navCanvas->setAutoFillBackground(false);
    m_navCanvas->onRouteClicked = [this](const QString& routeKey) {
        if (!m_leafRoutes.contains(routeKey)) {
            return;
        }
        applyRouteSelection(routeKey);
        emit routeSelected(routeKey);
    };

    rebuildNavigationModel();
    auto* menuScroll = new adqt::widgets::AdScrollArea(this);
    m_menuScroll = menuScroll;
    menuScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    if (auto* vbar = menuScroll->overlayVerticalScrollBar()) {
        vbar->setHoverExpansionEnabled(false);
    }
    menuScroll->setContentWidget(m_navCanvas);
    m_originalScrollAutoFillBackground = menuScroll->autoFillBackground();
    m_originalViewportAutoFillBackground = menuScroll->viewport()->autoFillBackground();
    sidebarLayout->addWidget(menuScroll, 1);

    m_collapseTrigger = new QFrame(this);
    m_collapseTrigger->setObjectName(QStringLiteral("sidebarCollapseTrigger"));
    m_collapseTrigger->setAutoFillBackground(true);
    m_collapseTrigger->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_collapseTrigger->setFixedHeight(COLLAPSE_TRIGGER_HEIGHT);

    auto* collapseTriggerLayout = new QVBoxLayout(m_collapseTrigger);
    collapseTriggerLayout->setContentsMargins(8, 2, 8, 6);
    collapseTriggerLayout->setSpacing(0);

    m_collapseButton = new adqt::widgets::AdButton(m_collapseTrigger);
    m_collapseButton->setObjectName(QStringLiteral("sidebarCollapseButton"));
    m_collapseButton->setButtonStyle(adqt::widgets::AdButton::ButtonStyle::Text);
    m_collapseButton->setAccentRole(adqt::widgets::AdButton::AccentRole::Neutral);
    m_collapseButton->setShape(adqt::widgets::AdButton::Shape::Rectangle);
    m_collapseButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_collapseButton->setFixedHeight(COLLAPSE_TRIGGER_HEIGHT - 8);
    m_collapseButton->setIconSize(QSize(COLLAPSE_TRIGGER_ICON_SIZE, COLLAPSE_TRIGGER_ICON_SIZE));
    m_collapseButton->setCursor(Qt::PointingHandCursor);
    collapseTriggerLayout->addWidget(m_collapseButton);
    sidebarLayout->addWidget(m_collapseTrigger, 0);
    m_collapseTrigger->show();

    const auto& themeManager = snow_shot::presentation::styles::ThemeManager::instance();
    connect(&themeManager, &snow_shot::presentation::styles::ThemeManager::themeChanged, this,
            &SidebarWidget::applyTheme);
    applyTheme(themeManager.themeColorScheme());

    connect(m_collapseButton, &adqt::widgets::AdButton::clicked, this,
            [this]() { setCollapsed(!m_isCollapsed); });

    const auto& catalog = m_registry.catalog();
    const auto* defaultPage = catalog.page(catalog.defaultLocation().pageId);
    setCurrentRoute(defaultPage != nullptr ? defaultPage->route : QStringLiteral("/"));
    setCollapsed(snow_shot::storage::InterfaceSettings().sidebarCollapsed());
#if SNAPX_ENABLE_EXTENDED_FEATURES
    connect(&snow_shot::storage::ApplicationStorage::instance().configuration(),
            &snow_shot::storage::ConfigurationStore::valueChanged, this,
            [this](const QString& key, const QJsonValue&) {
                if (key != QStringLiteral("extended_features/translation_page_enabled")) {
                    return;
                }
                const QString route =
                    m_currentRoute == QStringLiteral("/tools/translation") &&
                            !snow_shot::storage::ExtendedFeaturesSettings().translationPageEnabled()
                        ? QStringLiteral("/settings/text-recognition-translation")
                        : m_currentRoute;
                rebuildNavigationModel();
                applyRouteSelection(route, route != m_currentRoute);
            });
#endif
}

void SidebarWidget::changeEvent(QEvent* event) {
    QFrame::changeEvent(event);
    if (event->type() != QEvent::LanguageChange) {
        return;
    }

    const QString route = m_currentRoute;
    rebuildNavigationModel();
    applyRouteSelection(route);
    syncCollapsedPresentation();
}

void SidebarWidget::paintEvent(QPaintEvent* event) {
    QFrame::paintEvent(event);
    if (m_borderColor.isValid()) {
        QPainter painter(this);
        painter.fillRect(QRect(width() - 1, 0, 1, height()), m_borderColor);
    }
}

void SidebarWidget::syncCollapsedPresentation() {
    if (m_widthAnim == nullptr || m_widthAnim->state() != QAbstractAnimation::Running) {
        const int width = m_isCollapsed ? SIDEBAR_COLLAPSED_WIDTH : SIDEBAR_EXPANDED_WIDTH;
        setFixedWidth(width);
    }

    if (m_collapseButton == nullptr) {
        return;
    }

    const bool expanding = m_isCollapsed;
    m_collapseButton->setIconRef(expanding ? outlined_icons::MenuUnfold()
                                           : outlined_icons::MenuFold());
    const QString actionText = expanding ? tr("Expand navigation") : tr("Collapse navigation");
    m_collapseButton->setText(expanding ? QString() : actionText);
    m_collapseButton->setToolTip(actionText);
    m_collapseButton->setAccessibleName(actionText);
}

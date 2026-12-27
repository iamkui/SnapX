#include "snapx/presentation/components/contentcardwidget.h"

#include "snapx/app/editionfeatures.h"

#if SNAPX_ENABLE_TEXT_TRANSLATION
#include "snapx/presentation/components/translationpagewidget.h"
#endif
#include "snapx/presentation/components/aboutpagewidget.h"
#include "snapx/presentation/components/settingspagewidget.h"
#include "snapx/presentation/components/clipboardhistorypagewidget.h"
#include "snapx/presentation/components/pinnedwindowmanagementpagewidget.h"
#include "snapx/presentation/settings/settingsregistry.h"
#include "snapx/presentation/settings/settingsruntimesession.h"
#include "snapx/presentation/styles/mainwindowcomponenttoken.h"
#include "snapx/presentation/styles/thememanager.h"

#include <QEasingCurve>
#include <QElapsedTimer>
#include <QDebug>
#include <QEvent>
#include <QPainter>
#include <QPixmap>
#include <QStackedWidget>
#include <QTimer>
#include <QVariantAnimation>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace {
class PageTransitionOverlay final : public QWidget {
  public:
    PageTransitionOverlay(const QPixmap& snapshot, const QBrush& background, QWidget* parent)
        : QWidget(parent), m_snapshot(snapshot), m_background(background) {
        setObjectName(QStringLiteral("pageTransitionOverlay"));
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
        setAutoFillBackground(false);
    }

    void setOpacity(qreal opacity) {
        m_opacity = opacity;
        update();
    }

  protected:
    void paintEvent(QPaintEvent*) override {
        if (m_opacity <= 0.001) {
            return;
        }
        QPainter painter(this);
        painter.setOpacity(m_opacity);
        painter.fillRect(rect(), m_background);
        if (!m_snapshot.isNull()) {
            painter.drawPixmap(rect(), m_snapshot);
        }
    }

  private:
    QPixmap m_snapshot;
    QBrush m_background;
    qreal m_opacity = 1.0;
};
} // namespace

ContentCardWidget::ContentCardWidget(
    const snow_shot::presentation::settings::SettingsRegistry& registry,
    snow_shot::presentation::settings::SettingsRuntimeSession& runtimeSession, QWidget* parent,
    SnowShotApiClient* translationClient)
    : QFrame(parent), m_registry(registry), m_runtimeSession(runtimeSession),
      m_translationClient(translationClient),
      m_colorScheme(snow_shot::presentation::styles::ThemeManager::instance().themeColorScheme()),
      m_backgroundBrush(m_colorScheme.map.colorBgContainer) {
    setFrameShape(QFrame::NoFrame);
    setLineWidth(0);
    setAutoFillBackground(false);

    auto* cardLayout = new QVBoxLayout(this);
    cardLayout->setContentsMargins(0, 0, 0, 0);
    cardLayout->setSpacing(0);

    m_stack = new QStackedWidget(this);
    m_stack->setFrameShape(QFrame::NoFrame);
    m_stack->setLineWidth(0);
    m_stack->setAutoFillBackground(false);

    cardLayout->addWidget(m_stack, 1);
    navigateTo(m_registry.defaultLocation());
#if SNAPX_ENABLE_EXTENDED_FEATURES
    auto& applicationStorage = snow_shot::storage::ApplicationStorage::instance();
    if (!applicationStorage.isInitialized()) {
        static_cast<void>(applicationStorage.initialize());
    }
    connect(&applicationStorage.configuration(),
            &snow_shot::storage::ConfigurationStore::valueChanged, this,
            [this](const QString& key, const QJsonValue&) {
                if (key == QStringLiteral("extended_features/translation_page_enabled") &&
                    m_currentLocation.pageId == QStringLiteral("translation") &&
                    !snow_shot::storage::ExtendedFeaturesSettings().translationPageEnabled()) {
                    navigateTo({QStringLiteral("text-recognition-translation"),
                                QStringLiteral("translation"),
                                {}});
                }
            });

#endif
    const auto& themeManager = snow_shot::presentation::styles::ThemeManager::instance();
    connect(&themeManager, &snow_shot::presentation::styles::ThemeManager::themeChanged, this,
            &ContentCardWidget::applyTheme);
    applyTheme(m_colorScheme);
}

ContentCardWidget::~ContentCardWidget() {
#if SNAPX_ENABLE_TEXT_TRANSLATION
    for (const auto& pagePtr : m_pageCache) {
        if (auto* page = qobject_cast<TranslationPageWidget*>(pagePtr.data())) {
            page->deactivate();
        }
    }
#endif
}

QString ContentCardWidget::currentRoute() const {
    const auto& catalog = m_registry.catalog();
    const auto* page = catalog.page(m_currentLocation.pageId);
    if (page != nullptr) {
        return page->route;
    }
    const auto* defaultPage = catalog.page(m_registry.defaultLocation().pageId);
    return defaultPage != nullptr ? defaultPage->route : QStringLiteral("/");
}

snow_shot::presentation::settings::SettingsLocation ContentCardWidget::currentLocation() const {
    return m_currentLocation;
}

QVector<snow_shot::presentation::settings::SettingsSectionSummary>
ContentCardWidget::currentSections() const {
    return m_registry.catalog().sectionSummaries(m_currentLocation.pageId);
}

void ContentCardWidget::setCurrentRoute(const QString& route) {
    const auto* page = m_registry.catalog().pageForRoute(route);
    navigateTo(page != nullptr
                   ? snow_shot::presentation::settings::SettingsLocation{page->id, {}, {}}
                   : snow_shot::presentation::settings::SettingsLocation{});
}

void ContentCardWidget::activateSection(const QString& sectionId) {
    navigateTo({m_currentLocation.pageId, sectionId, {}});
}

void ContentCardWidget::navigateTo(
    const snow_shot::presentation::settings::SettingsLocation& requested) {
    QElapsedTimer timer;
    timer.start();
    auto resolved = m_registry.catalog().resolveLocation(requested);
#if SNAPX_ENABLE_EXTENDED_FEATURES
    if (resolved.pageId == QStringLiteral("translation") &&
        !snow_shot::storage::ExtendedFeaturesSettings().translationPageEnabled()) {
        resolved = m_registry.catalog().resolveLocation(
            {QStringLiteral("text-recognition-translation"), QStringLiteral("translation"), {}});
    }
#endif
    const auto* pageDefinition = m_registry.catalog().page(resolved.pageId);
    if (pageDefinition == nullptr || m_stack == nullptr) {
        return;
    }

    const QString previousRoute = currentRoute();
    const QString previousPageId = m_currentLocation.pageId;

    const bool sameActivePage = m_activePage != nullptr && m_activePageId == resolved.pageId;
    bool wasCached = true;
    qint64 tCreate = 0;
    qint64 tSetCurrent = 0;
    qint64 tReveal = 0;
    qint64 tRouteSig = 0;
    qint64 tSectionSig = 0;
    qint64 tLocSig = 0;

    if (!sameActivePage) {
        QWidget* routeWidget = m_pageCache.value(resolved.pageId).data();
        if (routeWidget == nullptr) {
            wasCached = false;
            QElapsedTimer t;
            t.start();
            routeWidget = createPage(*pageDefinition);
            if (routeWidget == nullptr) {
                return;
            }
            m_pageCache.insert(resolved.pageId, routeWidget);
            m_stack->addWidget(routeWidget);
            tCreate = t.elapsed();
        }

        QPixmap previousSnapshot;
        if (!previousPageId.isEmpty() && isVisible() && m_activePage != nullptr &&
            m_activePage->isVisible() && m_stack->width() > 0 && m_stack->height() > 0) {
            if (auto* existing = findChild<QWidget*>(
                    QStringLiteral("pageTransitionOverlay"), Qt::FindDirectChildrenOnly)) {
                existing->hide();
                existing->deleteLater();
            }
            previousSnapshot = m_stack->grab();
        }

        QElapsedTimer t;
        t.start();
        m_stack->setUpdatesEnabled(false);
        m_activePage = routeWidget;
        m_activePageId = resolved.pageId;
        m_stack->setCurrentWidget(routeWidget);
        m_stack->setUpdatesEnabled(true);
        tSetCurrent = t.elapsed();

        m_pageLruOrder.removeAll(resolved.pageId);
        m_pageLruOrder.append(resolved.pageId);
        static constexpr int kMaxCachedPages = 3;
        while (m_pageCache.size() > kMaxCachedPages && !m_pageLruOrder.isEmpty()) {
            const QString oldestId = m_pageLruOrder.constFirst();
            if (oldestId == resolved.pageId) {
                break;
            }
            m_pageLruOrder.removeFirst();
            evictPage(oldestId);
        }

        if (!previousSnapshot.isNull()) {
            auto* overlay = new PageTransitionOverlay(previousSnapshot, m_backgroundBrush, this);
            overlay->setGeometry(m_stack->geometry());
            overlay->show();
            overlay->raise();

            auto* anim = new QVariantAnimation(overlay);
            anim->setDuration(150);
            anim->setStartValue(1.0);
            anim->setEndValue(0.0);
            anim->setEasingCurve(QEasingCurve::OutCubic);
            QPointer<PageTransitionOverlay> overlayGuard(overlay);
            QObject::connect(anim, &QVariantAnimation::valueChanged, overlay,
                             [overlayGuard](const QVariant& value) {
                                 if (overlayGuard != nullptr) {
                                     overlayGuard->setOpacity(value.toReal());
                                 }
                             });
            QObject::connect(anim, &QVariantAnimation::finished, overlay, [overlayGuard]() {
                if (overlayGuard != nullptr) {
                    overlayGuard->hide();
                    overlayGuard->deleteLater();
                }
            });
            anim->start(QAbstractAnimation::DeleteWhenStopped);
        }
    }

    m_currentLocation = resolved;
    if (auto* page = dynamic_cast<SettingsPageWidget*>(m_activePage.data()); page != nullptr) {
        QElapsedTimer t;
        t.start();
        page->reveal(requested.pageId == resolved.pageId ? requested : resolved);
        tReveal = t.elapsed();
    }

    if (previousPageId != resolved.pageId) {
        QElapsedTimer t;
        t.start();
        emit routeChanged(pageDefinition->route);
        tRouteSig = t.elapsed();
        t.restart();
        emit sectionListChanged();
        tSectionSig = t.elapsed();
    } else if (previousRoute != pageDefinition->route) {
        QElapsedTimer t;
        t.start();
        emit routeChanged(pageDefinition->route);
        tRouteSig = t.elapsed();
    }
    {
        QElapsedTimer t;
        t.start();
        emit locationChanged(m_currentLocation);
        tLocSig = t.elapsed();
    }

    qDebug().noquote() << QString("[PERF][navigateTo] \"%1\" total: %2 ms (cached=%3, create=%4, setCurrent=%5, reveal=%6, routeSig=%7, sectionSig=%8, locSig=%9)")
        .arg(resolved.pageId)
        .arg(timer.elapsed())
        .arg(wasCached)
        .arg(tCreate)
        .arg(tSetCurrent)
        .arg(tReveal)
        .arg(tRouteSig)
        .arg(tSectionSig)
        .arg(tLocSig);
}

QWidget* ContentCardWidget::createPage(
    const snow_shot::presentation::settings::SettingsPageDefinition& definition) {
    QWidget* page = nullptr;
    if (definition.kind == snow_shot::presentation::settings::SettingsPageKind::ScreenshotHistory) {
        page = new ClipboardHistoryPageWidget(m_stack);
    } else if (definition.kind == snow_shot::presentation::settings::SettingsPageKind::About) {
        page = new AboutPageWidget(m_stack);
    } else if (definition.kind ==
               snow_shot::presentation::settings::SettingsPageKind::PinnedWindowManagement) {
        auto* pinnedPage = new PinnedWindowManagementPageWidget(m_stack);
        connect(pinnedPage, &PinnedWindowManagementPageWidget::imageDragRequested, this,
                &ContentCardWidget::imageDragRequested);
        connect(pinnedPage, &PinnedWindowManagementPageWidget::stitchImagesRequested, this,
                &ContentCardWidget::pinnedWindowStitchImagesRequested);
        connect(pinnedPage, &PinnedWindowManagementPageWidget::splitRequested, this,
                &ContentCardWidget::pinnedWindowSplitRequested);
        connect(pinnedPage, &PinnedWindowManagementPageWidget::imageEditingRequested, this,
                &ContentCardWidget::pinnedWindowImageEditingRequested);
        connect(pinnedPage, &PinnedWindowManagementPageWidget::imageCompressionRequested, this,
                &ContentCardWidget::pinnedWindowImageCompressionRequested);
        page = pinnedPage;
    } else if (definition.kind == snow_shot::presentation::settings::SettingsPageKind::About) {
        page = new AboutPageWidget(m_stack);
    } else if (definition.kind ==
               snow_shot::presentation::settings::SettingsPageKind::Translation) {
#if SNAPX_ENABLE_TEXT_TRANSLATION
        auto* translationPage = new TranslationPageWidget(m_stack, m_translationClient);
        connect(translationPage, &TranslationPageWidget::closeWindowRequested, this,
                &ContentCardWidget::closeWindowRequested);
        page = translationPage;
#endif
    } else {
        auto* settingsPage =
            new SettingsPageWidget(m_registry, definition.id, m_runtimeSession, m_stack);
        QPointer<SettingsPageWidget> pageGuard(settingsPage);
        connect(settingsPage, &SettingsPageWidget::commandRequested, this,
                &ContentCardWidget::handleCommand);
        connect(settingsPage, &SettingsPageWidget::visibleSectionChanged, this,
                [this, pageGuard](const QString& sectionId) {
                    if (pageGuard == nullptr || sectionId.isEmpty() || m_stack == nullptr ||
                        m_activePage != pageGuard || m_stack->currentWidget() != pageGuard ||
                        m_currentLocation.pageId != pageGuard->pageId() ||
                        (m_currentLocation.sectionId == sectionId &&
                         m_currentLocation.itemId.isEmpty())) {
                        return;
                    }
                    m_currentLocation.sectionId = sectionId;
                    m_currentLocation.itemId.clear();
                    emit locationChanged(m_currentLocation);
                });
        page = settingsPage;
    }
    return page;
}

void ContentCardWidget::evictPage(const QString& pageId) {
    QWidget* page = m_pageCache.take(pageId).data();
    if (page == nullptr || page == m_activePage.data()) {
        return;
    }
#if SNAPX_ENABLE_TEXT_TRANSLATION
    if (auto* translationPage = qobject_cast<TranslationPageWidget*>(page)) {
        translationPage->deactivate();
    }
#endif
    if (m_stack != nullptr && m_stack->indexOf(page) >= 0) {
        m_stack->removeWidget(page);
    }
    QObject::disconnect(page, nullptr, this, nullptr);
    QObject::disconnect(&m_runtimeSession, nullptr, page, nullptr);
    QObject::disconnect(&snow_shot::presentation::styles::ThemeManager::instance(), nullptr, page,
                        nullptr);
    const QList<QObject*> descendants = page->findChildren<QObject*>();
    for (QObject* object : descendants) {
        QObject::disconnect(object, nullptr, this, nullptr);
        QObject::disconnect(object, nullptr, page, nullptr);
        QObject::disconnect(&m_runtimeSession, nullptr, object, nullptr);
        QObject::disconnect(&snow_shot::presentation::styles::ThemeManager::instance(), nullptr,
                            object, nullptr);
    }
    page->setParent(nullptr);
    page->deleteLater();
}

void ContentCardWidget::showTranslation(const QString& text) {
#if SNAPX_ENABLE_TEXT_TRANSLATION
    setCurrentRoute(QStringLiteral("/tools/translation"));
    if (auto* page = qobject_cast<TranslationPageWidget*>(m_activePage.data())) {
        page->setSourceText(text);
    }
#else
    Q_UNUSED(text);
#endif
}

void ContentCardWidget::showScreenshotSettings() {
    navigateTo({QStringLiteral("screenshots"), QStringLiteral("screenshot-settings"), {}});
}

void ContentCardWidget::showGeneralSettings() {
    navigateTo({QStringLiteral("general"), QStringLiteral("language"), {}});
}

void ContentCardWidget::handleCommand(
    const snow_shot::presentation::settings::SettingsCommand& command) {
    switch (command.kind) {
    case snow_shot::presentation::settings::SettingsCommandKind::CaptureScreenshot:
        emit screenshotRequested();
        break;
    case snow_shot::presentation::settings::SettingsCommandKind::ExecuteQuickAction:
        emit quickActionRequested(command.shortcutAction);
        break;
    case snow_shot::presentation::settings::SettingsCommandKind::BeginGlobalMouseDrag:
        emit globalMouseDragRequested(command.globalMouseAction);
        break;
    case snow_shot::presentation::settings::SettingsCommandKind::Navigate:
        navigateTo(command.location);
        break;
    }
}

void ContentCardWidget::applyTheme(
    const snow_shot::presentation::styles::ThemeColorScheme& scheme) {
    m_colorScheme = scheme;
    updateBackgroundBrush();
#if SNAPX_ENABLE_TEXT_TRANSLATION
    if (auto* page = qobject_cast<TranslationPageWidget*>(m_activePage.data())) {
        page->applyTheme(scheme);
    }
#endif

    // Generated settings pages subscribe to the theme themselves, including when
    // used outside this card. Do not deliver a second full-page theme pass.
    if (auto* pinnedPage =
            dynamic_cast<PinnedWindowManagementPageWidget*>(m_activePage.data());
        pinnedPage != nullptr) {
        pinnedPage->applyTheme(scheme);
    }
    update();
}

void ContentCardWidget::retranslateUi() {
    for (const auto& pagePtr : m_pageCache) {
#if SNAPX_ENABLE_TEXT_TRANSLATION
        if (auto* page = qobject_cast<TranslationPageWidget*>(pagePtr.data())) {
            page->retranslateUi();
        }
#endif
        // SettingsPageWidget handles its own LanguageChange event.
        if (auto* pinnedPage =
                dynamic_cast<PinnedWindowManagementPageWidget*>(pagePtr.data());
            pinnedPage != nullptr) {
            pinnedPage->retranslateUi();
        }
    }
    emit sectionListChanged();
}

void ContentCardWidget::setSkinMaskOpacity(qreal opacity) {
    const qreal normalized = std::isfinite(opacity) ? std::clamp(opacity, 0.0, 1.0) : 1.0;
    if (m_skinMaskOpacity == normalized) {
        return;
    }
    m_skinMaskOpacity = normalized;
    updateBackgroundBrush();
    update();
}

void ContentCardWidget::updateBackgroundBrush() {
    QColor background = m_colorScheme.map.colorBgLayout.isValid()
                            ? m_colorScheme.map.colorBgLayout
                            : m_colorScheme.map.colorBgContainer;
    if (m_skinMaskOpacity != 1.0) {
        background.setAlphaF(background.alphaF() * static_cast<float>(m_skinMaskOpacity));
    }
    m_backgroundBrush = QBrush(background);
}

void ContentCardWidget::changeEvent(QEvent* event) {
    QFrame::changeEvent(event);
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
}

void ContentCardWidget::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)
}

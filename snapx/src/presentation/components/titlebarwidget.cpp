#include "snapx/app/edition.h"
#include "snapx/presentation/components/titlebarwidget.h"

#include "snapx/presentation/components/icons/icons.h"
#include "snapx/presentation/styles/thememanager.h"
#include "snapx/presentation/styles/themecolorscheme.h"

#include "antd_icons.h"
#include "icon_renderer.h"
#include "widgets/button.h"
#include "widgets/navigation_menu.h"
#include "widgets/window_size_icon.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include <QAbstractButton>
#include <QApplication>
#include <QColor>
#include <QEnterEvent>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QLabel>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif
#include <QPixmap>
#include <QWindow>

namespace {
namespace outlined_icons = adqt::icons::antd::outlined;
namespace custom_icons = snow_shot::presentation::icons::custom;

QPixmap renderBrandLogo(int logicalHeight, const QColor& color, qreal devicePixelRatio) {
    if (logicalHeight <= 0 || !color.isValid()) {
        return {};
    }

    constexpr qreal aspectRatio = 380.0 / 100.0;
    const int logicalWidth =
        static_cast<int>(std::llround(static_cast<qreal>(logicalHeight) * aspectRatio));
    if (logicalWidth <= 0) {
        return {};
    }

    adqt::icons::IconRenderRequest request;
    request.logicalSize = QSize(logicalWidth, logicalHeight);
    request.devicePixelRatio = devicePixelRatio;
    const auto colors = adqt::icons::IconColors::primary(color);
    const auto logo = snow_shot::app::edition::isMini
                          ? custom_icons::outlined::MiniLogo(colors)
                          : custom_icons::outlined::Logo(colors);
    return adqt::icons::renderIconPixmap(logo, request);
}

#ifndef Q_OS_MACOS
enum class WindowButtonKind : std::uint8_t {
    Minimize,
    Maximize,
    Close,
};

#ifndef Q_OS_WIN
adqt::icons::IconRef windowControlIcon(WindowButtonKind kind) {
    switch (kind) {
    case WindowButtonKind::Minimize:
        return outlined_icons::Minus();
    case WindowButtonKind::Maximize:
        return outlined_icons::Border();
    case WindowButtonKind::Close:
        return outlined_icons::Close();
    default:
        return {};
    }
}

class WindowControlButton final : public adqt::widgets::AdButton {
  public:
    WindowControlButton(WindowButtonKind kind,
                        const snow_shot::presentation::styles::ThemeAliasMetricToken& metric,
                        QWidget* parent = nullptr)
        : adqt::widgets::AdButton(parent), m_kind(kind) {
        setButtonStyle(adqt::widgets::AdButton::ButtonStyle::Text);
        setSizeClass(adqt::widgets::AdButton::SizeClass::Small);
        setIconRef(windowControlIcon(m_kind));
        setIconSize(QSize(metric.fontSize, metric.fontSize));
        setFocusPolicy(Qt::NoFocus);
        setFixedSize(metric.controlHeightSM, metric.controlHeightSM);
        syncAccentRole();
    }

  protected:
    void enterEvent(QEnterEvent* event) override {
        adqt::widgets::AdButton::enterEvent(event);
        syncAccentRole();
    }

    void leaveEvent(QEvent* event) override {
        adqt::widgets::AdButton::leaveEvent(event);
        syncAccentRole();
    }

    void mousePressEvent(QMouseEvent* event) override {
        adqt::widgets::AdButton::mousePressEvent(event);
        syncAccentRole();
    }

    void mouseReleaseEvent(QMouseEvent* event) override {
        adqt::widgets::AdButton::mouseReleaseEvent(event);
        syncAccentRole();
    }

  private:
    void syncAccentRole() {
        const bool closeDangerState =
            m_kind == WindowButtonKind::Close && (underMouse() || isDown());
        setAccentRole(closeDangerState ? adqt::widgets::AdButton::AccentRole::Danger
                                       : adqt::widgets::AdButton::AccentRole::Neutral);
    }

    WindowButtonKind m_kind;
};

#else
// Windows caption geometry is independent of the app's content density.
constexpr int CAPTION_HEIGHT = 48;
constexpr int CAPTION_BUTTON_WIDTH = 46;
constexpr int CAPTION_ICON_SIZE = 10;

class WindowControlButton final : public QAbstractButton {
  public:
    WindowControlButton(WindowButtonKind kind,
                        const snow_shot::presentation::styles::ThemeAliasMetricToken&,
                        QWidget* parent = nullptr)
        : QAbstractButton(parent), m_kind(kind) {
        setFixedSize(CAPTION_BUTTON_WIDTH, CAPTION_HEIGHT);
        setFocusPolicy(Qt::NoFocus);
        setMouseTracking(true);
        if (kind == WindowButtonKind::Maximize) {
            setProperty("snowWindowCaptionHit", HTMAXBUTTON);
        }
    }

    void setMaximized(bool maximized) {
        m_maximized = maximized;
        update();
    }

  protected:
    void enterEvent(QEnterEvent* event) override {
        QAbstractButton::enterEvent(event);
        update();
    }

    void leaveEvent(QEvent* event) override {
        QAbstractButton::leaveEvent(event);
        update();
    }

    void paintEvent(QPaintEvent*) override {
        const auto& scheme =
            snow_shot::presentation::styles::ThemeManager::instance().themeColorScheme();
        const bool hovered = underMouse() || property("snowNativeCaptionHover").toBool();
        const bool active = window()->isActiveWindow();
        const bool dark = scheme.map.colorBgContainer.lightness() < 128;
        QColor foreground = active ? scheme.map.colorText : scheme.map.colorTextTertiary;
        QPainter painter(this);
        if (isDown() || hovered) {
            if (m_kind == WindowButtonKind::Close) {
                painter.fillRect(rect(), isDown() ? QColor(196, 43, 28) : QColor(232, 17, 35));
                foreground = Qt::white;
            } else {
                painter.fillRect(rect(), QColor(dark ? 255 : 0, dark ? 255 : 0, dark ? 255 : 0,
                                                isDown() ? 20 : 30));
            }
        }
        // Work in physical pixels: a 1 DIP SVG stroke becomes a soft 1.25/1.5 px
        // edge at fractional scaling. Snap both the glyph and its stroke width.
        const qreal scale = devicePixelRatioF();
        const int extent = qRound(CAPTION_ICON_SIZE * scale);
        const int stroke = std::max(1, qRound(scale));
        const auto deviceTransform = painter.deviceTransform();
        const QPointF origin(qRound((width() * scale - extent) / 2.0 + deviceTransform.dx()) -
                                 deviceTransform.dx(),
                             qRound((height() * scale - extent) / 2.0 + deviceTransform.dy()) -
                                 deviceTransform.dy());
        painter.scale(1.0 / scale, 1.0 / scale);
        painter.translate(origin);
        painter.setPen(QPen(foreground, stroke, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
        const qreal inset = stroke / 2.0;
        const QRectF box(inset, inset, extent - stroke, extent - stroke);
        switch (m_kind) {
        case WindowButtonKind::Minimize:
            painter.fillRect(QRectF(0, (extent - stroke) / 2, extent, stroke), foreground);
            break;
        case WindowButtonKind::Maximize:
            adqt::widgets::paintWindowSizeIcon(
                painter, extent, stroke, std::max(stroke + 1, qRound(2 * scale)), m_maximized);
            break;
        case WindowButtonKind::Close:
            painter.setRenderHint(QPainter::Antialiasing);
            painter.drawLine(box.topLeft(), box.bottomRight());
            painter.drawLine(box.topRight(), box.bottomLeft());
            break;
        }
    }

  private:
    WindowButtonKind m_kind;
    bool m_maximized = false;
};
#endif

void refreshWindowControlButtonTheme(QAbstractButton* button) {
    if (button != nullptr) {
        button->update();
    }
}
#endif
} // namespace

TitleBarWidget::TitleBarWidget(const snow_shot::presentation::styles::ThemeAliasMetricToken& metric,
                               QWidget* parent)
    : QFrame(parent), m_logoHeight(std::clamp(metric.fontSize + 18, 30, 34)) {
    setAutoFillBackground(true);
#ifdef Q_OS_WIN
    setFixedHeight(CAPTION_HEIGHT);
    m_applicationIcon = new QLabel(this);
    m_applicationIcon->setObjectName(QStringLiteral("windowSystemMenuIcon"));
    m_applicationIcon->hide();
    window()->installEventFilter(this);
#else
    setFixedHeight(std::max(metric.controlHeight + 10, 44));
#endif

    m_themeToggleButton = new adqt::widgets::AdButton(this);
    m_themeToggleButton->setObjectName(QStringLiteral("titleBarThemeToggleButton"));
    m_themeToggleButton->setButtonStyle(adqt::widgets::AdButton::ButtonStyle::Text);
    m_themeToggleButton->setAccentRole(adqt::widgets::AdButton::AccentRole::Neutral);
    m_themeToggleButton->setSizeClass(adqt::widgets::AdButton::SizeClass::Small);
    m_themeToggleButton->setFocusPolicy(Qt::NoFocus);
    m_themeToggleButton->setFixedSize(32, 30);
    m_themeToggleButton->setCursor(Qt::PointingHandCursor);
    connect(m_themeToggleButton, &adqt::widgets::AdButton::clicked, this, [this]() {
        QWidget* topWin = window();
        if (topWin != nullptr) {
            topWin->setUpdatesEnabled(false);
        }
        auto& themeManager = snow_shot::presentation::styles::ThemeManager::instance();
        const bool isDark =
            themeManager.themeColorScheme().appearance ==
            snow_shot::presentation::styles::ThemeAppearance::Dark;
        themeManager.setThemeAppearance(
            isDark ? snow_shot::presentation::styles::ThemeAppearance::Light
                   : snow_shot::presentation::styles::ThemeAppearance::Dark);
        if (topWin != nullptr) {
            topWin->setUpdatesEnabled(true);
            topWin->update();
        }
    });

#ifndef Q_OS_MACOS
    m_minimizeButton = new WindowControlButton(WindowButtonKind::Minimize, metric, this);
    m_maximizeButton = new WindowControlButton(WindowButtonKind::Maximize, metric, this);
    m_closeButton = new WindowControlButton(WindowButtonKind::Close, metric, this);
    m_minimizeButton->setObjectName(QStringLiteral("minimizeWindowButton"));
    m_maximizeButton->setObjectName(QStringLiteral("maximizeWindowButton"));
    m_closeButton->setObjectName(QStringLiteral("closeWindowButton"));
#endif

    auto* layout = new QHBoxLayout(this);
    m_layout = layout;
#ifdef Q_OS_WIN
    layout->setContentsMargins(180, 0, 0, 0);
    layout->setSpacing(0);
    layout->setDirection(QBoxLayout::LeftToRight);
#else
    layout->setContentsMargins(16, 0, metric.paddingSM + metric.borderRadiusXS, 0);
    layout->setSpacing(metric.marginXXS);
#endif

    m_searchSlot = new QWidget(this);
    m_searchSlot->setObjectName(QStringLiteral("titleBarSearchSlot"));
    m_searchSlot->setMaximumWidth(340);
    m_searchSlot->setMinimumWidth(180);
    m_searchSlot->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_searchSlot->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    auto* searchSlotLayout = new QHBoxLayout(m_searchSlot);
    searchSlotLayout->setContentsMargins(0, 0, 0, 0);
    searchSlotLayout->setSpacing(0);

    retranslateUi();
    layout->addStretch(1);
    layout->addWidget(m_searchSlot, 2, Qt::AlignVCenter);
    layout->addStretch(1);
    layout->addWidget(m_themeToggleButton, 0, Qt::AlignVCenter);
#ifndef Q_OS_MACOS
    layout->addWidget(m_minimizeButton);
    layout->addWidget(m_maximizeButton);
    layout->addWidget(m_closeButton);
#endif

    const auto& themeManager = snow_shot::presentation::styles::ThemeManager::instance();
    connect(&themeManager, &snow_shot::presentation::styles::ThemeManager::themeChanged, this,
            &TitleBarWidget::applyTheme);
    applyTheme(themeManager.themeColorScheme());
}

void TitleBarWidget::setCenterSearchWidget(QWidget* searchWidget) {
    if (m_searchSlot == nullptr || m_searchWidget == searchWidget) {
        return;
    }
    auto* slotLayout = qobject_cast<QHBoxLayout*>(m_searchSlot->layout());
    if (slotLayout == nullptr) {
        return;
    }
    while (QLayoutItem* item = slotLayout->takeAt(0)) {
        if (item->widget() != nullptr) {
            item->widget()->setParent(nullptr);
        }
        delete item;
    }
    m_searchWidget = searchWidget;
    if (m_searchWidget != nullptr) {
        m_searchWidget->setParent(m_searchSlot);
        slotLayout->addWidget(m_searchWidget);
        m_searchSlot->setAttribute(Qt::WA_TransparentForMouseEvents, false);
    } else {
        m_searchSlot->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    }
}

bool TitleBarWidget::event(QEvent* event) {
    const bool handled = QFrame::event(event);
#ifdef Q_OS_WIN
    if (event->type() == QEvent::DevicePixelRatioChange && m_applicationIcon != nullptr) {
        applyTheme(snow_shot::presentation::styles::ThemeManager::instance().themeColorScheme());
    }
#endif
    return handled;
}

void TitleBarWidget::changeEvent(QEvent* event) {
    QFrame::changeEvent(event);
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
}

void TitleBarWidget::mousePressEvent(QMouseEvent* event) {
#ifdef Q_OS_MACOS
    if (event->button() == Qt::LeftButton) {
        QWidget* topLevelWindow = window();
        if (topLevelWindow != nullptr && topLevelWindow->windowHandle() != nullptr &&
            topLevelWindow->windowHandle()->startSystemMove()) {
            event->accept();
            return;
        }
    }
#endif
    QFrame::mousePressEvent(event);
}

void TitleBarWidget::retranslateUi() {
    if (snow_shot::app::edition::isMini) {
        setAccessibleName(snow_shot::app::edition::productName());
        window()->setWindowTitle(snow_shot::app::edition::productName());
    }
    if (m_themeToggleButton != nullptr) {
        const QString themeTip = tr("Switch light / dark theme");
        m_themeToggleButton->setToolTip(themeTip);
        m_themeToggleButton->setAccessibleName(themeTip);
    }
#ifndef Q_OS_MACOS
    m_closeButton->setToolTip(tr("Close"));
    m_closeButton->setAccessibleName(tr("Close"));
    m_minimizeButton->setToolTip(tr("Minimize"));
    m_minimizeButton->setAccessibleName(tr("Minimize"));
    const QString maximizeText = m_maximized ? tr("Restore") : tr("Maximize");
    m_maximizeButton->setToolTip(maximizeText);
    m_maximizeButton->setAccessibleName(maximizeText);
#endif
}

void TitleBarWidget::paintEvent(QPaintEvent* event) {
    QFrame::paintEvent(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
#ifdef Q_OS_WIN
    const QColor color = window()->isActiveWindow()
                             ? m_logoColor
                             : snow_shot::presentation::styles::ThemeManager::instance()
                                   .themeColorScheme()
                                   .map.colorTextTertiary;
    const QPixmap wordmark = renderBrandLogo(m_logoHeight, color, devicePixelRatioF());
    const qreal scale = devicePixelRatioF();
    const qreal y = qRound((height() * scale - wordmark.height()) / 2.0) / scale;
    const int logoClipRight = m_searchSlot != nullptr
                                  ? std::max(16, m_searchSlot->x() - 12)
                                  : std::max(0, m_minimizeButton->x() - 32);
    painter.setClipRect(QRect(16, 0, logoClipRight, height()));
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter.drawPixmap(QPointF(16, y), wordmark);
    painter.setClipping(false);
    if (m_borderColor.isValid()) {
        painter.fillRect(QRect(0, height() - 1, width(), 1), m_borderColor);
    }
#else
    const QPixmap logoPixmap = renderBrandLogo(m_logoHeight, m_logoColor, devicePixelRatioF());
    if (!logoPixmap.isNull()) {
        const qreal devicePixelRatio =
            logoPixmap.devicePixelRatio() > 0.0 ? logoPixmap.devicePixelRatio() : 1.0;
        const int logoWidth = static_cast<int>(
            std::lround(static_cast<qreal>(logoPixmap.width()) / devicePixelRatio));
        const int logoHeight = static_cast<int>(
            std::lround(static_cast<qreal>(logoPixmap.height()) / devicePixelRatio));

        QWidget* topLevelWindow = window();
        const qreal windowCenterX = topLevelWindow != nullptr
                                        ? static_cast<qreal>(topLevelWindow->width()) / 2.0
                                        : static_cast<qreal>(width()) / 2.0;
        const qreal localCenterX =
            topLevelWindow != nullptr
                ? windowCenterX - static_cast<qreal>(mapTo(topLevelWindow, QPoint(0, 0)).x())
                : windowCenterX;

        painter.drawPixmap(
            QPointF(localCenterX - static_cast<qreal>(logoWidth) / 2.0,
                    (static_cast<qreal>(height()) - static_cast<qreal>(logoHeight)) / 2.0),
            logoPixmap);
    }
#endif
}

bool TitleBarWidget::eventFilter(QObject* watched, QEvent* event) {
#ifdef Q_OS_WIN
    if (watched == window() && event->type() == QEvent::ActivationChange) {
        applyTheme(snow_shot::presentation::styles::ThemeManager::instance().themeColorScheme());
    }
#endif
    return QFrame::eventFilter(watched, event);
}

void TitleBarWidget::applyTheme(const snow_shot::presentation::styles::ThemeColorScheme& scheme) {
    const bool dark =
        scheme.appearance == snow_shot::presentation::styles::ThemeAppearance::Dark;
    m_surfaceColor = dark ? QColor(0x10, 0x10, 0x12) : QColor(0xF0, 0xF0, 0xF2);
    m_borderColor = scheme.map.colorSplit;
    updateSkinMask();
    m_logoColor = dark ? QColor(0xFF, 0xFF, 0xFF) : QColor(0x18, 0x18, 0x1B);

    if (m_themeToggleButton != nullptr) {
        m_themeToggleButton->setIconRef(dark ? outlined_icons::Sun() : outlined_icons::Moon());
    }

#ifndef Q_OS_MACOS
    refreshWindowControlButtonTheme(m_minimizeButton);
    refreshWindowControlButtonTheme(m_maximizeButton);
    refreshWindowControlButtonTheme(m_closeButton);
#endif

    update();
}

void TitleBarWidget::setSkinMaskOpacity(qreal opacity) {
    const qreal normalized = std::isfinite(opacity) ? std::clamp(opacity, 0.0, 1.0) : 1.0;
    if (m_skinMaskOpacity == normalized) {
        return;
    }
    m_skinMaskOpacity = normalized;
    updateSkinMask();
}

void TitleBarWidget::updateSkinMask() {
    QPalette palette = this->palette();
    QColor background = m_surfaceColor;
    if (m_skinMaskOpacity != 1.0) {
        background.setAlphaF(background.alphaF() * static_cast<float>(m_skinMaskOpacity));
    }
    palette.setColor(QPalette::Window, background);
    setPalette(palette);
    update();
}

void TitleBarWidget::setMaximized(bool maximized) {
    if (m_maximized == maximized) {
        return;
    }

    m_maximized = maximized;
#ifdef Q_OS_WIN
    static_cast<WindowControlButton*>(m_maximizeButton)->setMaximized(maximized);
#endif
    retranslateUi();
}

QAbstractButton* TitleBarWidget::minimizeButton() const {
    return m_minimizeButton;
}

QAbstractButton* TitleBarWidget::maximizeButton() const {
    return m_maximizeButton;
}

QAbstractButton* TitleBarWidget::closeButton() const {
    return m_closeButton;
}

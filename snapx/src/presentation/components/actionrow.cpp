#include "snapx/presentation/components/actionrow.h"

#include "snapx/presentation/components/icons/iconrenderutils.h"
#include "snapx/presentation/styles/actionrowstyle.h"
#include "snapx/presentation/styles/mainwindowcomponenttoken.h"
#include "snapx/presentation/styles/thememanager.h"
#include "snapx/presentation/styles/uistyleconfig.h"

#include "theme/theme_manager.h"

#include <QEasingCurve>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QVariantAnimation>

ActionRow::ActionRow(
    const ActionRowConfig& config,
    const snow_shot::presentation::styles::ThemeAliasMetricToken& metric,
    const snow_shot::presentation::styles::MainWindowComponentMetricToken& mainWindowMetric,
    const snow_shot::presentation::styles::ThemeColorScheme& scheme, QWidget* parent)
    : AdButton(parent), m_compactPresentation(config.compactPresentation), m_colorScheme(scheme),
      m_titleIconRef(config.iconRef), m_rowState(config.rowState),
      m_titleIconSize(metric.fontSizeLG + metric.borderRadiusXS),
      m_rowBorderWidth(metric.lineWidth), m_rowBorderRadius(mainWindowMetric.cardRadius),
      m_useStableBorder(config.useStableBorder), m_disableRowChrome(config.disableRowChrome) {
    setAccessibleName(config.title);
    setButtonStyle((m_compactPresentation || m_disableRowChrome) ? ButtonStyle::Text
                                                               : ButtonStyle::Outline);
    setAccentRole(AccentRole::Primary);
    setShape(Shape::Rounded);
    const auto& scStyle = snow_shot::presentation::styles::UiStyleConfig::instance().values().shortcuts;
    setFixedHeight(m_compactPresentation
                       ? metric.controlHeight
                       : (m_disableRowChrome ? scStyle.rowHeight
                                             : metric.controlHeightLG + metric.paddingXXS));
    setCursor((m_compactPresentation || m_disableRowChrome) ? Qt::ArrowCursor
                                                            : Qt::PointingHandCursor);
    if (m_disableRowChrome) {
        setInteractionBackgroundVisible(false);
        m_hoverAnim = new QVariantAnimation(this);
        m_hoverAnim->setDuration(160);
        m_hoverAnim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_hoverAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& val) {
            m_hoverProgress = val.toReal();
            syncTitle();
        });
    }
    setFocusPolicy(Qt::NoFocus);
    setCheckable(false);
    setAttribute(Qt::WA_Hover, true);

    m_rowLayout = new QHBoxLayout(this);
    if (m_compactPresentation) {
        m_rowLayout->setContentsMargins(0, 0, 0, 0);
        m_rowLayout->setSpacing(metric.marginXS);
    } else {
        const int hPad = m_disableRowChrome ? scStyle.rowPaddingHorizontal : metric.padding;
        const int vPad = m_disableRowChrome ? scStyle.rowPaddingVertical : metric.paddingXXS;
        m_rowLayout->setContentsMargins(hPad, vPad, hPad, vPad);
        m_rowLayout->setSpacing(metric.marginXS + metric.borderRadiusXS);
    }
    if (m_disableRowChrome) {
        connect(&snow_shot::presentation::styles::UiStyleConfig::instance(),
                &snow_shot::presentation::styles::UiStyleConfig::styleChanged, this, [this]() {
                    const auto& s =
                        snow_shot::presentation::styles::UiStyleConfig::instance().values().shortcuts;
                    setFixedHeight(s.rowHeight);
                    if (m_rowLayout != nullptr) {
                        m_rowLayout->setContentsMargins(s.rowPaddingHorizontal, s.rowPaddingVertical,
                                                        s.rowPaddingHorizontal, s.rowPaddingVertical);
                    }
                });
    }

    auto* titleWrap = new QWidget(this);
    titleWrap->setAttribute(Qt::WA_TransparentForMouseEvents, !config.interactiveTitle);
    auto* titleLayout = new QHBoxLayout(titleWrap);
    titleLayout->setContentsMargins(0, 0, 0, 0);
    titleLayout->setSpacing(metric.marginXS);
    m_titleLabel = new QLabel(config.title, titleWrap);
    m_titleLabel->setAttribute(Qt::WA_TransparentForMouseEvents, !config.interactiveTitle);
    titleLayout->addWidget(m_titleLabel, 0, Qt::AlignVCenter);
    if (!m_compactPresentation && adqt::icons::isValid(m_titleIconRef)) {
        m_titleIcon = new QLabel(titleWrap);
        m_titleIcon->setObjectName(QStringLiteral("actionRowTitleIcon"));
        m_titleIcon->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        m_titleIcon->setFixedSize(m_titleIconSize, m_titleIconSize);
        titleLayout->addWidget(m_titleIcon, 0, Qt::AlignVCenter);
    }
    if (!m_compactPresentation) {
        titleLayout->addStretch(1);
    }
    m_rowLayout->addWidget(titleWrap, m_compactPresentation ? 0 : 1);

    const auto& themeManager = snow_shot::presentation::styles::ThemeManager::instance();
    connect(&themeManager, &snow_shot::presentation::styles::ThemeManager::themeChanged, this,
            [this](const auto& updatedScheme) { applyTheme(updatedScheme); });
    connect(&adqt::theme::ThemeManager::instance(), &adqt::theme::ThemeManager::themeChanged, this,
            [this] { update(); });
    syncTitle();
}

void ActionRow::setConfigurationButton(adqt::widgets::AdButton* button) {
    m_configurationButton = button;
    button->installEventFilter(this);
    m_rowLayout->addWidget(button, 0, m_compactPresentation ? Qt::AlignVCenter : Qt::AlignRight);
    if (m_compactPresentation) {
        m_rowLayout->addStretch(1);
    }
    syncTitle();
}

void ActionRow::applyTheme(const snow_shot::presentation::styles::ThemeColorScheme& scheme) {
    m_colorScheme = scheme;
    syncTitle();
    update();
}

void ActionRow::paintEvent(QPaintEvent*) {
    if (m_compactPresentation || m_disableRowChrome) {
        return;
    }
    QPainter painter(this);
    const bool configurationActive = isConfigurationButtonActive();
    snow_shot::presentation::styles::paintActionRow(
        painter, size(), m_colorScheme.map, m_rowState, isDown() && !configurationActive,
        underMouse() && !configurationActive, m_rowBorderRadius, m_rowBorderWidth,
        m_useStableBorder, snow_shot::presentation::styles::mainWindowBackgroundOpacity(this));
}

bool ActionRow::event(QEvent* event) {
    const bool handled = AdButton::event(event);
    const auto type = event->type();
    if (type == QEvent::Enter || type == QEvent::Leave || type == QEvent::MouseButtonPress ||
        type == QEvent::MouseButtonRelease || type == QEvent::DevicePixelRatioChange) {
        if (m_disableRowChrome && m_hoverAnim != nullptr &&
            (type == QEvent::Enter || type == QEvent::Leave)) {
            const bool hovered = (type == QEvent::Enter);
            m_hoverAnim->stop();
            m_hoverAnim->setStartValue(m_hoverProgress);
            m_hoverAnim->setEndValue(hovered ? 1.0 : 0.0);
            m_hoverAnim->start();
            if (m_configurationButton != nullptr) {
                if (hovered) {
                    if (!m_hasBaseConfigAccentRole) {
                        m_baseConfigAccentRole = m_configurationButton->accentRole();
                        m_hasBaseConfigAccentRole = true;
                    }
                    if (m_baseConfigAccentRole != AccentRole::Danger) {
                        m_configurationButton->setAccentRole(AccentRole::Primary);
                    }
                } else if (m_hasBaseConfigAccentRole) {
                    m_configurationButton->setAccentRole(m_baseConfigAccentRole);
                    m_hasBaseConfigAccentRole = false;
                }
            }
        }
        syncTitle();
        update();
    }
    return handled;
}

bool ActionRow::eventFilter(QObject* watched, QEvent* event) {
    const auto type = event->type();
    if (watched == m_configurationButton &&
        (type == QEvent::Enter || type == QEvent::Leave || type == QEvent::MouseButtonPress ||
         type == QEvent::MouseButtonRelease)) {
        syncTitle();
        update();
    }
    return AdButton::eventFilter(watched, event);
}

bool ActionRow::isConfigurationButtonActive() const {
    return m_configurationButton != nullptr &&
           (m_configurationButton->underMouse() || m_configurationButton->isDown());
}

void ActionRow::syncTitle() {
    if (m_titleLabel == nullptr) {
        return;
    }
    const bool configurationActive = isConfigurationButtonActive();
    QColor color = m_compactPresentation
                       ? m_colorScheme.map.colorText
                       : snow_shot::presentation::styles::actionRowColor(
                             m_rowState, isDown() && !configurationActive,
                             underMouse() && !configurationActive, m_colorScheme.map);
    if (m_disableRowChrome && m_hoverProgress > 0.01 && m_colorScheme.map.colorPrimary.isValid()) {
        const QColor base = m_colorScheme.map.colorText;
        const QColor target = m_colorScheme.map.colorPrimary;
        color = QColor(qRound(base.red() + (target.red() - base.red()) * m_hoverProgress),
                       qRound(base.green() + (target.green() - base.green()) * m_hoverProgress),
                       qRound(base.blue() + (target.blue() - base.blue()) * m_hoverProgress),
                       qRound(base.alpha() + (target.alpha() - base.alpha()) * m_hoverProgress));
    }
    QPalette labelPalette = m_titleLabel->palette();
    labelPalette.setColor(QPalette::WindowText, color);
    m_titleLabel->setPalette(labelPalette);
    QFont labelFont = m_titleLabel->font();
    labelFont.setPixelSize(m_colorScheme.metricAlias.fontSize);
    labelFont.setWeight(QFont::Normal);
    m_titleLabel->setFont(labelFont);
    if (m_titleIcon != nullptr) {
        m_titleIcon->setPixmap(snow_shot::presentation::icons::renderTintedIconPixmap(
            m_titleIconRef, QSize(m_titleIconSize, m_titleIconSize), devicePixelRatioF(), color));
    }
}

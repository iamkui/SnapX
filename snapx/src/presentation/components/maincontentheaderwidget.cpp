#include "snapx/presentation/components/maincontentheaderwidget.h"

#include "snapx/presentation/styles/thememanager.h"
#include "snapx/presentation/settings/settingsregistry.h"

#include <QAbstractButton>
#include <QEasingCurve>
#include <QEnterEvent>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPalette>
#include <QSizePolicy>
#include <QVariantAnimation>

#include <algorithm>
#include <cmath>

namespace {
class PillTabButton final : public QAbstractButton {
  public:
    PillTabButton(const QString& key, const QString& label, QWidget* parent = nullptr)
        : QAbstractButton(parent), m_key(key) {
        setText(label);
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setFixedHeight(26);
        setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    }

    QString key() const {
        return m_key;
    }

    void setTheme(const snow_shot::presentation::styles::ThemeColorScheme& scheme) {
        m_scheme = scheme;
        updateGeometry();
        update();
    }

    QSize sizeHint() const override {
        QFont f = font();
        f.setPixelSize(12);
        f.setWeight(QFont::DemiBold);
        const int textW = QFontMetrics(f).horizontalAdvance(text());
        return QSize(textW + 24, 26);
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
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const bool dark =
            m_scheme.appearance == snow_shot::presentation::styles::ThemeAppearance::Dark;
        const bool active = isChecked();
        const bool hovered = underMouse();

        if (hovered && !active) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(dark ? QColor(255, 255, 255, 10) : QColor(0, 0, 0, 8));
            painter.drawRoundedRect(QRectF(rect()), 6.0, 6.0);
        }

        QFont f = font();
        f.setPixelSize(12);
        f.setWeight(active ? QFont::DemiBold : QFont::Medium);
        painter.setFont(f);
        painter.setPen(active ? m_scheme.map.colorText : m_scheme.map.colorTextSecondary);
        painter.drawText(rect(), Qt::AlignCenter, text());
    }

  private:
    QString m_key;
    snow_shot::presentation::styles::ThemeColorScheme m_scheme;
};
} // namespace

class SegmentedPillBar final : public QFrame {
  public:
    explicit SegmentedPillBar(QWidget* parent = nullptr)
        : QFrame(parent), m_slideAnim(new QVariantAnimation(this)) {
        setObjectName(QStringLiteral("mainSectionTabs"));
        setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(3, 3, 3, 3);
        layout->setSpacing(4);
        m_slideAnim->setDuration(180);
        m_slideAnim->setEasingCurve(QEasingCurve::OutCubic);
        QObject::connect(m_slideAnim, &QVariantAnimation::valueChanged, this,
                         [this](const QVariant& value) {
                             m_indicatorRect = value.toRectF();
                             update();
                         });
    }

    void setSections(const QVector<snow_shot::presentation::settings::SettingsSectionSummary>& sections) {
        clear();
        for (const auto& section : sections) {
            if (section.id.trimmed().isEmpty()) {
                continue;
            }
            auto* btn = new PillTabButton(section.id, section.label, this);
            btn->setTheme(m_scheme);
            QObject::connect(btn, &QAbstractButton::clicked, this, [this, key = section.id]() {
                setCurrentKey(key);
                if (onTabClicked) {
                    onTabClicked(key);
                }
            });
            layout()->addWidget(btn);
            m_buttons.push_back(btn);
        }
        if (!m_buttons.isEmpty()) {
            setCurrentKey(m_buttons.first()->key());
        }
        setVisible(!m_buttons.isEmpty());
    }

    void setCurrentKey(const QString& key) {
        const QString prevKey = m_currentKey;
        m_currentKey = key;
        QRectF targetRect;
        for (auto* btn : m_buttons) {
            const bool active = (btn->key() == key);
            btn->setChecked(active);
            if (active) {
                targetRect = QRectF(btn->geometry());
            }
        }
        if (targetRect.isValid() && !targetRect.isEmpty()) {
            if (!m_indicatorRect.isValid() || m_indicatorRect.isEmpty() || prevKey == key ||
                !isVisible()) {
                m_slideAnim->stop();
                m_indicatorRect = targetRect;
                update();
            } else {
                m_slideAnim->stop();
                m_slideAnim->setStartValue(m_indicatorRect);
                m_slideAnim->setEndValue(targetRect);
                m_slideAnim->start();
            }
        }
    }

    QString currentKey() const {
        return m_currentKey;
    }

    int count() const {
        return static_cast<int>(m_buttons.size());
    }

    void applyTheme(const snow_shot::presentation::styles::ThemeColorScheme& scheme) {
        m_scheme = scheme;
        for (auto* btn : m_buttons) {
            btn->setTheme(scheme);
        }
        update();
    }

    std::function<void(const QString&)> onTabClicked;

  protected:
    void resizeEvent(QResizeEvent* event) override {
        QFrame::resizeEvent(event);
        for (auto* btn : m_buttons) {
            if (btn->key() == m_currentKey) {
                m_indicatorRect = QRectF(btn->geometry());
                update();
                break;
            }
        }
    }

    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        const bool dark =
            m_scheme.appearance == snow_shot::presentation::styles::ThemeAppearance::Dark;
        const QColor bg = dark ? QColor(0x10, 0x10, 0x12) : QColor(0xF0, 0xF0, 0xF2);
        const QColor border = m_scheme.map.colorBorderSecondary;
        painter.setPen(QPen(border, 1.0));
        painter.setBrush(bg);
        painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 9.0, 9.0);

        QRectF pillRect = m_indicatorRect;
        if (!pillRect.isValid() || pillRect.isEmpty()) {
            for (auto* btn : m_buttons) {
                if (btn->key() == m_currentKey) {
                    pillRect = QRectF(btn->geometry());
                    break;
                }
            }
        }
        if (pillRect.isValid() && !pillRect.isEmpty()) {
            if (!dark) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(QColor(0, 0, 0, 10));
                painter.drawRoundedRect(pillRect.adjusted(0, 1, 0, 1), 6.0, 6.0);
            }
            painter.setPen(Qt::NoPen);
            painter.setBrush(dark ? QColor(0x1C, 0x1C, 0x1F) : QColor(0xFF, 0xFF, 0xFF));
            painter.drawRoundedRect(pillRect, 6.0, 6.0);
        }
    }

  private:
    void clear() {
        for (auto* btn : m_buttons) {
            layout()->removeWidget(btn);
            delete btn;
        }
        m_buttons.clear();
        m_currentKey.clear();
    }

    QVector<PillTabButton*> m_buttons;
    QString m_currentKey;
    QRectF m_indicatorRect;
    QVariantAnimation* m_slideAnim = nullptr;
    snow_shot::presentation::styles::ThemeColorScheme m_scheme;
};

MainContentHeaderWidget::MainContentHeaderWidget(
    const snow_shot::presentation::styles::ThemeAliasMetricToken& metric, QWidget* parent)
    : QFrame(parent), m_titleLabel(new QLabel(this)), m_pillBar(new SegmentedPillBar(this)) {
    setObjectName(QStringLiteral("mainContentHeader"));
    setFrameShape(QFrame::NoFrame);
    setAutoFillBackground(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto* rootLayout = new QHBoxLayout(this);
    rootLayout->setContentsMargins(24, 14, 24, 10);
    rootLayout->setSpacing(metric.marginSM);

    QFont titleFont = m_titleLabel->font();
    titleFont.setPixelSize(16);
    titleFont.setWeight(QFont::Bold);
    m_titleLabel->setFont(titleFont);
    m_titleLabel->setObjectName(QStringLiteral("mainPageTitleLabel"));
    m_titleLabel->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    rootLayout->addWidget(m_titleLabel, 0, Qt::AlignVCenter);
    rootLayout->addStretch(1);

    m_pillBar->hide();
    m_pillBar->onTabClicked = [this](const QString& sectionId) {
        emit sectionRequested(sectionId);
    };
    rootLayout->addWidget(m_pillBar, 0, Qt::AlignVCenter);

    const auto& themeManager = snow_shot::presentation::styles::ThemeManager::instance();
    connect(&themeManager, &snow_shot::presentation::styles::ThemeManager::themeChanged, this,
            &MainContentHeaderWidget::applyTheme);
    applyTheme(themeManager.themeColorScheme());
}

QString MainContentHeaderWidget::currentSection() const {
    return m_pillBar != nullptr ? m_pillBar->currentKey() : QString();
}

void MainContentHeaderWidget::setPageTitle(const QString& title) {
    if (m_titleLabel != nullptr) {
        m_titleLabel->setText(title);
    }
    setVisible(!title.trimmed().isEmpty() || (m_pillBar != nullptr && m_pillBar->count() > 0));
}

void MainContentHeaderWidget::setSections(
    const QVector<snow_shot::presentation::settings::SettingsSectionSummary>& sections) {
    if (m_pillBar == nullptr) {
        return;
    }

    if (m_sections.size() == sections.size()) {
        bool identical = true;
        for (int i = 0; i < sections.size(); ++i) {
            if (m_sections[i].id != sections[i].id || m_sections[i].label != sections[i].label) {
                identical = false;
                break;
            }
        }
        if (identical) {
            return;
        }
    }

    m_sections = sections;
    m_pillBar->setSections(sections);
    setVisible((m_titleLabel != nullptr && !m_titleLabel->text().trimmed().isEmpty()) ||
               m_pillBar->count() > 0);
}

void MainContentHeaderWidget::setCurrentSection(const QString& sectionId) {
    if (m_pillBar == nullptr || m_pillBar->count() == 0) {
        return;
    }
    m_pillBar->setCurrentKey(sectionId);
}

void MainContentHeaderWidget::applyTheme(
    const snow_shot::presentation::styles::ThemeColorScheme& scheme) {
    m_surfaceColor = scheme.map.colorBgLayout.isValid() ? scheme.map.colorBgLayout
                                                        : scheme.map.colorBgContainer;
    if (m_titleLabel != nullptr) {
        QPalette titlePalette = m_titleLabel->palette();
        titlePalette.setColor(QPalette::WindowText, scheme.map.colorText);
        m_titleLabel->setPalette(titlePalette);
    }
    if (m_pillBar != nullptr) {
        m_pillBar->applyTheme(scheme);
    }
    updateSkinMask();
    updateLayoutMargins(scheme.metricAlias);
    update();
}

void MainContentHeaderWidget::setSkinMaskOpacity(qreal opacity) {
    const qreal normalized = std::isfinite(opacity) ? std::clamp(opacity, 0.0, 1.0) : 1.0;
    if (m_skinMaskOpacity == normalized) {
        return;
    }
    m_skinMaskOpacity = normalized;
    updateSkinMask();
}

void MainContentHeaderWidget::updateSkinMask() {
    QPalette headerPalette = palette();
    QColor background = m_surfaceColor;
    if (m_skinMaskOpacity != 1.0) {
        background.setAlphaF(background.alphaF() * static_cast<float>(m_skinMaskOpacity));
    }
    headerPalette.setColor(QPalette::Window, background);
    setPalette(headerPalette);
    update();
}

void MainContentHeaderWidget::updateLayoutMargins(
    const snow_shot::presentation::styles::ThemeAliasMetricToken&) {
    if (layout() == nullptr) {
        return;
    }
    layout()->setContentsMargins(24, 14, 24, 10);
}

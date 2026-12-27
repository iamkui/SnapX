#include "snapx/presentation/components/clipboardhistorypagewidget.h"

#include "snapx/presentation/components/clipboardexportwindow.h"
#include "snapx/presentation/components/clipboardpreviewwindow.h"
#include "snapx/presentation/styles/thememanager.h"
#include "snapx/presentation/styles/uistyleconfig.h"
#include "snapx/storage/applicationstorage.h"

#include "antd_icons.h"
#include "icon_renderer.h"
#include "widgets/button.h"
#include "widgets/input_line_edit.h"
#include "widgets/scroll_area.h"

#include <QApplication>
#include <QCheckBox>
#include <QDateTime>
#include <QDir>
#include <QDrag>
#include <QEasingCurve>
#include <QEnterEvent>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QPropertyAnimation>
#include <QResizeEvent>
#include <QSaveFile>
#include <QScrollArea>
#include <QScrollBar>
#include <QShowEvent>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <functional>

namespace {
namespace outlined_icons = adqt::icons::antd::outlined;
namespace filled_icons = adqt::icons::antd::filled;
namespace storage = snow_shot::storage;
using presentation_export = snow_shot::presentation::ClipboardExportWindow;
using presentation_preview = snow_shot::presentation::ClipboardPreviewWindow;

constexpr int kThumbMaxHeight = 120;
constexpr int kMaxBatchSelection = 100;

QString formatShortTime(const QDateTime& utc) {
    if (!utc.isValid()) {
        return {};
    }
    const QDateTime local = utc.toLocalTime();
    if (local.date() == QDate::currentDate()) {
        return local.toString(QStringLiteral("HH:mm"));
    }
    return local.toString(QStringLiteral("MM/dd"));
}

QString categoryKey(ClipboardHistoryPageWidget::Category cat) {
    switch (cat) {
    case ClipboardHistoryPageWidget::Category::All:
        return QStringLiteral("all");
    case ClipboardHistoryPageWidget::Category::Text:
        return QStringLiteral("text");
    case ClipboardHistoryPageWidget::Category::Color:
        return QStringLiteral("color");
    case ClipboardHistoryPageWidget::Category::Image:
        return QStringLiteral("image");
    case ClipboardHistoryPageWidget::Category::File:
        return QStringLiteral("file");
    case ClipboardHistoryPageWidget::Category::Favorites:
        return QStringLiteral("favorites");
    }
    return QStringLiteral("all");
}

std::optional<ClipboardHistoryPageWidget::Category> categoryFromKey(const QString& key) {
    if (key == QLatin1String("all"))
        return ClipboardHistoryPageWidget::Category::All;
    if (key == QLatin1String("text"))
        return ClipboardHistoryPageWidget::Category::Text;
    if (key == QLatin1String("color"))
        return ClipboardHistoryPageWidget::Category::Color;
    if (key == QLatin1String("image"))
        return ClipboardHistoryPageWidget::Category::Image;
    if (key == QLatin1String("file"))
        return ClipboardHistoryPageWidget::Category::File;
    if (key == QLatin1String("favorites"))
        return ClipboardHistoryPageWidget::Category::Favorites;
    return std::nullopt;
}

class ConstrainedListWidget final : public QWidget {
  public:
    using QWidget::QWidget;

    QSize sizeHint() const override { return QSize(0, QWidget::sizeHint().height()); }
    QSize minimumSizeHint() const override { return QSize(0, QWidget::minimumSizeHint().height()); }
};

class SnapDeskCardFrame final : public QFrame {
  public:
    explicit SnapDeskCardFrame(QString recordId, QWidget* parent = nullptr)
        : QFrame(parent), m_recordId(std::move(recordId)) {
        setAttribute(Qt::WA_Hover, true);
        setMouseTracking(true);
        setFocusPolicy(Qt::ClickFocus);
        setCursor(Qt::PointingHandCursor);
        setContentsMargins(0, 2, 0, 2);

        m_hoverAnim = new QVariantAnimation(this);
        m_hoverAnim->setDuration(150);
        m_hoverAnim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_hoverAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& val) {
            m_hoverLift = val.toReal();
            update();
        });
    }

    const QString& recordId() const { return m_recordId; }

    QSize sizeHint() const override { return QSize(0, QFrame::sizeHint().height()); }
    QSize minimumSizeHint() const override { return QSize(0, QFrame::minimumSizeHint().height()); }

    void setCardPalette(const QColor& bg, const QColor& border, const QColor& hoverBorder) {
        m_bgColor = bg;
        m_borderColor = border;
        m_hoverBorderColor = hoverBorder;
        update();
    }

    void setPinned(bool pinned) {
        if (m_pinned != pinned) {
            m_pinned = pinned;
            update();
        }
    }

    void setCheckBoxWidget(QWidget* checkBox) {
        m_checkBox = checkBox;
        if (!m_checkBox) {
            return;
        }
        m_checkOpacity = new QGraphicsOpacityEffect(m_checkBox);
        m_checkOpacity->setOpacity(m_selected || m_focused ? 1.0 : 0.0);
        m_checkBox->setGraphicsEffect(m_checkOpacity);
        m_checkBox->setAttribute(Qt::WA_TransparentForMouseEvents, !(m_selected || m_focused));

        m_checkAnim = new QPropertyAnimation(m_checkOpacity, "opacity", this);
        m_checkAnim->setDuration(140);
        m_checkAnim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_checkAnim, &QPropertyAnimation::finished, this, [this] {
            if (m_checkBox && m_checkOpacity) {
                m_checkBox->setAttribute(Qt::WA_TransparentForMouseEvents,
                                         m_checkOpacity->opacity() < 0.15);
            }
        });
    }

    void setActionsWidget(QWidget* actions) {
        m_actions = actions;
        if (!m_actions) {
            return;
        }
        m_opacity = new QGraphicsOpacityEffect(m_actions);
        m_opacity->setOpacity(m_selected || m_focused ? 1.0 : 0.0);
        m_actions->setGraphicsEffect(m_opacity);
        m_actions->setAttribute(Qt::WA_TransparentForMouseEvents, !(m_selected || m_focused));

        m_anim = new QPropertyAnimation(m_opacity, "opacity", this);
        m_anim->setDuration(140);
        m_anim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_anim, &QPropertyAnimation::finished, this, [this] {
            if (m_actions && m_opacity) {
                m_actions->setAttribute(Qt::WA_TransparentForMouseEvents,
                                        m_opacity->opacity() < 0.15);
            }
        });
    }

        void setVisualState(bool selected, bool focused) {
        m_selected = selected;
        m_focused = focused;
        if (auto* cb = qobject_cast<QCheckBox*>(m_checkBox)) {
            if (cb->isChecked() != selected) {
                cb->blockSignals(true);
                cb->setChecked(selected);
                cb->blockSignals(false);
            }
        }
        syncActionVisibility();
    }

    std::function<void(Qt::KeyboardModifiers)> onClick;
    std::function<void()> onDoubleClick;
    std::function<void(const QPoint& globalPos)> onContextMenu;
    std::function<void()> onDragOut;

  protected:
    void enterEvent(QEnterEvent* event) override {
        m_hovered = true;
        syncActionVisibility();
        animateHover(1.0);
        QFrame::enterEvent(event);
    }

    void leaveEvent(QEvent* event) override {
        m_hovered = false;
        syncActionVisibility();
        animateHover(0.0);
        QFrame::leaveEvent(event);
    }

    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        const qreal lift = 2.0 * m_hoverLift;
        const QRectF cardRect =
            QRectF(rect()).adjusted(0.5, 2.5 - lift, -0.5, -2.5 - lift);
        if (m_hoverLift > 0.01) {
            QColor shadow(0, 0, 0, qRound(18.0 * m_hoverLift));
            painter.setPen(Qt::NoPen);
            painter.setBrush(shadow);
            painter.drawRoundedRect(cardRect.translated(0.0, 2.0), 8.0, 8.0);
        }
        QColor border = m_borderColor;
        if (!m_selected && !m_focused && m_hoverLift > 0.01) {
            border.setAlpha(qRound(border.alpha() * (1.0 - m_hoverLift)));
        }
        painter.setBrush(m_bgColor.isValid() ? m_bgColor : QColor(0xF8, 0xFA, 0xFC));
        if (border.alpha() > 0) {
            painter.setPen(QPen(border, 1.0));
        } else {
            painter.setPen(Qt::NoPen);
        }
        const qreal radius =
            snow_shot::presentation::styles::UiStyleConfig::instance().values().clipboard.cardRadius;
        painter.drawRoundedRect(cardRect, radius, radius);

        if (m_pinned) {
            const qreal badgeAlpha = (m_selected || m_focused) ? 0.0 : std::clamp(1.0 - m_hoverLift, 0.0, 1.0);
            if (badgeAlpha > 0.01) {
                const auto& cbStyle =
                    snow_shot::presentation::styles::UiStyleConfig::instance().values().clipboard;
                constexpr qreal kBadgeSize = 20.0;
                constexpr qreal kIconSize = 12.0;
                const QRectF badgeRect(cardRect.right() - cbStyle.cardPaddingHorizontal - kBadgeSize,
                                       cardRect.top() + cbStyle.cardPaddingVertical - 2.0,
                                       kBadgeSize, kBadgeSize);
                painter.save();
                painter.setOpacity(badgeAlpha);
                painter.setPen(Qt::NoPen);
                painter.setBrush(QColor(0xF5, 0x9E, 0x0B, 28));
                painter.drawRoundedRect(badgeRect, 5.0, 5.0);
                const QRectF iconRect(badgeRect.center().x() - kIconSize / 2.0,
                                      badgeRect.center().y() - kIconSize / 2.0,
                                      kIconSize, kIconSize);
                adqt::icons::paintIcon(
                    &painter,
                    filled_icons::Star(adqt::icons::IconColors::primary(QColor(0xF5, 0x9E, 0x0B))),
                    iconRect);
                painter.restore();
            }
        }
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton) {
            m_pressPos = event->pos();
            m_pressArmed = true;
        }
        QFrame::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent* event) override {
        if (m_pressArmed && (event->buttons() & Qt::LeftButton)) {
            if ((event->pos() - m_pressPos).manhattanLength() >=
                QApplication::startDragDistance() + 4) {
                m_pressArmed = false;
                if (onDragOut) {
                    onDragOut();
                    return;
                }
            }
        }
        QFrame::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton && m_pressArmed) {
            m_pressArmed = false;
            if (onClick) {
                onClick(event->modifiers());
                event->accept();
                return;
            }
        }
        m_pressArmed = false;
        QFrame::mouseReleaseEvent(event);
    }

    void mouseDoubleClickEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton && onDoubleClick) {
            m_pressArmed = false;
            onDoubleClick();
            event->accept();
            return;
        }
        QFrame::mouseDoubleClickEvent(event);
    }

    void contextMenuEvent(QContextMenuEvent* event) override {
        if (onContextMenu) {
            onContextMenu(event->globalPos());
            event->accept();
            return;
        }
        QFrame::contextMenuEvent(event);
    }

  private:
    void syncActionVisibility() {
        const bool show = m_hovered || m_selected || m_focused;
        if (m_actions && m_opacity && m_anim) {
            if (show) {
                m_actions->setAttribute(Qt::WA_TransparentForMouseEvents, false);
            }
            m_anim->stop();
            m_anim->setStartValue(m_opacity->opacity());
            m_anim->setEndValue(show ? 1.0 : 0.0);
            m_anim->start();
        }
        if (m_checkBox && m_checkOpacity && m_checkAnim) {
            if (show) {
                m_checkBox->setAttribute(Qt::WA_TransparentForMouseEvents, false);
            }
            m_checkAnim->stop();
            m_checkAnim->setStartValue(m_checkOpacity->opacity());
            m_checkAnim->setEndValue(show ? 1.0 : 0.0);
            m_checkAnim->start();
        }
    }

    void animateHover(qreal target) {
        if (!m_hoverAnim) {
            return;
        }
        m_hoverAnim->stop();
        m_hoverAnim->setStartValue(m_hoverLift);
        m_hoverAnim->setEndValue(target);
        m_hoverAnim->start();
    }

    QString m_recordId;
    QWidget* m_actions = nullptr;
    QGraphicsOpacityEffect* m_opacity = nullptr;
    QPropertyAnimation* m_anim = nullptr;
    QWidget* m_checkBox = nullptr;
    QGraphicsOpacityEffect* m_checkOpacity = nullptr;
    QPropertyAnimation* m_checkAnim = nullptr;
    QVariantAnimation* m_hoverAnim = nullptr;
    qreal m_hoverLift = 0.0;
    bool m_pinned = false;
    QColor m_bgColor{0xF8, 0xFA, 0xFC};
    QColor m_borderColor{0xE5, 0xE7, 0xEB};
    QColor m_hoverBorderColor{0x3B, 0x5B, 0xDB};
    QPoint m_pressPos;
    bool m_pressArmed = false;
    bool m_hovered = false;
    bool m_selected = false;
    bool m_focused = false;
};

} // namespace

ClipboardHistoryPageWidget::ClipboardHistoryPageWidget(QWidget* parent) : QWidget(parent) {
    m_categoryOrder = {
        Category::All,   Category::Text,  Category::Color,
        Category::Image, Category::File,  Category::Favorites,
    };
    loadCategoryOrder();

    const auto& cbStyle =
        snow_shot::presentation::styles::UiStyleConfig::instance().values().clipboard;
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(cbStyle.pagePaddingHorizontal, cbStyle.pagePaddingTop,
                             cbStyle.pagePaddingHorizontal, cbStyle.pagePaddingBottom);
    root->setSpacing(8);

    // 1. Top bar (Search + Pin + Close)
    m_topBar = new QWidget(this);
    m_topBar->setFixedHeight(32);
    m_topBar->installEventFilter(this);
    auto* topLayout = new QHBoxLayout(m_topBar);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(6);

    m_searchEdit = new adqt::widgets::AdLineEdit(m_topBar);
    m_searchEdit->setFixedHeight(28);
    m_searchEdit->setAllowClear(true);
    m_searchEdit->addAction(adqt::icons::makeIcon(outlined_icons::Search()),
                            QLineEdit::LeadingPosition);
    connect(m_searchEdit, &QLineEdit::returnPressed, this, [this] {
        if (!m_selectedIds.isEmpty()) {
            copySelectedRecords(m_pasteAfterCopy);
        } else if (!m_focusedId.isEmpty()) {
            activateSingleRecord(m_focusedId);
        } else if (!m_filteredIds.isEmpty()) {
            activateSingleRecord(m_filteredIds.first());
        }
    });
    topLayout->addWidget(m_searchEdit, 1);

    m_pinWindowButton = new adqt::widgets::AdButton(m_topBar);
    m_pinWindowButton->setButtonStyle(adqt::widgets::AdButton::ButtonStyle::Text);
    m_pinWindowButton->setFixedSize(28, 28);
    m_pinWindowButton->setIconRef(outlined_icons::Pushpin());
    topLayout->addWidget(m_pinWindowButton);

    m_closeWindowButton = new adqt::widgets::AdButton(m_topBar);
    m_closeWindowButton->setButtonStyle(adqt::widgets::AdButton::ButtonStyle::Text);
    m_closeWindowButton->setFixedSize(28, 28);
    m_closeWindowButton->setIconRef(outlined_icons::Close());
    topLayout->addWidget(m_closeWindowButton);
    root->addWidget(m_topBar);

    // 2. Paused banner
    m_pausedBanner = new QWidget(this);
    m_pausedBanner->setFixedHeight(32);
    m_pausedBanner->setMaximumHeight(0);
    m_pausedBanner->hide();
    m_pausedAnim = new QPropertyAnimation(m_pausedBanner, "maximumHeight", this);
    m_pausedAnim->setDuration(160);
    m_pausedAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_pausedAnim, &QPropertyAnimation::finished, this, [this] {
        if (m_pausedBanner && m_pausedBanner->maximumHeight() == 0) {
            m_pausedBanner->hide();
        }
    });
    auto* pausedLayout = new QHBoxLayout(m_pausedBanner);
    pausedLayout->setContentsMargins(10, 4, 8, 4);
    pausedLayout->setSpacing(8);
    m_pausedLabel = new QLabel(m_pausedBanner);
    m_resumeButton = new adqt::widgets::AdButton(m_pausedBanner);
    m_resumeButton->setButtonStyle(adqt::widgets::AdButton::ButtonStyle::Solid);
    m_resumeButton->setAccentRole(adqt::widgets::AdButton::AccentRole::Primary);
    m_resumeButton->setFixedHeight(24);
    pausedLayout->addWidget(m_pausedLabel);
    pausedLayout->addStretch();
    pausedLayout->addWidget(m_resumeButton);
    root->addWidget(m_pausedBanner);

    // 3. Horizontally scrollable, reorderable category pills
    m_categoryScroll = new adqt::widgets::AdScrollArea(this);
    m_categoryScroll->setWidgetResizable(true);
    m_categoryScroll->setFixedHeight(34);
    m_categoryScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_categoryScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_categoryScroll->setFrameShape(QFrame::NoFrame);
    m_categoryScroll->viewport()->installEventFilter(this);

    m_categoryContainer = new QWidget(m_categoryScroll);
    m_categoryLayout = new QHBoxLayout(m_categoryContainer);
    m_categoryLayout->setContentsMargins(0, 2, 0, 2);
    m_categoryLayout->setSpacing(4);
    m_categoryScroll->setWidget(m_categoryContainer);
    root->addWidget(m_categoryScroll);

    // 4. Scrollable card list
    m_scrollArea = new QScrollArea(this);
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setFrameShape(QFrame::NoFrame);
    m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scrollArea->viewport()->installEventFilter(this);
    m_listContainer = new ConstrainedListWidget(m_scrollArea);
    m_listContainer->setMinimumWidth(0);
    m_listLayout = new QVBoxLayout(m_listContainer);
    m_listLayout->setContentsMargins(0, 2, 0, 2);
    m_listLayout->setSpacing(cbStyle.listSpacing);
    m_scrollArea->setWidget(m_listContainer);
    root->addWidget(m_scrollArea, 1);

    m_emptyLabel = new QLabel(this);
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setWordWrap(true);
    root->addWidget(m_emptyLabel, 1);

    // 5. Fixed bottom bar (normal / confirm-clear / batch-selection)
    m_bottomBar = new QWidget(this);
    m_bottomBar->setFixedHeight(36);
    m_bottomBar->installEventFilter(this);
    auto* bottomRoot = new QHBoxLayout(m_bottomBar);
    bottomRoot->setContentsMargins(0, 4, 0, 0);
    bottomRoot->setSpacing(4);

    // Normal footer
    m_normalFooter = new QWidget(m_bottomBar);
    auto* normalLayout = new QHBoxLayout(m_normalFooter);
    normalLayout->setContentsMargins(0, 0, 0, 0);
    normalLayout->setSpacing(4);
    m_countLabel = new QLabel(m_normalFooter);
    m_pasteModeButton = new adqt::widgets::AdButton(m_normalFooter);
    m_pasteModeButton->setButtonStyle(adqt::widgets::AdButton::ButtonStyle::Text);
    m_pasteModeButton->setFixedHeight(26);
    m_refreshButton = new adqt::widgets::AdButton(m_normalFooter);
    m_refreshButton->setButtonStyle(adqt::widgets::AdButton::ButtonStyle::Text);
    m_refreshButton->setFixedSize(26, 26);
    m_refreshButton->setIconRef(outlined_icons::Reload());
    m_pauseButton = new adqt::widgets::AdButton(m_normalFooter);
    m_pauseButton->setButtonStyle(adqt::widgets::AdButton::ButtonStyle::Text);
    m_pauseButton->setFixedSize(26, 26);
    normalLayout->addWidget(m_countLabel);
    normalLayout->addStretch();
    normalLayout->addWidget(m_pasteModeButton);
    normalLayout->addWidget(m_refreshButton);
    normalLayout->addWidget(m_pauseButton);
    bottomRoot->addWidget(m_normalFooter, 1);

    // Confirm clear footer
    m_confirmFooter = new QWidget(m_bottomBar);
    auto* confirmLayout = new QHBoxLayout(m_confirmFooter);
    confirmLayout->setContentsMargins(0, 0, 0, 0);
    confirmLayout->setSpacing(6);
    m_confirmLabel = new QLabel(m_confirmFooter);
    m_confirmYesButton = new adqt::widgets::AdButton(m_confirmFooter);
    m_confirmYesButton->setButtonStyle(adqt::widgets::AdButton::ButtonStyle::Solid);
    m_confirmYesButton->setAccentRole(adqt::widgets::AdButton::AccentRole::Danger);
    m_confirmYesButton->setFixedHeight(26);
    m_confirmNoButton = new adqt::widgets::AdButton(m_confirmFooter);
    m_confirmNoButton->setFixedHeight(26);
    confirmLayout->addWidget(m_confirmLabel);
    confirmLayout->addStretch();
    confirmLayout->addWidget(m_confirmYesButton);
    confirmLayout->addWidget(m_confirmNoButton);
    m_confirmFooter->hide();
    bottomRoot->addWidget(m_confirmFooter, 1);

    // Batch selection footer
    m_batchFooter = new QWidget(m_bottomBar);
    auto* batchLayout = new QHBoxLayout(m_batchFooter);
    batchLayout->setContentsMargins(0, 0, 0, 0);
    batchLayout->setSpacing(4);
    m_selectAllButton = new adqt::widgets::AdButton(m_batchFooter);
    m_selectAllButton->setButtonStyle(adqt::widgets::AdButton::ButtonStyle::Text);
    m_selectAllButton->setFixedSize(26, 26);
    m_selectAllButton->setIconRef(outlined_icons::CheckSquare());
    m_selectedCountLabel = new QLabel(m_batchFooter);
    m_combineCopyButton = new adqt::widgets::AdButton(m_batchFooter);
    m_combineCopyButton->setButtonStyle(adqt::widgets::AdButton::ButtonStyle::Solid);
    m_combineCopyButton->setAccentRole(adqt::widgets::AdButton::AccentRole::Primary);
    m_combineCopyButton->setFixedHeight(26);
    m_combineExportButton = new adqt::widgets::AdButton(m_batchFooter);
    m_combineExportButton->setFixedHeight(26);
    m_deleteSelectedButton = new adqt::widgets::AdButton(m_batchFooter);
    m_deleteSelectedButton->setButtonStyle(adqt::widgets::AdButton::ButtonStyle::Text);
    m_deleteSelectedButton->setAccentRole(adqt::widgets::AdButton::AccentRole::Danger);
    m_deleteSelectedButton->setFixedSize(26, 26);
    m_deleteSelectedButton->setIconRef(outlined_icons::IconDelete());
    batchLayout->addWidget(m_selectAllButton);
    batchLayout->addWidget(m_selectedCountLabel);
    batchLayout->addStretch();
    batchLayout->addWidget(m_combineCopyButton);
    batchLayout->addWidget(m_combineExportButton);
    batchLayout->addWidget(m_deleteSelectedButton);
    m_batchFooter->hide();
    bottomRoot->addWidget(m_batchFooter, 1);

    m_clearButton = new adqt::widgets::AdButton(m_bottomBar);
    m_clearButton->setButtonStyle(adqt::widgets::AdButton::ButtonStyle::Text);
    m_clearButton->setFixedSize(26, 26);
    m_clearButton->setIconRef(outlined_icons::Clear());
    bottomRoot->addWidget(m_clearButton);

    root->addWidget(m_bottomBar);

    m_searchDebounce = new QTimer(this);
    m_searchDebounce->setSingleShot(true);
    m_searchDebounce->setInterval(180);
    connect(m_searchDebounce, &QTimer::timeout, this, &ClipboardHistoryPageWidget::rebuildList);
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this](const QString&) {
        m_searchDebounce->start();
    });

    connect(m_pinWindowButton, &QAbstractButton::clicked, this,
            &ClipboardHistoryPageWidget::toggleWindowPinRequested);
    connect(m_closeWindowButton, &QAbstractButton::clicked, this,
            &ClipboardHistoryPageWidget::closeWindowRequested);
    connect(m_resumeButton, &QAbstractButton::clicked, this, [] {
        storage::ClipboardHistoryService::instance().setPaused(false);
    });
    connect(m_pasteModeButton, &QAbstractButton::clicked, this, [this] {
        m_pasteAfterCopy = !m_pasteAfterCopy;
        retranslateUi();
    });
    connect(m_refreshButton, &QAbstractButton::clicked, this, [this] {
        m_historyDirty = true;
        refresh();
    });
    connect(m_pauseButton, &QAbstractButton::clicked, this, [] {
        auto& svc = storage::ClipboardHistoryService::instance();
        svc.setPaused(!svc.isPaused());
    });
    connect(m_clearButton, &QAbstractButton::clicked, this, [this] {
        if (!m_selectedIds.isEmpty()) {
            clearSelection();
        } else {
            confirmClearAll(true);
        }
    });
    connect(m_confirmNoButton, &QAbstractButton::clicked, this, [this] { confirmClearAll(false); });
    connect(m_confirmYesButton, &QAbstractButton::clicked, this, [this] {
        confirmClearAll(false);
        storage::ClipboardHistoryService::instance().clear(true);
    });
    connect(m_selectAllButton, &QAbstractButton::clicked, this, [this] {
        const bool allSelected =
            !m_filteredIds.isEmpty() &&
            std::all_of(m_filteredIds.cbegin(), m_filteredIds.cend(),
                        [this](const QString& id) { return m_selectedIds.contains(id); });
        if (allSelected) {
            clearSelection();
        } else {
            for (const QString& id : m_filteredIds) {
                if (m_selectedIds.size() >= kMaxBatchSelection) {
                    break;
                }
                if (!m_selectedIds.contains(id)) {
                    m_selectedIds.insert(id);
                    m_selectedOrder.push_back(id);
                }
            }
            syncCardSelectionVisuals();
            updateBottomBar();
        }
    });
    connect(m_combineCopyButton, &QAbstractButton::clicked, this,
            [this] { copySelectedRecords(m_pasteAfterCopy); });
    connect(m_combineExportButton, &QAbstractButton::clicked, this,
            &ClipboardHistoryPageWidget::openCombineExport);
    connect(m_deleteSelectedButton, &QAbstractButton::clicked, this,
            &ClipboardHistoryPageWidget::deleteSelectedRecords);

    auto& service = storage::ClipboardHistoryService::instance();
    service.startMonitoring();
    connect(&service, &storage::ClipboardHistoryService::historyChanged, this, [this] {
        m_historyDirty = true;
        if (isVisible()) {
            refresh();
        }
    });
    connect(&service, &storage::ClipboardHistoryService::pausedChanged, this,
            [this](bool) { updatePausedBanner(); });
    connect(&snow_shot::presentation::styles::ThemeManager::instance(),
            &snow_shot::presentation::styles::ThemeManager::themeChanged, this,
            &ClipboardHistoryPageWidget::applyTheme);
    connect(&snow_shot::presentation::styles::UiStyleConfig::instance(),
            &snow_shot::presentation::styles::UiStyleConfig::styleChanged, this, [this, root] {
                const auto& cb =
                    snow_shot::presentation::styles::UiStyleConfig::instance().values().clipboard;
                root->setContentsMargins(cb.pagePaddingHorizontal, cb.pagePaddingTop,
                                         cb.pagePaddingHorizontal, cb.pagePaddingBottom);
                if (m_listLayout) {
                    m_listLayout->setSpacing(cb.listSpacing);
                }
                applyTheme(m_scheme);
            });

    retranslateUi();
    applyTheme(snow_shot::presentation::styles::ThemeManager::instance().themeColorScheme());
    rebuildCategories();
    updatePausedBanner();
    refresh();
}

ClipboardHistoryPageWidget::~ClipboardHistoryPageWidget() = default;

void ClipboardHistoryPageWidget::setPinnedWindowState(bool pinned) {
    m_windowPinned = pinned;
    if (m_pinWindowButton) {
        m_pinWindowButton->setIconRef(pinned ? filled_icons::Pushpin() : outlined_icons::Pushpin());
        m_pinWindowButton->setAccentRole(pinned ? adqt::widgets::AdButton::AccentRole::Primary
                                                : adqt::widgets::AdButton::AccentRole::Neutral);
        m_pinWindowButton->setToolTip(pinned ? tr("Unpin window") : tr("Pin window"));
    }
}

void ClipboardHistoryPageWidget::focusSearchInput() {
    if (m_searchEdit) {
        m_searchEdit->setFocus();
        m_searchEdit->selectAll();
    }
}

void ClipboardHistoryPageWidget::retranslateUi() {
    m_searchEdit->setPlaceholderText(tr("Search clipboard history..."));
    setPinnedWindowState(m_windowPinned);
    m_closeWindowButton->setToolTip(tr("Close (Esc)"));
    m_pausedLabel->setText(tr("Clipboard recording is paused"));
    m_resumeButton->setText(tr("Resume"));
    m_pasteModeButton->setText(m_pasteAfterCopy ? tr("Paste") : tr("Copy only"));
    m_pasteModeButton->setToolTip(m_pasteAfterCopy ? tr("Click / Enter pastes directly")
                                                   : tr("Click / Enter copies only"));
    m_refreshButton->setToolTip(tr("Refresh"));
    m_clearButton->setToolTip(tr("Clear unpinned items"));
    m_confirmLabel->setText(tr("Clear all unpinned items?"));
    m_confirmYesButton->setText(tr("Confirm"));
    m_confirmNoButton->setText(tr("Cancel"));
    m_combineCopyButton->setText(tr("Combine & Copy"));
    m_combineExportButton->setText(tr("Export"));
    m_deleteSelectedButton->setToolTip(tr("Delete"));
    m_emptyLabel->setText(tr("No clipboard history yet"));
    updatePausedBanner();
    rebuildCategories();
    updateBottomBar();
}

void ClipboardHistoryPageWidget::applyTheme(
    const snow_shot::presentation::styles::ThemeColorScheme& scheme) {
    m_scheme = scheme;
    const auto& cbStyle =
        snow_shot::presentation::styles::UiStyleConfig::instance().values().clipboard;
    const QString winBgStr =
        QColor::isValidColorName(cbStyle.windowBackground) ? cbStyle.windowBackground : QStringLiteral("#FFFFFF");
    setAutoFillBackground(true);
    setStyleSheet(QStringLiteral("ClipboardHistoryPageWidget { background: %1; }").arg(winBgStr));
    const QString whiteBg = QStringLiteral("background: %1; border: none;").arg(winBgStr);
    const QString plainBg = QStringLiteral("background: %1;").arg(winBgStr);
    if (m_categoryScroll) {
        m_categoryScroll->setStyleSheet(whiteBg);
        if (m_categoryScroll->viewport()) {
            m_categoryScroll->viewport()->setStyleSheet(plainBg);
        }
    }
    if (m_categoryContainer) {
        m_categoryContainer->setStyleSheet(plainBg);
    }
    if (m_scrollArea) {
        m_scrollArea->setStyleSheet(whiteBg);
        if (m_scrollArea->viewport()) {
            m_scrollArea->viewport()->setStyleSheet(plainBg);
        }
    }
    if (m_listContainer) {
        m_listContainer->setStyleSheet(plainBg);
    }
    m_pausedBanner->setStyleSheet(
        QStringLiteral("background: %1; border-radius: 6px; color: %2;")
            .arg(scheme.map.colorWarningBg.name(QColor::HexArgb),
                 scheme.map.colorWarningText.name(QColor::HexArgb)));
    const QString mutedStyle =
        QStringLiteral("color: %1; font-size: 12px;")
            .arg(scheme.map.colorTextSecondary.name(QColor::HexArgb));
    m_countLabel->setStyleSheet(mutedStyle);
    m_selectedCountLabel->setStyleSheet(mutedStyle);
    m_confirmLabel->setStyleSheet(mutedStyle);
    m_emptyLabel->setStyleSheet(mutedStyle);
    rebuildCategories();
    rebuildList();
}

void ClipboardHistoryPageWidget::changeEvent(QEvent* event) {
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QWidget::changeEvent(event);
}

void ClipboardHistoryPageWidget::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    refresh();
}

void ClipboardHistoryPageWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    if (m_scrollArea && m_scrollArea->viewport() && m_listContainer) {
        const int vw = m_scrollArea->viewport()->width();
        if (vw > 50) {
            m_listContainer->setFixedWidth(vw);
            if (vw != m_lastViewportWidth) {
                m_lastViewportWidth = vw;
                rebuildList();
            }
        }
    }
}

bool ClipboardHistoryPageWidget::eventFilter(QObject* watched, QEvent* event) {
    if (m_scrollArea && watched == m_scrollArea->viewport() && event->type() == QEvent::Resize &&
        m_listContainer) {
        const int vw = m_scrollArea->viewport()->width();
        if (vw > 50) {
            m_listContainer->setFixedWidth(vw);
            if (vw != m_lastViewportWidth) {
                m_lastViewportWidth = vw;
                rebuildList();
            }
        }
    }
    // Allow dragging the frameless popup by topBar or bottomBar background
    if (watched == m_topBar || watched == m_bottomBar) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton && window()) {
                m_topDragging = true;
                m_topDragOffset = me->globalPosition().toPoint() - window()->frameGeometry().topLeft();
                return true;
            }
        } else if (event->type() == QEvent::MouseMove && m_topDragging) {
            auto* me = static_cast<QMouseEvent*>(event);
            if ((me->buttons() & Qt::LeftButton) && window()) {
                window()->move(me->globalPosition().toPoint() - m_topDragOffset);
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            m_topDragging = false;
        }
    }
    // Horizontal wheel scrolling on category strip
    if (m_categoryScroll && watched == m_categoryScroll->viewport() &&
        event->type() == QEvent::Wheel) {
        auto* we = static_cast<QWheelEvent*>(event);
        auto* bar = m_categoryScroll->horizontalScrollBar();
        bar->setValue(bar->value() - we->angleDelta().y());
        return true;
    }
    // Category pill drag-to-reorder
    if (watched->property("snapxCategoryPill").isValid()) {
        const auto cat = static_cast<Category>(watched->property("snapxCategoryPill").toInt());
        if (event->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton) {
                m_dragCategory = cat;
                m_dragCategoryStart = me->globalPosition().toPoint();
                m_draggingCategory = false;
            }
        } else if (event->type() == QEvent::MouseMove) {
            auto* me = static_cast<QMouseEvent*>(event);
            if ((me->buttons() & Qt::LeftButton) &&
                (me->globalPosition().toPoint() - m_dragCategoryStart).manhattanLength() > 10) {
                m_draggingCategory = true;
                const QPoint localInBar =
                    m_categoryContainer->mapFromGlobal(me->globalPosition().toPoint());
                for (int i = 0; i < m_categoryLayout->count(); ++i) {
                    if (QWidget* w = m_categoryLayout->itemAt(i)->widget()) {
                        if (w->geometry().contains(localInBar)) {
                            moveCategoryToIndex(m_dragCategory, i);
                            break;
                        }
                    }
                }
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            if (m_draggingCategory) {
                m_draggingCategory = false;
                saveCategoryOrder();
                return true;
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

void ClipboardHistoryPageWidget::keyPressEvent(QKeyEvent* event) {
    const Qt::KeyboardModifiers mods = event->modifiers();
    // Alt + Left/Right moves active category
    if (mods.testFlag(Qt::AltModifier) &&
        (event->key() == Qt::Key_Left || event->key() == Qt::Key_Right)) {
        moveCategoryOrder(m_activeCategory, event->key() == Qt::Key_Left ? -1 : 1);
        event->accept();
        return;
    }
    // Ctrl + 1..9 activates Nth visible record
    if (mods.testFlag(Qt::ControlModifier) && event->key() >= Qt::Key_1 &&
        event->key() <= Qt::Key_9) {
        const int idx = event->key() - Qt::Key_1;
        if (idx >= 0 && idx < m_filteredIds.size()) {
            activateSingleRecord(m_filteredIds.at(idx));
            event->accept();
            return;
        }
    }
    // Ctrl + C copies selected
    if (mods.testFlag(Qt::ControlModifier) && event->key() == Qt::Key_C &&
        !m_selectedIds.isEmpty()) {
        copySelectedRecords(false);
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Escape) {
        if (m_confirmingClear) {
            confirmClearAll(false);
        } else if (!m_selectedIds.isEmpty()) {
            clearSelection();
        } else {
            emit closeWindowRequested();
        }
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        if (!m_selectedIds.isEmpty()) {
            copySelectedRecords(m_pasteAfterCopy);
            event->accept();
            return;
        }
        if (!m_focusedId.isEmpty()) {
            activateSingleRecord(m_focusedId);
            event->accept();
            return;
        }
    }
    if (event->key() == Qt::Key_Space && !m_searchEdit->hasFocus() && !m_focusedId.isEmpty()) {
        previewRecord(m_focusedId);
        event->accept();
        return;
    }
    if ((event->key() == Qt::Key_Up || event->key() == Qt::Key_Down) && !m_filteredIds.isEmpty()) {
        int idx = m_filteredIds.indexOf(m_focusedId);
        if (idx < 0) {
            idx = 0;
        } else {
            idx = std::clamp(idx + (event->key() == Qt::Key_Up ? -1 : 1), 0,
                             static_cast<int>(m_filteredIds.size()) - 1);
        }
        m_focusedId = m_filteredIds.at(idx);
        syncCardSelectionVisuals();
        if (m_scrollArea && m_listLayout) {
            for (int i = 0; i < m_listLayout->count(); ++i) {
                if (auto* card = dynamic_cast<SnapDeskCardFrame*>(m_listLayout->itemAt(i)->widget());
                    card && card->recordId() == m_focusedId) {
                    m_scrollArea->ensureWidgetVisible(card, 0, 12);
                    break;
                }
            }
        }
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

void ClipboardHistoryPageWidget::loadCategoryOrder() {
    const QString path =
        QDir(storage::ApplicationStorage::instance().configurationDirectory())
            .filePath(QStringLiteral("clipboard-category-order.json"));
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isArray()) {
        return;
    }
    QVector<Category> loaded;
    for (const QJsonValue& val : doc.array()) {
        if (const auto cat = categoryFromKey(val.toString())) {
            if (!loaded.contains(*cat)) {
                loaded.push_back(*cat);
            }
        }
    }
    for (Category cat : m_categoryOrder) {
        if (!loaded.contains(cat)) {
            loaded.push_back(cat);
        }
    }
    m_categoryOrder = std::move(loaded);
}

void ClipboardHistoryPageWidget::saveCategoryOrder() const {
    const QString dirPath = storage::ApplicationStorage::instance().configurationDirectory();
    QDir().mkpath(dirPath);
    QJsonArray arr;
    for (Category cat : m_categoryOrder) {
        arr.append(categoryKey(cat));
    }
    QSaveFile file(QDir(dirPath).filePath(QStringLiteral("clipboard-category-order.json")));
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(arr).toJson(QJsonDocument::Compact));
        file.commit();
    }
}

void ClipboardHistoryPageWidget::moveCategoryOrder(Category cat, int delta) {
    const int idx = m_categoryOrder.indexOf(cat);
    const int target = idx + delta;
    if (idx < 0 || target < 0 || target >= m_categoryOrder.size()) {
        return;
    }
    m_categoryOrder.swapItemsAt(idx, target);
    saveCategoryOrder();
    rebuildCategories();
}

void ClipboardHistoryPageWidget::moveCategoryToIndex(Category cat, int targetIndex) {
    const int idx = m_categoryOrder.indexOf(cat);
    if (idx < 0 || targetIndex < 0 || targetIndex >= m_categoryOrder.size() || idx == targetIndex) {
        return;
    }
    m_categoryOrder.removeAt(idx);
    m_categoryOrder.insert(targetIndex, cat);
    rebuildCategories();
}

void ClipboardHistoryPageWidget::rebuildCategories() {
    while (QLayoutItem* item = m_categoryLayout->takeAt(0)) {
        if (QWidget* w = item->widget()) {
            w->deleteLater();
        }
        delete item;
    }
    auto labelFor = [this](Category cat) -> QString {
        switch (cat) {
        case Category::All:
            return tr("All");
        case Category::Text:
            return tr("Text");
        case Category::Color:
            return tr("Color");
        case Category::Image:
            return tr("Image");
        case Category::File:
            return tr("File");
        case Category::Favorites:
            return tr("Favorites");
        }
        return {};
    };

    for (Category cat : m_categoryOrder) {
        const bool active = (cat == m_activeCategory);
        auto* btn = new adqt::widgets::AdButton(labelFor(cat), m_categoryContainer);
        btn->setFixedHeight(26);
        btn->setMinimumWidth(0);
        btn->setSizeClass(adqt::widgets::AdButton::SizeClass::Small);
        btn->setButtonStyle(active ? adqt::widgets::AdButton::ButtonStyle::Solid
                                   : adqt::widgets::AdButton::ButtonStyle::Text);
        btn->setAccentRole(active ? adqt::widgets::AdButton::AccentRole::Primary
                                  : adqt::widgets::AdButton::AccentRole::Neutral);
        btn->setProperty("snapxCategoryPill", static_cast<int>(cat));
        btn->installEventFilter(this);
        connect(btn, &QAbstractButton::clicked, this, [this, cat] {
            if (m_activeCategory != cat) {
                m_activeCategory = cat;
                rebuildCategories();
                rebuildList();
            }
        });
        m_categoryLayout->addWidget(btn);
    }
    m_categoryLayout->addStretch();
}

bool ClipboardHistoryPageWidget::matchesCategory(const storage::ClipboardHistoryRecord& rec,
                                                 Category cat) const {
    switch (cat) {
    case Category::All:
        return true;
    case Category::Text:
        return rec.kind == storage::ClipboardHistoryRecord::Kind::Text;
    case Category::Color:
        return rec.textSubkind() == storage::ClipboardHistoryRecord::TextSubkind::Color;
    case Category::Image:
        return rec.kind == storage::ClipboardHistoryRecord::Kind::Image;
    case Category::File:
        return rec.kind == storage::ClipboardHistoryRecord::Kind::Urls;
    case Category::Favorites:
        return rec.pinned;
    }
    return true;
}

void ClipboardHistoryPageWidget::updatePausedBanner() {
    const bool paused = storage::ClipboardHistoryService::instance().isPaused();
    if (m_pausedAnim && isVisible()) {
        if (paused) {
            m_pausedBanner->show();
        }
        m_pausedAnim->stop();
        m_pausedAnim->setStartValue(m_pausedBanner->maximumHeight());
        m_pausedAnim->setEndValue(paused ? 32 : 0);
        m_pausedAnim->start();
    } else {
        if (m_pausedAnim) {
            m_pausedAnim->stop();
        }
        m_pausedBanner->setMaximumHeight(paused ? 32 : 0);
        m_pausedBanner->setVisible(paused);
    }
    if (m_pauseButton) {
        m_pauseButton->setIconRef(paused ? outlined_icons::CaretRight() : outlined_icons::Pause());
        m_pauseButton->setToolTip(paused ? tr("Resume recording") : tr("Pause recording"));
    }
}

void ClipboardHistoryPageWidget::clearThumbnailCache() {
    m_thumbCache.clear();
}

void ClipboardHistoryPageWidget::trimMemory() {
    m_thumbCache.clear();
    if (isVisible()) {
        return;
    }
    ++m_rebuildGeneration;
    if (m_listLayout) {
        while (QLayoutItem* item = m_listLayout->takeAt(0)) {
            if (QWidget* w = item->widget()) {
                w->hide();
                w->deleteLater();
            }
            delete item;
        }
    }
    m_filteredIds.clear();
    m_filteredIds.squeeze();
    m_records.clear();
    m_records.squeeze();
    m_historyDirty = true;
}

void ClipboardHistoryPageWidget::refresh() {
    updatePausedBanner();
    if (!m_historyDirty) {
        return;
    }
    m_historyDirty = false;
    m_records = storage::ClipboardHistoryService::instance().records();
    QSet<QString> validIds;
    validIds.reserve(m_records.size());
    for (const auto& rec : m_records) {
        validIds.insert(rec.id);
    }
    const QList<QString> cachedKeys = m_thumbCache.keys();
    for (const QString& key : cachedKeys) {
        if (!validIds.contains(key)) {
            m_thumbCache.remove(key);
        }
    }
    m_selectedIds.intersect(validIds);
    m_selectedOrder.removeIf([&](const QString& id) { return !validIds.contains(id); });
    if (!validIds.contains(m_focusedId)) {
        m_focusedId.clear();
    }
    rebuildList();
}

void ClipboardHistoryPageWidget::rebuildList() {
    ++m_rebuildGeneration;
    const quint64 generation = m_rebuildGeneration;
    const int viewportW =
        (m_scrollArea && m_scrollArea->viewport() && m_scrollArea->viewport()->width() > 50)
            ? m_scrollArea->viewport()->width()
            : (width() > 50 ? width() - 28 : 428);
    m_lastViewportWidth = viewportW;
    if (m_listContainer) {
        m_listContainer->setUpdatesEnabled(false);
        m_listContainer->setFixedWidth(viewportW);
    }
    while (QLayoutItem* item = m_listLayout->takeAt(0)) {
        if (QWidget* w = item->widget()) {
            w->hide();
            w->deleteLater();
        }
        delete item;
    }
    m_filteredIds.clear();

    const QString query = m_searchEdit ? m_searchEdit->text().trimmed() : QString();
    QVector<storage::ClipboardHistoryRecord> filtered;
    for (const auto& rec : m_records) {
        if (!matchesCategory(rec, m_activeCategory)) {
            continue;
        }
        if (!query.isEmpty() && !rec.text.contains(query, Qt::CaseInsensitive)) {
            continue;
        }
        filtered.push_back(rec);
        m_filteredIds.push_back(rec.id);
    }

    const bool empty = filtered.isEmpty();
    m_scrollArea->setVisible(!empty);
    m_emptyLabel->setVisible(empty);
    updateBottomBar();
    if (empty) {
        if (m_listContainer) {
            m_listContainer->setUpdatesEnabled(true);
        }
        return;
    }

    const int availBodyWidth = std::max(120, viewportW - 28);
    if (m_thumbCacheWidth != availBodyWidth) {
        m_thumbCache.clear();
        m_thumbCacheWidth = availBodyWidth;
    }

    m_listLayout->addStretch();
    appendCardBatch(std::move(filtered), 0, viewportW, generation);
    if (m_listContainer) {
        m_listLayout->activate();
        m_listContainer->setUpdatesEnabled(true);
    }
}

void ClipboardHistoryPageWidget::appendCardBatch(
    QVector<snow_shot::storage::ClipboardHistoryRecord> records, int startIndex, int viewportW,
    quint64 generation) {
    if (generation != m_rebuildGeneration || !m_listLayout || startIndex >= records.size()) {
        return;
    }
    constexpr int kInitialBatchSize = 40;
    constexpr int kBatchSize = 20;
    const int batchSize = (startIndex == 0) ? kInitialBatchSize : kBatchSize;
    const int endIndex = std::min<int>(records.size(), startIndex + batchSize);

    const auto& cbStyle =
        snow_shot::presentation::styles::UiStyleConfig::instance().values().clipboard;
    const QColor cardBg = QColor::isValidColorName(cbStyle.cardBackground)
                              ? QColor(cbStyle.cardBackground)
                              : (m_scheme.map.colorFillQuaternary.isValid()
                                     ? m_scheme.map.colorFillQuaternary
                                     : QColor(0xF6, 0xF8, 0xFA));
    const QColor cardBorder = QColor::isValidColorName(cbStyle.cardBorderColor)
                                  ? QColor(cbStyle.cardBorderColor)
                                  : (m_scheme.map.colorBorderSecondary.isValid()
                                         ? m_scheme.map.colorBorderSecondary
                                         : QColor(0xE3, 0xE6, 0xEA));
    const QColor primary =
        m_scheme.map.colorPrimary.isValid() ? m_scheme.map.colorPrimary : QColor(0x3B, 0x5B, 0xDB);
    const QColor primaryBg = m_scheme.map.colorPrimaryBg.isValid() ? m_scheme.map.colorPrimaryBg
                                                                   : QColor(0xEE, 0xF2, 0xFF);
    const QColor textCol =
        m_scheme.map.colorText.isValid() ? m_scheme.map.colorText : QColor(0x1F, 0x23, 0x28);
    const QColor mutedCol = m_scheme.map.colorTextSecondary.isValid()
                                ? m_scheme.map.colorTextSecondary
                                : QColor(0x5F, 0x66, 0x70);

    for (int idx = startIndex; idx < endIndex; ++idx) {
        const auto* rec = &records[idx];
        const bool selected = m_selectedIds.contains(rec->id);
        const bool focused = (rec->id == m_focusedId);

        auto* card = new SnapDeskCardFrame(rec->id, m_listContainer);
        card->setObjectName(QStringLiteral("clipboardCard"));
        card->setMinimumWidth(0);
        card->setFixedWidth(std::max(120, viewportW - 2));
        card->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
        card->setCardPalette(selected ? primaryBg : cardBg,
                             (selected || focused) ? primary : cardBorder, primary);
        card->setPinned(rec->pinned);
        card->onClick = [this, id = rec->id](Qt::KeyboardModifiers mods) {
            if (mods == Qt::NoModifier && m_selectedIds.isEmpty()) {
                m_focusedId = id;
                activateSingleRecord(id);
            } else {
                selectRecord(id, mods == Qt::NoModifier ? Qt::ControlModifier : mods);
            }
        };
        card->onDoubleClick = [this, id = rec->id] { activateSingleRecord(id); };
        card->onDragOut = [this, id = rec->id] {
            QVector<QString> ids = m_selectedIds.contains(id) ? orderedSelectedIds() : QVector<QString>{id};
            QMimeData* mime = storage::ClipboardHistoryService::instance().createDragMimeData(ids);
            if (!mime) {
                return;
            }
            emit dragOutStateChanged(true);
            auto* drag = new QDrag(this);
            drag->setMimeData(mime);
            drag->exec(Qt::CopyAction);
            emit dragOutStateChanged(false);
        };
        card->onContextMenu = [this, id = rec->id](const QPoint& globalPos) {
            const auto* r = findRecord(id);
            if (!r) {
                return;
            }
            m_overlayActive = true;
            QMenu menu(this);
            menu.addAction(adqt::icons::makeIcon(outlined_icons::Copy()), tr("Paste / Copy"), this,
                           [this, id] { activateSingleRecord(id); });
            if (r->kind != storage::ClipboardHistoryRecord::Kind::Urls) {
                menu.addAction(adqt::icons::makeIcon(outlined_icons::Eye()), tr("Preview"), this,
                               [this, id] { previewRecord(id); });
            }
            menu.addAction(adqt::icons::makeIcon(outlined_icons::Pushpin()), tr("Pin to screen"),
                           this, [this, id] { pinRecordToScreen(id); });
            menu.addAction(
                adqt::icons::makeIcon(r->pinned ? filled_icons::Star() : outlined_icons::Star()),
                r->pinned ? tr("Unfavorite") : tr("Favorite"), this,
                [this, id] { toggleFavoriteRecord(id); });
            menu.addSeparator();
            menu.addAction(adqt::icons::makeIcon(outlined_icons::Clear()), tr("Delete"), this,
                           [this, id] { deleteRecord(id); });
            QPointer<ClipboardHistoryPageWidget> self(this);
            menu.exec(globalPos);
            if (self) {
                self->m_overlayActive = false;
            }
        };

        auto* cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(cbStyle.cardPaddingHorizontal, cbStyle.cardPaddingVertical,
                                       cbStyle.cardPaddingHorizontal, cbStyle.cardPaddingVertical);
        cardLayout->setSpacing(6);

        // Header row: [CheckBox + Type + Meta + Time] + [Hover Floating Actions]
        auto* headerRow = new QHBoxLayout();
        headerRow->setContentsMargins(0, 0, 0, 0);
        headerRow->setSpacing(6);

        auto* checkBox = new QCheckBox(card);
        checkBox->setChecked(selected);
        checkBox->setFixedSize(16, 16);
        checkBox->setCursor(Qt::PointingHandCursor);
        checkBox->setStyleSheet(
            QStringLiteral(
                "QCheckBox { background: transparent; spacing: 0px; }"
                "QCheckBox::indicator { width: 14px; height: 14px; border-radius: 4px; border: 1.5px solid %1; background: #FFFFFF; }"
                "QCheckBox::indicator:hover { border-color: %2; }"
                "QCheckBox::indicator:checked { background: %2; border-color: %2; }")
                .arg(cardBorder.name(QColor::HexArgb), primary.name(QColor::HexArgb)));
        connect(checkBox, &QCheckBox::toggled, this,
                [this, card, id = rec->id, focused, cardBg, primaryBg, cardBorder, primary](bool checked) {
                    if (checked) {
                        if (!m_selectedIds.contains(id) && m_selectedIds.size() < kMaxBatchSelection) {
                            m_selectedIds.insert(id);
                            m_selectedOrder.push_back(id);
                        }
                    } else {
                        m_selectedIds.remove(id);
                        m_selectedOrder.removeAll(id);
                    }
                    card->setCardPalette(checked ? primaryBg : cardBg,
                                         (checked || focused) ? primary : cardBorder, primary);
                    card->setVisualState(checked, focused);
                    updateBottomBar();
                });
        headerRow->addWidget(checkBox);

        QString typeText;
        QString metaText;
        if (rec->kind == storage::ClipboardHistoryRecord::Kind::Image) {
            typeText = tr("Image");
            metaText = QStringLiteral("%1×%2")
                           .arg(rec->imageSize.width())
                           .arg(rec->imageSize.height());
        } else if (rec->kind == storage::ClipboardHistoryRecord::Kind::Urls) {
            typeText = tr("File");
            metaText = tr("%1 items").arg(rec->urls.size());
        } else {
            switch (rec->textSubkind()) {
            case storage::ClipboardHistoryRecord::TextSubkind::Color:
                typeText = tr("Color");
                break;
            case storage::ClipboardHistoryRecord::TextSubkind::Link:
            case storage::ClipboardHistoryRecord::TextSubkind::Path:
            case storage::ClipboardHistoryRecord::TextSubkind::Plain:
                typeText = tr("Text");
                break;
            }
        }

        const int availBodyWidth = std::max(120, viewportW - 28);
        const QString timeText = formatShortTime(rec->createdUtc);
        const QString headerText =
            metaText.isEmpty() ? QStringLiteral("%1 · %2").arg(typeText, timeText)
                               : QStringLiteral("%1 · %2 · %3").arg(typeText, metaText, timeText);
        auto* metaLabel = new QLabel(card);
        QFont metaFont = metaLabel->font();
        metaFont.setPixelSize(11);
        metaLabel->setFont(metaFont);
        metaLabel->setText(QFontMetrics(metaFont).elidedText(
            headerText, Qt::ElideRight, std::max(80, availBodyWidth - 135)));
        metaLabel->setMinimumWidth(0);
        metaLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        metaLabel->setStyleSheet(
            QStringLiteral("color: %1; font-size: 11px; background: transparent;")
                .arg(mutedCol.name(QColor::HexArgb)));
        headerRow->addWidget(metaLabel, 1);

        // Floating actions container
        auto* actionsBox = new QWidget(card);
        auto* actionsLayout = new QHBoxLayout(actionsBox);
        actionsLayout->setContentsMargins(0, 0, 0, 0);
        actionsLayout->setSpacing(2);
        auto makeActBtn = [&](const adqt::icons::IconRef& iconRef, const QString& tip,
                              std::function<void()> cb) {
            auto* b = new adqt::widgets::AdButton(actionsBox);
            b->setButtonStyle(adqt::widgets::AdButton::ButtonStyle::Text);
            b->setFixedSize(22, 22);
            b->setIconRef(iconRef);
            b->setToolTip(tip);
            connect(b, &QAbstractButton::clicked, this, std::move(cb));
            actionsLayout->addWidget(b);
            return b;
        };
        makeActBtn(outlined_icons::Copy(), tr("Copy"),
                   [this, id = rec->id] { storage::ClipboardHistoryService::instance().copyToClipboard(id); });
        if (rec->kind != storage::ClipboardHistoryRecord::Kind::Urls) {
            makeActBtn(outlined_icons::Eye(), tr("Preview"),
                       [this, id = rec->id] { previewRecord(id); });
        }
        makeActBtn(outlined_icons::Pushpin(), tr("Pin to screen"),
                   [this, id = rec->id] { pinRecordToScreen(id); });
        makeActBtn(
            rec->pinned
                ? filled_icons::Star(adqt::icons::IconColors::primary(QColor(0xF5, 0x9E, 0x0B)))
                : outlined_icons::Star(),
            rec->pinned ? tr("Unfavorite") : tr("Favorite"),
            [this, id = rec->id] { toggleFavoriteRecord(id); });
        auto* delBtn = makeActBtn(outlined_icons::Close(), tr("Delete"),
                                  [this, id = rec->id] { deleteRecord(id); });
        delBtn->setAccentRole(adqt::widgets::AdButton::AccentRole::Danger);

        headerRow->addWidget(actionsBox);
        cardLayout->addLayout(headerRow);
        card->setCheckBoxWidget(checkBox);
        card->setActionsWidget(actionsBox);
        card->setVisualState(selected, focused);

        // Body
        if (rec->kind == storage::ClipboardHistoryRecord::Kind::Image) {
            auto* imgLabel = new QLabel(card);
            imgLabel->setAlignment(Qt::AlignCenter);
            imgLabel->setMinimumWidth(0);
            imgLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            imgLabel->setStyleSheet(QStringLiteral("background: transparent;"));
            QPixmap pix;
            if (const QPixmap* cached = m_thumbCache.object(rec->id)) {
                pix = *cached;
            } else {
                const QImage img = storage::ClipboardHistoryService::instance().loadImage(*rec);
                if (!img.isNull()) {
                    const QSize box(availBodyWidth, cbStyle.thumbMaxHeight);
                    const QImage scaledImg = img.scaled(
                        box * devicePixelRatioF(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
                    pix = QPixmap::fromImage(scaledImg);
                    const qsizetype byteCost =
                        std::max<qsizetype>(1, qsizetype(pix.width()) * pix.height() * 4);
                    if (byteCost <= m_thumbCache.maxCost()) {
                        m_thumbCache.insert(rec->id, new QPixmap(pix), static_cast<int>(byteCost));
                    }
                }
            }
            if (!pix.isNull()) {
                imgLabel->setPixmap(pix);
            } else {
                imgLabel->setText(tr("Image unavailable"));
            }
            cardLayout->addWidget(imgLabel);
        } else if (rec->textSubkind() == storage::ClipboardHistoryRecord::TextSubkind::Color) {
            auto* row = new QHBoxLayout();
            row->setSpacing(8);
            auto* swatch = new QFrame(card);
            swatch->setFixedSize(18, 18);
            const QColor c = storage::ClipboardHistoryRecord::parseColorSwatch(rec->text);
            swatch->setStyleSheet(QStringLiteral("background: %1; border: 1px solid %2; border-radius: 4px;")
                                      .arg(c.name(QColor::HexArgb), cardBorder.name(QColor::HexArgb)));
            auto* lbl = new QLabel(card);
            QFont lblFont = lbl->font();
            lblFont.setPixelSize(13);
            lbl->setFont(lblFont);
            lbl->setText(QFontMetrics(lblFont).elidedText(
                rec->text.trimmed(), Qt::ElideRight, std::max(80, availBodyWidth - 30)));
            lbl->setMinimumWidth(0);
            lbl->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            lbl->setStyleSheet(QStringLiteral("color: %1; font-size: 13px; background: transparent;")
                                   .arg(textCol.name(QColor::HexArgb)));
            row->addWidget(swatch);
            row->addWidget(lbl, 1);
            cardLayout->addLayout(row);
        } else {
            auto* textLabel = new QLabel(card);
            QFont textFont = textLabel->font();
            textFont.setPixelSize(13);
            textLabel->setFont(textFont);
            const QFontMetrics fm(textFont);

            QStringList wrappedLines;
            const QStringList rawLines = rec->text.left(480).split(QLatin1Char('\n'));
            for (const QString& rawLine : rawLines) {
                if (wrappedLines.size() >= 4) {
                    break;
                }
                if (rawLine.isEmpty()) {
                    wrappedLines.push_back(QString());
                    continue;
                }
                QString current;
                for (const QChar ch : rawLine) {
                    if (fm.horizontalAdvance(current + ch) > availBodyWidth && !current.isEmpty()) {
                        wrappedLines.push_back(current);
                        current.clear();
                        if (wrappedLines.size() >= 4) {
                            break;
                        }
                    }
                    current.append(ch);
                }
                if (!current.isEmpty() && wrappedLines.size() < 4) {
                    wrappedLines.push_back(current);
                }
            }
            if ((rawLines.size() > 4 || rec->text.size() > 480) && !wrappedLines.isEmpty()) {
                wrappedLines.last() = fm.elidedText(
                    wrappedLines.last() + QStringLiteral("..."), Qt::ElideRight, availBodyWidth);
            }

            textLabel->setTextFormat(Qt::PlainText);
            textLabel->setText(wrappedLines.join(QLatin1Char('\n')));
            textLabel->setWordWrap(false);
            textLabel->setMinimumWidth(0);
            textLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            textLabel->setAlignment(Qt::AlignLeft | Qt::AlignTop);
            textLabel->setStyleSheet(
                QStringLiteral("color: %1; font-size: 13px; background: transparent;")
                    .arg(textCol.name(QColor::HexArgb)));
            cardLayout->addWidget(textLabel);
        }

        const int insertIndex = std::max(0, m_listLayout->count() - 1);
        m_listLayout->insertWidget(insertIndex, card);
    }
    if (endIndex < records.size()) {
        QTimer::singleShot(0, this, [this, records = std::move(records), endIndex, viewportW,
                                     generation]() mutable {
            appendCardBatch(std::move(records), endIndex, viewportW, generation);
        });
    }
}

void ClipboardHistoryPageWidget::syncCardSelectionVisuals() {
    if (!m_listContainer) {
        return;
    }
    const auto& cbStyle =
        snow_shot::presentation::styles::UiStyleConfig::instance().values().clipboard;
    const QColor cardBg = QColor::isValidColorName(cbStyle.cardBackground)
                              ? QColor(cbStyle.cardBackground)
                              : (m_scheme.map.colorFillQuaternary.isValid()
                                     ? m_scheme.map.colorFillQuaternary
                                     : QColor(0xF6, 0xF8, 0xFA));
    const QColor cardBorder = QColor::isValidColorName(cbStyle.cardBorderColor)
                                  ? QColor(cbStyle.cardBorderColor)
                                  : (m_scheme.map.colorBorderSecondary.isValid()
                                         ? m_scheme.map.colorBorderSecondary
                                         : QColor(0xE3, 0xE6, 0xEA));
    const QColor primary =
        m_scheme.map.colorPrimary.isValid() ? m_scheme.map.colorPrimary : QColor(0x3B, 0x5B, 0xDB);
    const QColor primaryBg = m_scheme.map.colorPrimaryBg.isValid() ? m_scheme.map.colorPrimaryBg
                                                                   : QColor(0xEE, 0xF2, 0xFF);
    for (int i = 0; i < m_listLayout->count(); ++i) {
        if (auto* card = dynamic_cast<SnapDeskCardFrame*>(m_listLayout->itemAt(i)->widget())) {
            const bool selected = m_selectedIds.contains(card->recordId());
            const bool focused = (card->recordId() == m_focusedId);
            card->setCardPalette(selected ? primaryBg : cardBg,
                                 (selected || focused) ? primary : cardBorder, primary);
            card->setVisualState(selected, focused);
        }
    }
}

void ClipboardHistoryPageWidget::updateBottomBar() {
    const int selCount = m_selectedIds.size();
    QWidget* nextFooter = (selCount > 0) ? m_batchFooter
                                         : (m_confirmingClear ? m_confirmFooter : m_normalFooter);
    if (nextFooter != m_activeFooter) {
        m_normalFooter->setVisible(nextFooter == m_normalFooter);
        m_confirmFooter->setVisible(nextFooter == m_confirmFooter);
        m_batchFooter->setVisible(nextFooter == m_batchFooter);
        m_activeFooter = nextFooter;
        if (nextFooter) {
            auto* eff = qobject_cast<QGraphicsOpacityEffect*>(nextFooter->graphicsEffect());
            if (!eff) {
                eff = new QGraphicsOpacityEffect(nextFooter);
                nextFooter->setGraphicsEffect(eff);
            }
            eff->setOpacity(0.0);
            auto* anim = new QPropertyAnimation(eff, "opacity", nextFooter);
            anim->setDuration(140);
            anim->setStartValue(0.0);
            anim->setEndValue(1.0);
            anim->setEasingCurve(QEasingCurve::OutCubic);
            anim->start(QAbstractAnimation::DeleteWhenStopped);
        }
    }
    m_countLabel->setText(tr("%1 items").arg(m_records.size()));
    m_selectedCountLabel->setText(tr("%1 selected").arg(selCount));
    if (m_clearButton) {
        m_clearButton->setVisible(!m_confirmingClear || selCount > 0);
        m_clearButton->setToolTip(selCount > 0 ? tr("Clear selection") : tr("Clear unpinned items"));
    }
    if (m_selectAllButton) {
        const bool allSelected =
            !m_filteredIds.isEmpty() &&
            std::all_of(m_filteredIds.cbegin(), m_filteredIds.cend(),
                        [this](const QString& id) { return m_selectedIds.contains(id); });
        m_selectAllButton->setIconRef(allSelected ? filled_icons::CheckSquare()
                                                  : outlined_icons::CheckSquare());
        m_selectAllButton->setAccentRole(allSelected ? adqt::widgets::AdButton::AccentRole::Primary
                                                     : adqt::widgets::AdButton::AccentRole::Neutral);
        m_selectAllButton->setToolTip(allSelected ? tr("Deselect all") : tr("Select all"));
    }
}

void ClipboardHistoryPageWidget::confirmClearAll(bool active) {
    m_confirmingClear = active;
    updateBottomBar();
}

void ClipboardHistoryPageWidget::selectRecord(const QString& id, Qt::KeyboardModifiers modifiers) {
    m_focusedId = id;
    if (modifiers.testFlag(Qt::ShiftModifier) && !m_lastAnchorId.isEmpty()) {
        const int a = m_filteredIds.indexOf(m_lastAnchorId);
        const int b = m_filteredIds.indexOf(id);
        if (a >= 0 && b >= 0) {
            const int lo = std::min(a, b);
            const int hi = std::max(a, b);
            if (!modifiers.testFlag(Qt::ControlModifier)) {
                m_selectedIds.clear();
                m_selectedOrder.clear();
            }
            for (int i = lo; i <= hi && m_selectedIds.size() < kMaxBatchSelection; ++i) {
                const QString& target = m_filteredIds.at(i);
                if (!m_selectedIds.contains(target)) {
                    m_selectedIds.insert(target);
                    m_selectedOrder.push_back(target);
                }
            }
            syncCardSelectionVisuals();
            updateBottomBar();
            return;
        }
    }
    if (modifiers.testFlag(Qt::ControlModifier)) {
        if (m_selectedIds.contains(id)) {
            m_selectedIds.remove(id);
            m_selectedOrder.removeAll(id);
        } else if (m_selectedIds.size() < kMaxBatchSelection) {
            m_selectedIds.insert(id);
            m_selectedOrder.push_back(id);
        }
        m_lastAnchorId = id;
    } else {
        m_selectedIds.clear();
        m_selectedOrder.clear();
        m_selectedIds.insert(id);
        m_selectedOrder.push_back(id);
        m_lastAnchorId = id;
    }
    syncCardSelectionVisuals();
    updateBottomBar();
}

void ClipboardHistoryPageWidget::clearSelection() {
    m_selectedIds.clear();
    m_selectedOrder.clear();
    syncCardSelectionVisuals();
    updateBottomBar();
}

QVector<QString> ClipboardHistoryPageWidget::orderedSelectedIds() const {
    return m_selectedOrder;
}

const storage::ClipboardHistoryRecord* ClipboardHistoryPageWidget::findRecord(const QString& id) const {
    for (const auto& rec : m_records) {
        if (rec.id == id) {
            return &rec;
        }
    }
    return nullptr;
}

void ClipboardHistoryPageWidget::activateSingleRecord(const QString& id) {
    emit itemActivated(id, m_pasteAfterCopy);
}

void ClipboardHistoryPageWidget::copySelectedRecords(bool pasteIfAllowed) {
    const QVector<QString> ids = orderedSelectedIds();
    if (!ids.isEmpty()) {
        emit itemsActivated(ids, pasteIfAllowed);
    }
}

void ClipboardHistoryPageWidget::previewRecord(const QString& id) {
    const auto* rec = findRecord(id);
    if (!rec || rec->kind == storage::ClipboardHistoryRecord::Kind::Urls) {
        return;
    }
    m_overlayActive = true;
    auto* dlg = new presentation_preview(*rec, this);
    connect(dlg, &QObject::destroyed, this, [this] { m_overlayActive = false; });
    dlg->show();
}

void ClipboardHistoryPageWidget::pinRecordToScreen(const QString& id) {
    if (storage::ClipboardHistoryService::instance().copyToClipboard(id)) {
        emit pinToScreenRequested();
    }
}

void ClipboardHistoryPageWidget::toggleFavoriteRecord(const QString& id) {
    storage::ClipboardHistoryService::instance().togglePin(id);
}

void ClipboardHistoryPageWidget::deleteRecord(const QString& id) {
    storage::ClipboardHistoryService::instance().remove(id);
}

void ClipboardHistoryPageWidget::deleteSelectedRecords() {
    if (!m_selectedIds.isEmpty()) {
        storage::ClipboardHistoryService::instance().removeMany(orderedSelectedIds());
        clearSelection();
    }
}

void ClipboardHistoryPageWidget::openCombineExport() {
    QVector<storage::ClipboardHistoryRecord> selected;
    for (const QString& id : orderedSelectedIds()) {
        if (const auto* rec = findRecord(id)) {
            selected.push_back(*rec);
        }
    }
    if (selected.isEmpty()) {
        return;
    }
    m_overlayActive = true;
    auto* dlg = new presentation_export(std::move(selected), this);
    connect(dlg, &QObject::destroyed, this, [this] { m_overlayActive = false; });
    dlg->show();
}

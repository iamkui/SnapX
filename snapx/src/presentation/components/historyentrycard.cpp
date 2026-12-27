#include "snapx/presentation/components/historyentrycard.h"

#include "snapx/presentation/components/historypagecommon.h"
#include "snapx/presentation/styles/mainwindowcomponenttoken.h"

#include "widgets/button.h"
#include "widgets/checkbox.h"
#include "widgets/detail/button_rendering.h"
#include "widgets/image.h"

#include <QApplication>
#include <QBoxLayout>
#include <QEnterEvent>
#include <QEvent>
#include <QLabel>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>

#include <algorithm>

namespace snow_shot::presentation::components {

namespace {
constexpr int kHorizontalPadding = 18;
constexpr int kVerticalPadding = 16;
} // namespace

HistoryEntryCard::HistoryEntryCard(QWidget* parent) : QFrame(parent) {
    setFrameShape(QFrame::NoFrame);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    m_layout = new QBoxLayout(QBoxLayout::LeftToRight, this);
    m_layout->setContentsMargins(kHorizontalPadding, kVerticalPadding, kHorizontalPadding,
                                 kVerticalPadding);
    m_layout->setSpacing(18);

    m_details = new QWidget(this);
    m_details->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_detailsLayout = new QVBoxLayout(m_details);
    m_detailsLayout->setContentsMargins(0, 0, 0, 0);
    m_detailsLayout->setSpacing(9);
    m_topRow = new QHBoxLayout;
    m_topRow->setContentsMargins(0, 0, 0, 0);
    m_topRow->setSpacing(8);
    m_selectionCheckbox = new adqt::widgets::AdCheckbox(m_details);
    m_topRow->addWidget(m_selectionCheckbox, 0, Qt::AlignVCenter);
    m_dateLabel = new QLabel(m_details);
    m_dateLabel->hide();
    m_topRow->addWidget(m_dateLabel, 0, Qt::AlignVCenter);
    m_topRow->addStretch(1);
    m_detailsLayout->addLayout(m_topRow);
    m_sourceLabel = new QLabel(m_details);
    m_detailsLayout->addWidget(m_sourceLabel, 0, Qt::AlignLeft);
    m_summaryLabel = new QLabel(m_details);
    m_detailsLayout->addWidget(m_summaryLabel);
    m_metadataLabel = new QLabel(m_details);
    m_detailsLayout->addWidget(m_metadataLabel);
    for (auto* label : {m_dateLabel, m_sourceLabel, m_summaryLabel, m_metadataLabel})
        label->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_detailsLayout->addStretch(1);

    m_bottomRow = new QHBoxLayout;
    m_bottomRow->setContentsMargins(0, 0, 0, 0);
    m_bottomRow->setSpacing(6);
    m_actions = new QHBoxLayout;
    m_actions->setContentsMargins(0, 0, 0, 0);
    m_actions->setSpacing(6);
    m_actions->addStretch(1);
    m_bottomRow->addLayout(m_actions, 1);
    m_detailsLayout->addLayout(m_bottomRow);
    m_layout->addWidget(m_details, 1);
    connect(m_selectionCheckbox, &QAbstractButton::toggled, this, [this](bool) {
        updateSelectionCheckboxOverlay();
        update();
    });
    if (parent != nullptr) {
        parent->installEventFilter(this);
    }
}

HistoryEntryCard::~HistoryEntryCard() {
    if (m_dragOrigin)
        endDragGesture();
}

adqt::widgets::AdCheckbox* HistoryEntryCard::selectionCheckbox() const {
    return m_selectionCheckbox;
}

QLabel* HistoryEntryCard::dateLabel() const {
    return m_dateLabel;
}

QLabel* HistoryEntryCard::sourceLabel() const {
    return m_sourceLabel;
}

QLabel* HistoryEntryCard::summaryLabel() const {
    return m_summaryLabel;
}

QLabel* HistoryEntryCard::metadataLabel() const {
    return m_metadataLabel;
}

QWidget* HistoryEntryCard::detailsWidget() const {
    return m_details;
}

int HistoryEntryCard::minimumHeightForWidth(int availableWidth) {
    return kPreviewHeight +
           (availableWidth >= history_page::kWideEntryBreakpoint ? 2 * kVerticalPadding : 190);
}

void HistoryEntryCard::setViewMode(ViewMode mode) {
    if (m_viewMode == mode) {
        return;
    }
    m_viewMode = mode;
    if (m_viewMode == ViewMode::Grid) {
        m_topRow->removeWidget(m_selectionCheckbox);
        m_selectionCheckbox->setParent(this);
        m_dateLabel->show();
        m_detailsLayout->removeWidget(m_sourceLabel);
        m_topRow->addWidget(m_sourceLabel, 0, Qt::AlignVCenter);
        m_detailsLayout->removeWidget(m_summaryLabel);
        m_detailsLayout->removeWidget(m_metadataLabel);
        m_bottomRow->insertWidget(0, m_summaryLabel, 0, Qt::AlignVCenter);
        m_bottomRow->insertWidget(1, m_metadataLabel, 0, Qt::AlignVCenter);
        m_bottomRow->insertStretch(2, 1);
        m_detailsLayout->setSpacing(6);
    }
    updateResponsiveLayout();
    updateSelectionCheckboxOverlay();
}

void HistoryEntryCard::addAction(adqt::widgets::AdButton* button) {
    m_actions->insertWidget(m_actions->count() - 1, button);
}

void HistoryEntryCard::setPreviewWidget(QWidget* preview) {
    m_preview = preview;
    m_layout->insertWidget(0, preview, 0, Qt::AlignCenter);
    updateResponsiveLayout();
}

void HistoryEntryCard::setDragImage(adqt::widgets::AdImageLoader* loader, const QUrl& source) {
    m_dragLoader = loader;
    m_dragSource = source;
}

void HistoryEntryCard::mousePressEvent(QMouseEvent* event) {
    QWidget* hit = childAt(event->position().toPoint());
    if (event->button() == Qt::LeftButton && m_dragLoader && !m_dragSource.isEmpty() &&
        (!hit || hit == m_details)) {
        m_dragOrigin = event->globalPosition().toPoint();
        qApp->installEventFilter(this);
        event->accept();
        return;
    }
    QFrame::mousePressEvent(event);
}

void HistoryEntryCard::endDragGesture() {
    qApp->removeEventFilter(this);
    m_dragOrigin.reset();
    m_dragGesture.reset();
}

void HistoryEntryCard::loadDragImage() {
    m_dragGesture = std::make_unique<QObject>();
    auto* reply = m_dragLoader->load(m_dragSource, {}, m_dragGesture.get());
    if (!reply)
        return;
    const auto ready = [this, reply] {
        const QImage image = reply->image();
        reply->deleteLater();
        if (!image.isNull())
            emit imageDragRequested(m_dragGesture.get(), image);
    };
    if (reply->isFinished())
        ready();
    else
        connect(reply, &adqt::widgets::AdImageReply::finished, m_dragGesture.get(), ready);
}

void HistoryEntryCard::applyTheme(const styles::ThemeColorScheme& scheme) {
    m_scheme = scheme;
    QPalette primary = m_selectionCheckbox->palette();
    primary.setColor(QPalette::WindowText, scheme.map.colorText);
    m_selectionCheckbox->setPalette(primary);
    QFont dateFont = m_selectionCheckbox->font();
    dateFont.setPixelSize(scheme.metricAlias.fontSizeLG);
    dateFont.setWeight(QFont::DemiBold);
    m_selectionCheckbox->setFont(dateFont);
    QFont gridDateFont = m_dateLabel->font();
    gridDateFont.setPixelSize(scheme.metricAlias.fontSize);
    gridDateFont.setWeight(QFont::DemiBold);
    m_dateLabel->setFont(gridDateFont);
    m_dateLabel->setPalette(primary);
    for (QLabel* label : {m_sourceLabel, m_summaryLabel, m_metadataLabel}) {
        history_page::applyEntryDescriptionFont(label, scheme);
    }
    QPalette secondary = m_summaryLabel->palette();
    secondary.setColor(QPalette::WindowText, scheme.map.colorTextSecondary);
    m_summaryLabel->setPalette(secondary);
    m_sourceLabel->setPalette(secondary);
    QPalette tertiary = m_metadataLabel->palette();
    tertiary.setColor(QPalette::WindowText, scheme.map.colorTextTertiary);
    m_metadataLabel->setPalette(tertiary);
    updateBackgroundStyle();
}

void HistoryEntryCard::updateBackgroundStyle() {
    m_sourceLabel->setStyleSheet(QString());
    updateSelectionCheckboxOverlay();
    update();
}

void HistoryEntryCard::enterEvent(QEnterEvent* event) {
    m_hovered = true;
    updateSelectionCheckboxOverlay();
    update();
    QFrame::enterEvent(event);
}

void HistoryEntryCard::leaveEvent(QEvent* event) {
    m_hovered = false;
    updateSelectionCheckboxOverlay();
    update();
    QFrame::leaveEvent(event);
}

void HistoryEntryCard::updateSelectionCheckboxOverlay() {
    if (!m_selectionCheckbox) {
        return;
    }
    if (m_viewMode == ViewMode::Grid) {
        const bool visible = m_hovered || m_selectionCheckbox->isChecked();
        m_selectionCheckbox->setVisible(visible);
        if (visible) {
            const QSize hint = m_selectionCheckbox->sizeHint();
            const int x = 10;
            const int y = 10;
            m_selectionCheckbox->setGeometry(x, y, hint.width(), hint.height());
            m_selectionCheckbox->raise();
        }
    } else {
        m_selectionCheckbox->setVisible(true);
    }
}

bool HistoryEntryCard::eventFilter(QObject* watched, QEvent* event) {
    if (m_dragOrigin) {
        const auto type = event->type();
        if ((type == QEvent::MouseButtonRelease &&
             static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) ||
            type == QEvent::MouseButtonPress ||
            ((type == QEvent::ShortcutOverride || type == QEvent::KeyPress) &&
             static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) ||
            (type == QEvent::Hide && watched == this) ||
            (type == QEvent::WindowDeactivate && watched == window())) {
            endDragGesture();
        } else if (type == QEvent::MouseMove) {
            const auto* mouse = static_cast<QMouseEvent*>(event);
            if (!mouse->buttons().testFlag(Qt::LeftButton)) {
                endDragGesture();
            } else if (!m_dragGesture && m_dragLoader &&
                       (mouse->globalPosition().toPoint() - *m_dragOrigin).manhattanLength() >=
                           QApplication::startDragDistance()) {
                loadDragImage();
                return false;
            }
        }
    }
    if (watched == parentWidget() && event->type() == QEvent::Resize) {
        updateResponsiveLayout();
    }
    return QFrame::eventFilter(watched, event);
}

void HistoryEntryCard::resizeEvent(QResizeEvent* event) {
    QFrame::resizeEvent(event);
    updateResponsiveLayout();
    updateSelectionCheckboxOverlay();
}

void HistoryEntryCard::updateResponsiveLayout() {
    if (m_viewMode == ViewMode::Grid) {
        m_layout->setDirection(QBoxLayout::TopToBottom);
        m_layout->setContentsMargins(6, 6, 6, 2);
        m_layout->setSpacing(0);
        m_details->setContentsMargins(8, 8, 8, 8);
        setMinimumHeight(0);
        if (m_preview != nullptr) {
            m_layout->setAlignment(m_preview, Qt::Alignment());
            m_preview->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            m_preview->setMinimumSize(0, kPreviewHeight - 8);
            m_preview->setMaximumSize(QWIDGETSIZE_MAX, kPreviewHeight - 8);
        }
        updateSelectionCheckboxOverlay();
        return;
    }

    const int availableWidth = parentWidget() != nullptr ? parentWidget()->width() : width();
    const bool wide = availableWidth >= history_page::kWideEntryBreakpoint;
    m_layout->setDirection(wide ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    m_layout->setContentsMargins(kHorizontalPadding, kVerticalPadding, kHorizontalPadding,
                                 kVerticalPadding);
    m_layout->setSpacing(18);
    m_details->setContentsMargins(0, 0, 0, 0);
    setMinimumHeight(wide ? 132 : minimumHeightForWidth(availableWidth));
    if (m_preview != nullptr) {
        m_layout->setAlignment(m_preview, Qt::AlignCenter);
        m_preview->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        m_preview->setFixedSize(wide ? 180
                                     : std::max(220, availableWidth - 2 * kHorizontalPadding),
                                wide ? 100 : kPreviewHeight);
    }
}

void HistoryEntryCard::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)
    const qreal borderWidth = std::max<qreal>(1.0, m_scheme.metricAlias.lineWidth);
    const QRectF shapeRect =
        adqt::widgets::detail::joinedButtonBorderRect(rect(), borderWidth, false, false);
    if (shapeRect.isEmpty()) {
        return;
    }
    const qreal radius = m_scheme.metricAlias.borderRadiusLG > 0
                             ? static_cast<qreal>(m_scheme.metricAlias.borderRadiusLG)
                             : 10.0;
    const QPainterPath shapePath =
        adqt::widgets::detail::roundedButtonPath(shapeRect, radius, radius, radius, radius);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillPath(shapePath, styles::mainWindowBackgroundColor(this, m_scheme.map.colorBgContainer));
    const QColor borderColor = (m_selectionCheckbox && m_selectionCheckbox->isChecked())
                                   ? m_scheme.map.colorPrimary
                                   : (underMouse() ? m_scheme.map.colorBorder
                                                   : m_scheme.map.colorBorderSecondary);
    painter.setPen(
        adqt::widgets::detail::makeButtonBorderPen(borderColor, borderWidth, Qt::SolidLine));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(shapePath);
}

} // namespace snow_shot::presentation::components

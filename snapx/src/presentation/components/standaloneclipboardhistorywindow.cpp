#include "snapx/presentation/components/standaloneclipboardhistorywindow.h"

#include "snapx/presentation/components/clipboardhistorypagewidget.h"
#include "snapx/presentation/styles/thememanager.h"
#include "snapx/presentation/styles/uistyleconfig.h"
#include "snapx/storage/clipboardhistoryservice.h"

#include <QApplication>
#include <QCursor>
#include <QEasingCurve>
#include <QEvent>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QPropertyAnimation>
#include <QScreen>
#include <QSizeGrip>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#ifdef Q_OS_WIN
#include <dwmapi.h>
#include <qt_windows.h>
#endif

namespace snow_shot::presentation {
namespace {
constexpr int kPopupWidth = 460;
constexpr int kPopupHeight = 560;
constexpr int kPopupMinWidth = 420;
constexpr int kPopupMinHeight = 460;

class ClipboardPopupShell final : public QWidget {
  public:
    explicit ClipboardPopupShell(QWidget* parent = nullptr)
        : QWidget(parent, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool) {
        setAttribute(Qt::WA_TranslucentBackground);
        setMinimumSize(kPopupMinWidth, kPopupMinHeight);
        resize(kPopupWidth, kPopupHeight);
    }

    void setScheme(const styles::ThemeColorScheme& scheme) {
        m_scheme = scheme;
        update();
    }

  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        const auto& cb = styles::UiStyleConfig::instance().values().clipboard;
        const QColor bg = QColor::isValidColorName(cb.windowBackground) ? QColor(cb.windowBackground)
                                                                         : QColor(0xFF, 0xFF, 0xFF);
        painter.setBrush(bg);
        const QColor border = m_scheme.map.colorBorderSecondary.isValid()
                                  ? m_scheme.map.colorBorderSecondary
                                  : QColor(0xE3, 0xE6, 0xEA);
        painter.setPen(QPen(border, 1.0));
        painter.drawRoundedRect(r, cb.windowRadius, cb.windowRadius);
    }

  private:
    styles::ThemeColorScheme m_scheme;
};

#ifdef Q_OS_WIN
void sendCtrlV() {
    INPUT inputs[4]{};
    inputs[0].type = INPUT_KEYBOARD;
    inputs[0].ki.wVk = VK_CONTROL;
    inputs[1].type = INPUT_KEYBOARD;
    inputs[1].ki.wVk = 'V';
    inputs[2].type = INPUT_KEYBOARD;
    inputs[2].ki.wVk = 'V';
    inputs[2].ki.dwFlags = KEYEVENTF_KEYUP;
    inputs[3].type = INPUT_KEYBOARD;
    inputs[3].ki.wVk = VK_CONTROL;
    inputs[3].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(4, inputs, sizeof(INPUT));
}
#endif
} // namespace

StandaloneClipboardHistoryWindow::StandaloneClipboardHistoryWindow(QObject* parent)
    : QObject(parent), m_blurHideTimer(new QTimer(this)) {
    m_blurHideTimer->setSingleShot(true);
    m_blurHideTimer->setInterval(200);
    connect(m_blurHideTimer, &QTimer::timeout, this, [this] {
        if (!m_frameWindow || !m_frameWindow->isVisible() || m_pinned || m_draggingOut) {
            return;
        }
        if (m_page && m_page->hasActiveOverlay()) {
            return;
        }
        if (m_frameWindow->isActiveWindow()) {
            return;
        }
        close();
    });
    connect(&styles::ThemeManager::instance(), &styles::ThemeManager::themeChanged, this,
            [this](const styles::ThemeColorScheme& scheme) {
                if (auto* shell = static_cast<ClipboardPopupShell*>(m_frameWindow.data())) {
                    shell->setScheme(scheme);
                }
                if (m_page) {
                    m_page->applyTheme(scheme);
                }
            });
}

StandaloneClipboardHistoryWindow::~StandaloneClipboardHistoryWindow() {
    close();
    if (m_frameWindow) {
        m_frameWindow->deleteLater();
    }
}

void StandaloneClipboardHistoryWindow::setWindowIcon(const QIcon& icon) {
    m_windowIcon = icon;
    if (m_frameWindow) {
        m_frameWindow->setWindowIcon(icon);
    }
}

void StandaloneClipboardHistoryWindow::toggle(QScreen* screen) {
    if (isVisible()) {
        close();
    } else {
        show(screen);
    }
}

void StandaloneClipboardHistoryWindow::capturePreviousForegroundWindow() {
#ifdef Q_OS_WIN
    const HWND fg = GetForegroundWindow();
    if (fg != nullptr &&
        (!m_frameWindow || fg != reinterpret_cast<HWND>(m_frameWindow->winId()))) {
        DWORD pid = 0;
        GetWindowThreadProcessId(fg, &pid);
        if (pid != GetCurrentProcessId()) {
            m_previousForegroundHwnd = reinterpret_cast<quintptr>(fg);
        }
    }
#endif
}

void StandaloneClipboardHistoryWindow::positionNearCursor(QScreen* screen) {
    if (!m_frameWindow) {
        return;
    }
    const QPoint cursor = QCursor::pos();
    if (!screen) {
        screen = QGuiApplication::screenAt(cursor);
    }
    if (!screen) {
        screen = QGuiApplication::primaryScreen();
    }
    if (!screen) {
        return;
    }
    const QRect avail = screen->availableGeometry();
    const int w = std::min(m_frameWindow->width(), avail.width());
    const int h = std::min(m_frameWindow->height(), avail.height());
    int x = cursor.x() + 8;
    int y = cursor.y() + 8;
    if (x + w > avail.right()) {
        x = std::max(avail.left(), avail.right() - w + 1);
    }
    if (y + h > avail.bottom()) {
        y = std::max(avail.top(), avail.bottom() - h + 1);
    }
    x = std::max(avail.left(), x);
    y = std::max(avail.top(), y);
    m_frameWindow->move(x, y);
}

void StandaloneClipboardHistoryWindow::prewarm() {
    ensureWindow();
}

void StandaloneClipboardHistoryWindow::trimMemory() {
    if (m_page && (!m_frameWindow || !m_frameWindow->isVisible())) {
        m_page->trimMemory();
    }
}

void StandaloneClipboardHistoryWindow::ensureWindow() {
    if (m_frameWindow) {
        return;
    }
    auto* shell = new ClipboardPopupShell();
    shell->setObjectName(QStringLiteral("standalone-clipboard-history-popup"));
    shell->setScheme(styles::ThemeManager::instance().themeColorScheme());
    if (!m_windowIcon.isNull()) {
        shell->setWindowIcon(m_windowIcon);
    }

    auto* layout = new QVBoxLayout(shell);
    layout->setContentsMargins(1, 1, 1, 1);
    layout->setSpacing(0);

    m_page = new ClipboardHistoryPageWidget(shell);
    m_page->setObjectName(QStringLiteral("standalone-clipboard-history-page"));
    layout->addWidget(m_page, 1);

    auto* grip = new QSizeGrip(shell);
    grip->setFixedSize(14, 14);
    grip->raise();

    connect(m_page, &ClipboardHistoryPageWidget::toggleWindowPinRequested, this, [this] {
        m_pinned = !m_pinned;
        if (m_page) {
            m_page->setPinnedWindowState(m_pinned);
        }
    });
    connect(m_page, &ClipboardHistoryPageWidget::closeWindowRequested, this,
            &StandaloneClipboardHistoryWindow::close);
    connect(m_page, &ClipboardHistoryPageWidget::pinToScreenRequested, this, [this] {
        if (!m_pinned) {
            close();
        }
        emit pinRequested();
    });
    connect(m_page, &ClipboardHistoryPageWidget::dragOutStateChanged, this,
            [this](bool dragging) { m_draggingOut = dragging; });
    connect(m_page, &ClipboardHistoryPageWidget::itemActivated, this,
            [this](const QString& id, bool paste) {
                if (storage::ClipboardHistoryService::instance().copyToClipboard(id)) {
                    pasteIntoPreviousWindow(paste);
                }
            });
    connect(m_page, &ClipboardHistoryPageWidget::itemsActivated, this,
            [this](const QVector<QString>& ids, bool paste) {
                if (storage::ClipboardHistoryService::instance().copyMultipleToClipboard(ids)) {
                    pasteIntoPreviousWindow(paste);
                }
            });

    shell->installEventFilter(this);
#ifdef Q_OS_WIN
    if (const HWND hwnd = reinterpret_cast<HWND>(shell->winId())) {
        const BOOL disableTransitions = TRUE;
        DwmSetWindowAttribute(hwnd, DWMWA_TRANSITIONS_FORCEDISABLED, &disableTransitions,
                              sizeof(disableTransitions));
    }
#endif
    m_frameWindow = shell;
    const auto syncShellSize = [shell]() {
        const auto& cb = styles::UiStyleConfig::instance().values().clipboard;
        shell->resize(cb.windowWidth, cb.windowHeight);
        shell->update();
    };
    syncShellSize();
    connect(&styles::UiStyleConfig::instance(), &styles::UiStyleConfig::styleChanged, shell,
            syncShellSize);
}

void StandaloneClipboardHistoryWindow::show(QScreen* screen) {
    capturePreviousForegroundWindow();
    ensureWindow();

    positionNearCursor(screen);
    if (auto* existingAnim = m_frameWindow->findChild<QPropertyAnimation*>(
            QStringLiteral("snapxClipboardWindowFade"))) {
        existingAnim->stop();
        existingAnim->deleteLater();
    }
    m_frameWindow->setProperty("snapxClosing", false);
    m_frameWindow->setWindowOpacity(1.0);
    if (m_page) {
        m_page->setPinnedWindowState(m_pinned);
        m_page->refresh();
    }
    if (auto* layout = m_frameWindow->layout()) {
        layout->activate();
    }
    m_frameWindow->show();
    m_frameWindow->raise();
    m_frameWindow->activateWindow();
    if (m_page) {
        m_page->focusSearchInput();
    }
}

void StandaloneClipboardHistoryWindow::pasteIntoPreviousWindow(bool performPaste) {
    if (!m_pinned) {
        close();
    }
#ifdef Q_OS_WIN
    if (performPaste && m_previousForegroundHwnd != 0) {
        const HWND target = reinterpret_cast<HWND>(m_previousForegroundHwnd);
        if (IsWindow(target)) {
            QTimer::singleShot(50, this, [this, target] {
                if (IsWindow(target)) {
                    SetForegroundWindow(target);
                    QTimer::singleShot(30, this, [] { sendCtrlV(); });
                }
            });
        }
    }
#else
    Q_UNUSED(performPaste);
#endif
}

void StandaloneClipboardHistoryWindow::scheduleAutoHide() {
    if (!m_pinned && !m_draggingOut && (!m_page || !m_page->hasActiveOverlay())) {
        m_blurHideTimer->start();
    }
}

bool StandaloneClipboardHistoryWindow::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_frameWindow) {
        if (event->type() == QEvent::WindowDeactivate) {
            if (m_pinned) {
                QTimer::singleShot(50, this, [this] { capturePreviousForegroundWindow(); });
            } else {
                scheduleAutoHide();
            }
        } else if (event->type() == QEvent::WindowActivate) {
            m_blurHideTimer->stop();
        } else if (event->type() == QEvent::Resize) {
            if (auto* grip = m_frameWindow->findChild<QSizeGrip*>()) {
                grip->move(m_frameWindow->width() - grip->width() - 2,
                           m_frameWindow->height() - grip->height() - 2);
                grip->raise();
            }
        }
    }
    return QObject::eventFilter(watched, event);
}

void StandaloneClipboardHistoryWindow::close() {
    m_blurHideTimer->stop();
    if (!m_frameWindow || !m_frameWindow->isVisible()) {
        return;
    }
    if (auto* existingAnim = m_frameWindow->findChild<QPropertyAnimation*>(
            QStringLiteral("snapxClipboardWindowFade"))) {
        existingAnim->stop();
        existingAnim->deleteLater();
    }
    m_frameWindow->setProperty("snapxClosing", false);
    m_frameWindow->hide();
}

bool StandaloneClipboardHistoryWindow::isVisible() const {
    return m_frameWindow != nullptr && m_frameWindow->isVisible();
}

} // namespace snow_shot::presentation

#include "snapx/platform/windows/windowalwaysontop.h"

#include "snapx/storage/applicationstorage.h"
#include "snapx/storage/configurationstore.h"
#include "snapx/storage/settingsadapters.h"

#include <algorithm>

#include <QDebug>
#include <QGuiApplication>
#include <QHash>
#include <QPainter>
#include <QPointer>
#include <QScreen>
#include <QShowEvent>
#include <QTimer>
#include <QWidget>
#include <qt_windows.h>

namespace snow_shot::platform::windows {

bool detail::isWindowAlwaysOnTopTarget(const QString& className, Qt::WindowType windowType) {
    if (windowType == Qt::Popup || windowType == Qt::ToolTip)
        return false;
    for (const auto& excluded :
         {QStringLiteral("Progman"), QStringLiteral("WorkerW"), QStringLiteral("Shell_TrayWnd"),
          QStringLiteral("Shell_SecondaryTrayWnd"), QStringLiteral("#32768"),
          QStringLiteral("tooltips_class32")}) {
        if (className.compare(excluded, Qt::CaseInsensitive) == 0)
            return false;
    }
    return !className.isEmpty();
}

namespace {

bool queryVisibleWindowRect(HWND hwnd, RECT* outRect) {
    if (outRect == nullptr || !IsWindow(hwnd)) {
        return false;
    }
    using DwmGetWindowAttributeFn = HRESULT(WINAPI*)(HWND, DWORD, PVOID, DWORD);
    static const auto dwmGetWindowAttribute = []() -> DwmGetWindowAttributeFn {
        HMODULE module = GetModuleHandleW(L"dwmapi.dll");
        if (module == nullptr) {
            module = LoadLibraryExW(L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        }
        return module != nullptr
                   ? reinterpret_cast<DwmGetWindowAttributeFn>(
                         GetProcAddress(module, "DwmGetWindowAttribute"))
                   : nullptr;
    }();
    constexpr DWORD kDwmwaExtendedFrameBounds = 9;
    if (dwmGetWindowAttribute != nullptr &&
        SUCCEEDED(dwmGetWindowAttribute(hwnd, kDwmwaExtendedFrameBounds, outRect, sizeof(RECT))) &&
        outRect->right > outRect->left && outRect->bottom > outRect->top) {
        return true;
    }
    return GetWindowRect(hwnd, outRect) != FALSE;
}

qreal targetWindowDpr(HWND hwnd, const RECT& physicalRect) {
    using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
    static const auto getDpiForWindow = []() -> GetDpiForWindowFn {
        HMODULE user32 = GetModuleHandleW(L"user32.dll");
        return user32 != nullptr ? reinterpret_cast<GetDpiForWindowFn>(
                                       GetProcAddress(user32, "GetDpiForWindow"))
                                 : nullptr;
    }();
    if (getDpiForWindow != nullptr) {
        const UINT dpi = getDpiForWindow(hwnd);
        if (dpi > 0) {
            return static_cast<qreal>(dpi) / 96.0;
        }
    }
    const QPoint physicalCenter((physicalRect.left + physicalRect.right) / 2,
                                (physicalRect.top + physicalRect.bottom) / 2);
    for (QScreen* screen : QGuiApplication::screens()) {
        if (screen == nullptr) {
            continue;
        }
        const qreal dpr = screen->devicePixelRatio() > 0.0 ? screen->devicePixelRatio() : 1.0;
        const QRect logicalGeom = screen->geometry();
        const QRect physicalGeom(qRound(logicalGeom.x() * dpr), qRound(logicalGeom.y() * dpr),
                                 qRound(logicalGeom.width() * dpr),
                                 qRound(logicalGeom.height() * dpr));
        if (physicalGeom.contains(physicalCenter)) {
            return dpr;
        }
    }
    if (const QScreen* primary = QGuiApplication::primaryScreen()) {
        return primary->devicePixelRatio() > 0.0 ? primary->devicePixelRatio() : 1.0;
    }
    return 1.0;
}

QRect mapPhysicalRectToLogical(HWND hwnd, const RECT& physicalRect) {
    const qreal dpr = targetWindowDpr(hwnd, physicalRect);
    const int w = std::max(1, qRound((physicalRect.right - physicalRect.left) / dpr));
    const int h = std::max(1, qRound((physicalRect.bottom - physicalRect.top) / dpr));
    const HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    if (monitor != nullptr) {
        MONITORINFOEXW mi{};
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(monitor, &mi)) {
            const QString deviceName = QString::fromWCharArray(mi.szDevice);
            for (QScreen* screen : QGuiApplication::screens()) {
                if (screen != nullptr && screen->name() == deviceName) {
                    const QRect logicalOrigin = screen->geometry();
                    const qreal screenDpr =
                        screen->devicePixelRatio() > 0.0 ? screen->devicePixelRatio() : dpr;
                    const int x = logicalOrigin.x() +
                                  qRound((physicalRect.left - mi.rcMonitor.left) / screenDpr);
                    const int y = logicalOrigin.y() +
                                  qRound((physicalRect.top - mi.rcMonitor.top) / screenDpr);
                    return QRect(x, y, w, h);
                }
            }
        }
    }
    return QRect(qRound(physicalRect.left / dpr), qRound(physicalRect.top / dpr), w, h);
}

class AlwaysOnTopBorderOverlay final : public QWidget {
  public:
    explicit AlwaysOnTopBorderOverlay(HWND target)
        : QWidget(nullptr, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool |
                               Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus),
          m_target(target) {
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_ShowWithoutActivating);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_DeleteOnClose);

        m_timer = new QTimer(this);
        m_timer->setInterval(50);
        connect(m_timer, &QTimer::timeout, this, &AlwaysOnTopBorderOverlay::syncToTarget);
        m_timer->start();
    }

    void refreshStyle() {
        syncToTarget();
        update();
    }

  protected:
    void showEvent(QShowEvent* event) override {
        QWidget::showEvent(event);
        const HWND hwnd = reinterpret_cast<HWND>(winId());
        const LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE,
                          exStyle | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE);
    }

    void paintEvent(QPaintEvent*) override {
        const storage::InterfaceSettings settings;
        const int borderWidth = std::clamp(settings.alwaysOnTopBorderWidth(), 0, 16);
        if (borderWidth <= 0) {
            return;
        }
        QColor color = settings.alwaysOnTopBorderColor();
        if (!color.isValid()) {
            color = QColor(0x16, 0x77, 0xFF);
        }
        const int borderRadius = std::clamp(settings.alwaysOnTopBorderRadius(), 0, 64);
        QPainter painter(this);
        if (borderRadius > 0) {
            painter.setRenderHint(QPainter::Antialiasing, true);
            QPen pen(color, borderWidth);
            pen.setJoinStyle(Qt::RoundJoin);
            painter.setPen(pen);
            painter.setBrush(Qt::NoBrush);
            const qreal half = borderWidth / 2.0;
            const QRectF borderRect = QRectF(rect()).adjusted(half, half, -half, -half);
            const qreal maxRadius = std::min(borderRect.width(), borderRect.height()) / 2.0;
            const qreal radius = std::min<qreal>(borderRadius, maxRadius);
            painter.drawRoundedRect(borderRect, radius, radius, Qt::AbsoluteSize);
            return;
        }
        painter.setRenderHint(QPainter::Antialiasing, false);
        QPen pen(color, borderWidth);
        pen.setJoinStyle(Qt::MiterJoin);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        const int half = borderWidth / 2;
        painter.drawRect(rect().adjusted(half, half, -half - (borderWidth % 2), -half - (borderWidth % 2)));
    }

  private:
    void syncToTarget() {
        if (!IsWindow(m_target)) {
            close();
            return;
        }
        const LONG_PTR style = GetWindowLongPtrW(m_target, GWL_EXSTYLE);
        if ((style & WS_EX_TOPMOST) != 0) {
            m_confirmedTopmost = true;
        } else if (m_confirmedTopmost || m_pendingTopmostChecks >= 20) {
            close();
            return;
        } else {
            ++m_pendingTopmostChecks;
        }
        const storage::InterfaceSettings settings;
        const int borderWidth = std::clamp(settings.alwaysOnTopBorderWidth(), 0, 16);
        if (borderWidth <= 0 || !IsWindowVisible(m_target) || IsIconic(m_target)) {
            if (isVisible()) {
                hide();
            }
            return;
        }
        RECT rect{};
        if (!queryVisibleWindowRect(m_target, &rect)) {
            return;
        }
        const QRect targetGeom = mapPhysicalRectToLogical(m_target, rect);
        if (geometry() != targetGeom) {
            setGeometry(targetGeom);
        }
        if (!isVisible()) {
            show();
        }
        SetWindowPos(reinterpret_cast<HWND>(winId()), HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }

    HWND m_target = nullptr;
    QTimer* m_timer = nullptr;
    bool m_confirmedTopmost = false;
    int m_pendingTopmostChecks = 0;
};

QHash<WId, QPointer<AlwaysOnTopBorderOverlay>>& activeBorders() {
    static auto* map = new QHash<WId, QPointer<AlwaysOnTopBorderOverlay>>();
    return *map;
}

void updateBorderOverlay(WId window, bool enabled) {
    auto& borders = activeBorders();
    if (!enabled) {
        if (auto existing = borders.take(window)) {
            existing->close();
        }
        return;
    }
    static bool subscribed = false;
    if (!subscribed) {
        subscribed = true;
        QObject::connect(&storage::ApplicationStorage::instance().configuration(),
                         &storage::ConfigurationStore::valueChanged, qApp,
                         [](const QString& key, const QJsonValue&) {
                             if (key == QStringLiteral("interface/always_on_top_border_color") ||
                                 key == QStringLiteral("interface/always_on_top_border_width") ||
                                 key == QStringLiteral("interface/always_on_top_border_radius")) {
                                 auto& currentBorders = activeBorders();
                                 for (auto it = currentBorders.begin(); it != currentBorders.end();) {
                                     if (!it.value()) {
                                         it = currentBorders.erase(it);
                                         continue;
                                     }
                                     it.value()->refreshStyle();
                                     ++it;
                                 }
                             }
                         });
    }
    if (auto existing = borders.value(window)) {
        existing->refreshStyle();
        return;
    }
    auto* overlay = new AlwaysOnTopBorderOverlay(reinterpret_cast<HWND>(window));
    borders.insert(window, overlay);
    QObject::connect(overlay, &QObject::destroyed, overlay, [window, overlay]() {
        auto& currentBorders = activeBorders();
        const auto it = currentBorders.find(window);
        if (it != currentBorders.end() && (it.value().isNull() || it.value().data() == overlay)) {
            currentBorders.erase(it);
        }
    });
    overlay->refreshStyle();
}

bool eligibleWindow(WId id) {
    const HWND window = reinterpret_cast<HWND>(id);
    if (!IsWindow(window) || !IsWindowVisible(window) || IsIconic(window) ||
        window == GetDesktopWindow() || window == GetShellWindow())
        return false;

    wchar_t name[256]{};
    if (GetClassNameW(window, name, 256) == 0)
        return false;
    const auto* widget = QWidget::find(id);
    return detail::isWindowAlwaysOnTopTarget(QString::fromWCharArray(name),
                                             widget ? widget->windowType() : Qt::Window);
}

WindowAlwaysOnTopAccess nativeAccess() {
    return {[]() -> std::optional<QPoint> {
                if (QGuiApplication::platformName() != QStringLiteral("windows"))
                    return std::nullopt;
                POINT point{};
                if (!GetCursorPos(&point))
                    return std::nullopt;
                return QPoint(point.x, point.y);
            },
            [](const QPoint& position) {
                return reinterpret_cast<WId>(WindowFromPoint({position.x(), position.y()}));
            },
            [](WId id) {
                return reinterpret_cast<WId>(GetAncestor(reinterpret_cast<HWND>(id), GA_ROOT));
            },
            eligibleWindow,
            [](WId id) -> std::optional<bool> {
                SetLastError(ERROR_SUCCESS);
                const LONG_PTR style = GetWindowLongPtrW(reinterpret_cast<HWND>(id), GWL_EXSTYLE);
                if (style == 0 && GetLastError() != ERROR_SUCCESS)
                    return std::nullopt;
                return (style & WS_EX_TOPMOST) != 0;
            },
            [](WId id, bool enabled, quint32 flags) {
                if (!SetWindowPos(reinterpret_cast<HWND>(id),
                                  enabled ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, flags)) {
                    qWarning() << "Could not change the window's Always on Top state:"
                               << GetLastError();
                    return false;
                }
                return true;
            }};
}

} // namespace

WindowAlwaysOnTopResult
toggleWindowUnderCursorAlwaysOnTop(const WindowAlwaysOnTopAccess& access,
                                   const LocalWindowAlwaysOnTopHandler& localHandler) {
    const auto fail = [] {
        qWarning("Could not toggle Always on Top for the window under the cursor");
        return WindowAlwaysOnTopResult::Failed;
    };
    if (!access.cursorPosition || !access.windowAt || !access.rootWindow || !access.eligible)
        return fail();
    const auto position = access.cursorPosition();
    WId window = 0;
    if (position) {
        if (const WId hit = access.windowAt(*position)) {
            const WId candidate = access.rootWindow(hit);
            if (candidate && access.eligible(candidate)) {
                window = candidate;
            }
        }
    }
    if (!window && QGuiApplication::platformName() == QStringLiteral("windows")) {
        if (const HWND fg = GetForegroundWindow()) {
            const WId candidate = access.rootWindow(reinterpret_cast<WId>(fg));
            if (candidate && access.eligible(candidate)) {
                window = candidate;
            }
        }
    }
    if (!window)
        return WindowAlwaysOnTopResult::Ignored;
    if (localHandler) {
        if (const auto handled = localHandler(window))
            return *handled ? WindowAlwaysOnTopResult::ChangeRequested : fail();
    }
    if (!access.alwaysOnTop || !access.setAlwaysOnTop)
        return fail();
    const auto current = access.alwaysOnTop(window);
    if (!current)
        return fail();
    // Foreign windows need not be pumping messages. Never wait for their
    // owning thread from the application's GUI thread.
    if (!access.setAlwaysOnTop(window, !*current,
                               SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS))
        return fail();
    updateBorderOverlay(window, !*current);
    if (auto* widget = QWidget::find(window)) {
        const auto flags = *current ? widget->windowFlags() & ~Qt::WindowStaysOnTopHint
                                    : widget->windowFlags() | Qt::WindowStaysOnTopHint;
        widget->overrideWindowFlags(flags);
    }
    return WindowAlwaysOnTopResult::ChangeRequested;
}

WindowAlwaysOnTopResult
toggleWindowUnderCursorAlwaysOnTop(const LocalWindowAlwaysOnTopHandler& localHandler) {
    return toggleWindowUnderCursorAlwaysOnTop(nativeAccess(), localHandler);
}

} // namespace snow_shot::platform::windows

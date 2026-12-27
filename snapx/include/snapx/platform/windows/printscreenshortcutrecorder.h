#ifndef SNAPX_PLATFORM_WINDOWS_PRINTSCREENSHORTCUTRECORDER_H
#define SNAPX_PLATFORM_WINDOWS_PRINTSCREENSHORTCUTRECORDER_H

#include <Qt>

#include <functional>
#include <memory>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

class QKeyEvent;
class QWidget;

namespace snow_shot::platform::windows {

#ifdef Q_OS_WIN
struct PrintScreenHookApi {
    decltype(&SetWindowsHookExW) installHook = &SetWindowsHookExW;
    decltype(&UnhookWindowsHookEx) removeHook = &UnhookWindowsHookEx;
    decltype(&CallNextHookEx) nextHook = &CallNextHookEx;
    decltype(&GetForegroundWindow) foregroundWindow = &GetForegroundWindow;
    decltype(&GetAsyncKeyState) asyncKeyState = &GetAsyncKeyState;
    std::function<bool()> supported;
};
#endif

class PrintScreenShortcutRecorder final {
  public:
    using Handler = std::function<void(Qt::KeyboardModifiers)>;
    using KeyHandler = std::function<void(Qt::Key, Qt::KeyboardModifiers)>;

    PrintScreenShortcutRecorder(QWidget& target, Handler handler);
    PrintScreenShortcutRecorder(QWidget& target, KeyHandler handler);
#ifdef Q_OS_WIN
    PrintScreenShortcutRecorder(QWidget& target, Handler handler, PrintScreenHookApi api);
    PrintScreenShortcutRecorder(QWidget& target, KeyHandler handler, PrintScreenHookApi api);
#endif
    ~PrintScreenShortcutRecorder();

    bool handleKeyEvent(const QKeyEvent& event);
    void cancelPendingCapture();

  private:
    class Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace snow_shot::platform::windows

#endif // SNAPX_PLATFORM_WINDOWS_PRINTSCREENSHORTCUTRECORDER_H

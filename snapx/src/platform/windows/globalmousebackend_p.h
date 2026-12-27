#ifndef SNAPX_PLATFORM_WINDOWS_GLOBALMOUSEBACKEND_P_H
#define SNAPX_PLATFORM_WINDOWS_GLOBALMOUSEBACKEND_P_H

#include "snapx/presentation/globalmousemanager.h"

#include <qt_windows.h>

namespace snow_shot::presentation::detail {
struct GlobalMouseNativeApi {
    decltype(&SetWindowsHookExW) installHook = SetWindowsHookExW;
    decltype(&UnhookWindowsHookEx) removeHook = UnhookWindowsHookEx;
    decltype(&GetAsyncKeyState) keyState = GetAsyncKeyState;
    decltype(&SendInput) sendInput = SendInput;
    decltype(&CallNextHookEx) nextHook = CallNextHookEx;
    std::function<bool()> supported;
    decltype(&GetCursorPos) cursorPosition = GetCursorPos;
};

[[nodiscard]] std::unique_ptr<GlobalMouseBackend>
createGlobalMouseBackend(GlobalMouseNativeApi api);
} // namespace snow_shot::presentation::detail

namespace snow_shot::presentation {
[[nodiscard]] std::unique_ptr<GlobalMouseBackend> createWindowsGlobalMouseBackend();
}
#endif

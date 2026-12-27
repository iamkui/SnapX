#ifndef SNAPX_PRESENTATION_GLOBALSHORTCUTBACKEND_P_H
#define SNAPX_PRESENTATION_GLOBALSHORTCUTBACKEND_P_H

#include "snapx/presentation/globalshortcutmanager.h"

#include <memory>

namespace snow_shot::presentation {

[[nodiscard]] std::unique_ptr<GlobalShortcutBackend> createPlatformGlobalShortcutBackend();

#ifdef Q_OS_WIN
[[nodiscard]] std::unique_ptr<GlobalShortcutBackend> createWindowsGlobalShortcutBackend();
#endif
#ifdef Q_OS_MACOS
[[nodiscard]] std::unique_ptr<GlobalShortcutBackend> createMacOSGlobalShortcutBackend();
#endif

} // namespace snow_shot::presentation

#endif // SNAPX_PRESENTATION_GLOBALSHORTCUTBACKEND_P_H

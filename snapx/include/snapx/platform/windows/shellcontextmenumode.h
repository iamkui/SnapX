#ifndef SNAPX_PLATFORM_WINDOWS_SHELLCONTEXTMENUMODE_H
#define SNAPX_PLATFORM_WINDOWS_SHELLCONTEXTMENUMODE_H

namespace snow_shot::platform::windows {

// Keep this Qt-independent: the packaged Explorer command also consumes this mode.
enum class ShellContextMenuMode { Disabled, ImageAndDocumentFiles, ImageFiles };

} // namespace snow_shot::platform::windows

#endif

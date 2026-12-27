#ifndef SNAPX_PRESENTATION_STYLES_THEMECONFIG_P_H
#define SNAPX_PRESENTATION_STYLES_THEMECONFIG_P_H

#include "snapx/presentation/styles/themecolorscheme.h"
#include "theme/theme_types.h"

namespace snow_shot::presentation::styles::detail {
inline adqt::theme::ThemeScheme toAdqtScheme(ThemeAppearance appearance) {
    return appearance == ThemeAppearance::Dark ? adqt::theme::ThemeScheme::Dark
                                               : adqt::theme::ThemeScheme::Light;
}

inline adqt::theme::ThemeDensity toAdqtDensity(ThemePreset preset) {
    return preset == ThemePreset::Compact ? adqt::theme::ThemeDensity::Compact
                                          : adqt::theme::ThemeDensity::Comfortable;
}

adqt::theme::ThemeConfig toAdqtThemeConfig(const ThemeStyleConfig& config);
} // namespace snow_shot::presentation::styles::detail

#endif // SNAPX_PRESENTATION_STYLES_THEMECONFIG_P_H

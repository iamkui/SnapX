#ifndef SNAPX_PRESENTATION_COMPONENTS_SETTINGSCUSTOMWIDGET_H
#define SNAPX_PRESENTATION_COMPONENTS_SETTINGSCUSTOMWIDGET_H

#include "snapx/presentation/settings/settingscatalog.h"
#include "snapx/presentation/styles/themecolorscheme.h"

#include <QWidget>

namespace snow_shot::presentation::settings {
class SettingsRegistry;
class SettingsRuntimeSession;
} // namespace snow_shot::presentation::settings

class SettingsCustomWidget : public QWidget {
  public:
    explicit SettingsCustomWidget(QWidget* parent = nullptr) : QWidget(parent) {}
    ~SettingsCustomWidget() override = default;

    virtual void applyTheme(const snow_shot::presentation::styles::ThemeColorScheme& scheme) = 0;
    virtual void retranslateUi() = 0;
};

[[nodiscard]] SettingsCustomWidget* createSettingsCustomWidget(
    snow_shot::presentation::settings::SettingsCustomRenderer renderer,
    const snow_shot::presentation::settings::SettingsRegistry& registry,
    const snow_shot::presentation::settings::SettingsItemDefinition& definition,
    snow_shot::presentation::settings::SettingsRuntimeSession& runtimeSession,
    QWidget* parent = nullptr);

#endif // SNAPX_PRESENTATION_COMPONENTS_SETTINGSCUSTOMWIDGET_H

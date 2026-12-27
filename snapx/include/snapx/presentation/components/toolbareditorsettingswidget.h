#ifndef SNAPX_PRESENTATION_COMPONENTS_TOOLBAREDITSETTINGSWIDGET_H
#define SNAPX_PRESENTATION_COMPONENTS_TOOLBAREDITSETTINGSWIDGET_H

#include "snapx/presentation/components/settingscustomwidget.h"
#include "snapx/storage/settingsadapters.h"

#include <memory>

class QEvent;

namespace snow_shot::presentation::settings {
class SettingsRuntimeSession;
}

class ToolbarEditorSettingsWidget final : public SettingsCustomWidget {
  public:
    ToolbarEditorSettingsWidget(
        snow_shot::presentation::settings::SettingsCustomRenderer renderer,
        snow_shot::storage::ScreenshotToolbarLayoutKind layoutKind,
        snow_shot::presentation::settings::SettingsRuntimeSession& runtimeSession,
        QWidget* parent = nullptr);
    ~ToolbarEditorSettingsWidget() override;

    void applyTheme(const snow_shot::presentation::styles::ThemeColorScheme& scheme) override;
    void retranslateUi() override;

  protected:
    void changeEvent(QEvent* event) override;

  private:
    struct Private;
    std::unique_ptr<Private> m_private;
};

#endif // SNAPX_PRESENTATION_COMPONENTS_TOOLBAREDITSETTINGSWIDGET_H

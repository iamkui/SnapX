#include "snapx/presentation/components/screenrecordingsettingsdialog.h"
#include "snapx/presentation/components/screenrecordingmodal.h"

#include "snapx/presentation/globalshortcutmanager.h"
#include "snapx/presentation/settings/settingsformfield.h"
#include "snapx/presentation/settings/settingsruntimesession.h"
#include "snapx/presentation/styles/thememanager.h"
#include "widgets/form.h"
#include "widgets/modal.h"

#include <QCoreApplication>
#include <QDebug>
#include <QEvent>
#include <QGridLayout>
#include <QVBoxLayout>

#include <utility>

namespace snow_shot::presentation {
namespace {
namespace settings = snow_shot::presentation::settings;
namespace fields = components::form_fields;
using namespace adqt::widgets;

settings::SettingsRegistry recordingRegistry() {
    qInfo() << "recordingRegistry: start";
    QVector<settings::SettingsPageDefinition> pages;
    for (const auto& page : settings::builtInSettingsRegistry().pages()) {
        if (page.id != QStringLiteral("screen-recording")) {
            continue;
        }
        auto recordingPage = page;
        // The feature page owns all ordinary recording preferences, independent
        // of how its sections are grouped or reset. Toolbar editors stay on the
        // main settings page; the compact dialog has no navigation.
        recordingPage.relatedLinks.clear();
        pages.append(std::move(recordingPage));
    }
    if (pages.isEmpty() || pages.first().sections.isEmpty()) {
        qInfo() << "recordingRegistry: empty pages/sections";
        return settings::SettingsRegistry(settings::SettingsCatalog({}, {}, {}));
    }
    const settings::SettingsLocation initial{
        pages.first().id, pages.first().sections.first().id, {}};
    qInfo() << "recordingRegistry: building catalog";
    return settings::SettingsRegistry(settings::SettingsCatalog(std::move(pages), {}, initial));
}

class ScreenRecordingSettingsBody final : public QWidget {
  public:
    explicit ScreenRecordingSettingsBody(AdModal& modal)
        : m_modal(modal), m_registry(recordingRegistry()), m_backend(m_shortcuts),
          m_session(m_registry, m_backend) {
        qInfo() << "ScreenRecordingSettingsBody: body init start, fields=" << m_registry.fields().size();
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(
            styles::ThemeManager::instance().themeColorScheme().metricAlias.marginSM);
        m_form = new AdForm(this);
        m_form->setObjectName(QStringLiteral("screenRecordingSettingsForm"));
        fields::configureForm(m_form);
        auto* grid = new QGridLayout;
        fields::configureTwoColumnGrid(grid);

        for (const auto& descriptor : m_registry.fields()) {
            if (!settings::SettingsFormField::supports(descriptor))
                continue;
            qInfo() << "ScreenRecordingSettingsBody: creating field" << descriptor.id;
            fields::Options options;
            options.parent = m_form;
            options.form = m_form;
            options.popupInModal = true;
            auto* field = settings::SettingsFormField::create(descriptor, m_session, options);
            Q_ASSERT(field != nullptr);
            if (field != nullptr) {
                if (QWidget* editor = field->editor()) {
                    editor->setObjectName(descriptor.id);
                }
                m_fields.append(field);
            }
        }
        qInfo() << "ScreenRecordingSettingsBody: arranging grid, count=" << m_fields.size();
        // Adding a field rebuilds AdForm's default layout. Arrange the complete
        // set only after registration so those rebuilds cannot undo the grid.
        auto* formLayout = qobject_cast<QVBoxLayout*>(m_form->layout());
        int gridIndex = 0;
        for (int index = 0; index < m_fields.size(); ++index) {
            auto* controller = m_fields[index]->controller();
            auto* item = controller != nullptr ? controller->item() : nullptr;
            if (item == nullptr) {
                continue;
            }
            if (formLayout != nullptr) {
                formLayout->removeWidget(item);
            }
            grid->addWidget(item, gridIndex / 2, gridIndex % 2, Qt::AlignTop);
            ++gridIndex;
        }
        if (formLayout != nullptr) {
            formLayout->addLayout(grid);
        } else {
            layout->addLayout(grid);
        }
        m_form->setAutoFillBackground(false);
        layout->addWidget(m_form);
        connect(&styles::ThemeManager::instance(), &styles::ThemeManager::themeChanged, this,
                [layout, grid](const styles::ThemeColorScheme& scheme) {
                    layout->setSpacing(scheme.metricAlias.marginSM);
                    grid->setHorizontalSpacing(scheme.metricAlias.marginLG);
                });
        qInfo() << "ScreenRecordingSettingsBody: retranslate";
        retranslate();
        qInfo() << "ScreenRecordingSettingsBody: resetFields";
        m_form->setInitialValues(m_form->values());
        m_form->resetFields();
        qInfo() << "ScreenRecordingSettingsBody: sync fields";
        for (auto* field : m_fields)
            field->sync();
        if (!m_fields.isEmpty()) {
            if (QWidget* focusTarget = m_fields.first()->focusTarget()) {
                modal.setInitialFocusWidget(focusTarget);
            }
        }
        qInfo() << "ScreenRecordingSettingsBody: done";
    }

  protected:
    void changeEvent(QEvent* event) override {
        QWidget::changeEvent(event);
        if (event->type() == QEvent::LanguageChange)
            retranslate();
    }

  private:
    void retranslate() {
        m_modal.setWindowTitle(QCoreApplication::translate("ScreenRecordingSettingsDialog",
                                                           "Screen recording settings"));
        m_modal.setAcceptText(QCoreApplication::translate("ScreenRecordingSettingsDialog", "Done"));
        for (auto* field : m_fields)
            field->retranslateUi();
    }

    AdModal& m_modal;
    settings::SettingsRegistry m_registry;
    // Recording fields do not register shortcuts. The built-in backend shares the
    // same validation, storage notifications and write state as the settings page.
    GlobalShortcutManager m_shortcuts;
    settings::BuiltInSettingsBackend m_backend;
    settings::SettingsRuntimeSession m_session;
    AdForm* m_form = nullptr;
    QVector<settings::SettingsFormField*> m_fields;
};
} // namespace

adqt::widgets::AdModal* createScreenRecordingSettingsDialog(QWidget* owner, QObject* parent) {
    using namespace adqt::widgets;
    qInfo() << "createScreenRecordingSettingsDialog: creating modal, owner=" << owner;
    auto* modal = snow_shot::presentation::createScreenRecordingModal(parent, owner);
    modal->setObjectName(QStringLiteral("screenRecordingSettingsModal"));
    modal->setPreferredWidth(660);
    modal->setStandardButtons(AdModal::StandardButton::Ok);
    qInfo() << "createScreenRecordingSettingsDialog: constructing body";
    modal->setContentWidget(new ScreenRecordingSettingsBody(*modal));
    QObject::connect(modal, &AdModal::finished, modal, &QObject::deleteLater);
    qInfo() << "createScreenRecordingSettingsDialog: ready";
    return modal;
}
} // namespace snow_shot::presentation

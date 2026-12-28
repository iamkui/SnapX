#include "snapx/presentation/components/screenrecordingsettingsdialog.h"
#include "snapx/presentation/components/screenrecordingmodal.h"

#include "antd_icons.h"
#include "snapx/presentation/components/icons/icons.h"
#include "snapx/presentation/globalshortcutmanager.h"
#include "snapx/presentation/settings/settingsformfield.h"
#include "snapx/presentation/settings/settingsruntimesession.h"
#include "snapx/presentation/styles/thememanager.h"
#include "widgets/button.h"
#include "widgets/form.h"
#include "widgets/modal.h"

#include <QCoreApplication>
#include <QDebug>
#include <QEvent>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QScrollArea>
#include <QSet>
#include <QVBoxLayout>

#include <utility>

namespace snow_shot::presentation {
namespace {
namespace settings = snow_shot::presentation::settings;
namespace fields = components::form_fields;
namespace custom = icons::custom;
using namespace adqt::widgets;

QPixmap renderModalLogo(const QSize& size, const QWidget* widget) {
    adqt::icons::IconRenderRequest request;
    request.logicalSize = size;
    request.devicePixelRatio = widget != nullptr ? widget->devicePixelRatioF() : 1.0;
    return adqt::icons::renderIconPixmap(custom::app::ApplicationIcon(), request);
}

settings::SettingsRegistry recordingRegistry() {
    qInfo() << "recordingRegistry: start";
    QVector<settings::SettingsPageDefinition> pages;
    for (const auto& page : settings::builtInSettingsRegistry().pages()) {
        if (page.id != QStringLiteral("screen-recording")) {
            continue;
        }
        auto recordingPage = page;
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

struct SwitchRowWidgets {
    settings::SettingsFormField* field = nullptr;
    QLabel* titleLabel = nullptr;
    QLabel* descLabel = nullptr;
};

struct SectionCard {
    QFrame* card = nullptr;
    QFrame* headDivider = nullptr;
    QFrame* switchDivider = nullptr;
    QLabel* titleLabel = nullptr;
    QLabel* tagLabel = nullptr;
    QGridLayout* gridLayout = nullptr;
    QVBoxLayout* switchLayout = nullptr;
    QVector<QFrame*> rowDividers;
    QVector<SwitchRowWidgets> switchRows;
};

class ScreenRecordingSettingsBody final : public QWidget {
  public:
    explicit ScreenRecordingSettingsBody(AdModal& modal)
        : m_modal(modal), m_registry(recordingRegistry()), m_backend(m_shortcuts),
          m_session(m_registry, m_backend) {
        qInfo() << "ScreenRecordingSettingsBody: body init start, fields=" << m_registry.fields().size();

        auto* rootLayout = new QVBoxLayout(this);
        rootLayout->setContentsMargins(0, 0, 0, 0);
        rootLayout->setSpacing(12);

        // Scrollable card area
        m_scrollArea = new QScrollArea(this);
        m_scrollArea->setWidgetResizable(true);
        m_scrollArea->setFrameShape(QFrame::NoFrame);
        m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_scrollArea->setMaximumHeight(520);

        m_form = new AdForm(m_scrollArea);
        m_form->setObjectName(QStringLiteral("screenRecordingSettingsForm"));
        fields::configureForm(m_form);
        m_form->setAutoFillBackground(false);
        m_form->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);

        QHash<QString, settings::SettingsFormField*> fieldById;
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
                fieldById.insert(descriptor.id, field);
            }
        }

        // Remove items from AdForm's default layout so we can place them inside grouped cards
        auto* formLayout = qobject_cast<QVBoxLayout*>(m_form->layout());
        if (formLayout != nullptr) {
            for (auto* field : m_fields) {
                auto* controller = field->controller();
                auto* item = controller != nullptr ? controller->item() : nullptr;
                if (item != nullptr) {
                    formLayout->removeWidget(item);
                }
            }
        }

        auto* cardsLayout = formLayout != nullptr ? formLayout : new QVBoxLayout(m_form);
        cardsLayout->setContentsMargins(0, 4, 4, 4);
        cardsLayout->setSpacing(12);

        const auto createSectionCard = [this](const QString& objName, bool hasGrid) {
            SectionCard sc;
            sc.card = new QFrame(m_form);
            sc.card->setObjectName(objName);
            auto* cardLayout = new QVBoxLayout(sc.card);
            cardLayout->setContentsMargins(0, 0, 0, 0);
            cardLayout->setSpacing(0);

            auto* headWidget = new QWidget(sc.card);
            auto* headLayout = new QHBoxLayout(headWidget);
            headLayout->setContentsMargins(14, 9, 14, 9);
            headLayout->setSpacing(8);
            sc.titleLabel = new QLabel(headWidget);
            sc.tagLabel = new QLabel(headWidget);
            headLayout->addWidget(sc.titleLabel);
            headLayout->addStretch(1);
            headLayout->addWidget(sc.tagLabel);
            cardLayout->addWidget(headWidget);

            sc.headDivider = new QFrame(sc.card);
            sc.headDivider->setFrameShape(QFrame::HLine);
            sc.headDivider->setFixedHeight(1);
            cardLayout->addWidget(sc.headDivider);

            if (hasGrid) {
                auto* gridWrap = new QWidget(sc.card);
                sc.gridLayout = new QGridLayout(gridWrap);
                fields::configureTwoColumnGrid(sc.gridLayout);
                sc.gridLayout->setContentsMargins(14, 12, 14, 12);
                sc.gridLayout->setHorizontalSpacing(14);
                sc.gridLayout->setVerticalSpacing(12);
                cardLayout->addWidget(gridWrap);

                sc.switchDivider = new QFrame(sc.card);
                sc.switchDivider->setFrameShape(QFrame::HLine);
                sc.switchDivider->setFixedHeight(1);
                sc.switchDivider->hide();
                cardLayout->addWidget(sc.switchDivider);
            }

            auto* switchWrap = new QWidget(sc.card);
            sc.switchLayout = new QVBoxLayout(switchWrap);
            sc.switchLayout->setContentsMargins(14, 0, 14, 0);
            sc.switchLayout->setSpacing(0);
            cardLayout->addWidget(switchWrap);
            return sc;
        };

        m_hiddenItemsHost = new QWidget(m_form);
        m_hiddenItemsHost->setObjectName(QStringLiteral("screenRecordingHiddenItemsHost"));
        m_hiddenItemsHost->setFixedSize(0, 0);
        m_hiddenItemsHost->hide();

        m_videoCard = createSectionCard(QStringLiteral("recordingVideoCard"), true);
        m_animatedCard = createSectionCard(QStringLiteral("recordingAnimatedCard"), false);
        m_behaviorCard = createSectionCard(QStringLiteral("recordingBehaviorCard"), false);

        QSet<QString> placedIds;
        const auto addFieldToGrid = [&](SectionCard& sc, const QString& id, int& idx) {
            auto* field = fieldById.value(id, nullptr);
            if (field == nullptr || field->controller() == nullptr ||
                field->controller()->item() == nullptr) {
                return;
            }
            field->controller()->item()->setBottomMargin(0);
            sc.gridLayout->addWidget(field->controller()->item(), idx / 2, idx % 2, Qt::AlignTop);
            ++idx;
            placedIds.insert(id);
        };
        const auto addFieldToSwitches = [&](SectionCard& sc, const QString& id) {
            auto* field = fieldById.value(id, nullptr);
            if (field == nullptr || field->controller() == nullptr ||
                field->controller()->item() == nullptr) {
                return;
            }
            auto* item = field->controller()->item();
            item->setBottomMargin(0);
            QWidget* switchWidget = field->editor();
            if (switchWidget == nullptr) {
                switchWidget = item;
            } else {
                // Parent the AdFormItem under a hidden 0x0 host so SettingsFormField::sync()
                // calling item->setVisible(true) never shows or stacks it at (0, 0).
                item->setParent(m_hiddenItemsHost);
            }
            if (sc.switchDivider != nullptr) {
                sc.switchDivider->show();
            }
            if (sc.switchLayout->count() > 0) {
                auto* sep = new QFrame(sc.card);
                sep->setFrameShape(QFrame::HLine);
                sep->setFixedHeight(1);
                sc.switchLayout->addWidget(sep);
                sc.rowDividers.append(sep);
            }
            auto* rowWrap = new QWidget(sc.card);
            auto* rowLayout = new QHBoxLayout(rowWrap);
            rowLayout->setContentsMargins(0, 10, 0, 10);
            rowLayout->setSpacing(12);

            auto* infoCol = new QVBoxLayout;
            infoCol->setContentsMargins(0, 0, 0, 0);
            infoCol->setSpacing(3);
            auto* titleLabel = new QLabel(rowWrap);
            titleLabel->setWordWrap(true);
            auto* descLabel = new QLabel(rowWrap);
            descLabel->setWordWrap(true);
            infoCol->addWidget(titleLabel);
            infoCol->addWidget(descLabel);

            if (switchWidget != field->editor()) {
                rowLayout->addLayout(infoCol, 1);
                rowLayout->addWidget(switchWidget, 0, Qt::AlignRight | Qt::AlignVCenter);
            } else {
                if (field->descriptor().kind != settings::SettingsFieldKind::Switch) {
                    switchWidget->setMinimumWidth(180);
                    switchWidget->setMaximumWidth(220);
                }
                rowLayout->addLayout(infoCol, 1);
                rowLayout->addWidget(switchWidget, 0, Qt::AlignRight | Qt::AlignVCenter);
            }
            sc.switchLayout->addWidget(rowWrap);
            sc.switchRows.append({field, titleLabel, descLabel});
            placedIds.insert(id);
        };

        // Card 1: Video & audio
        int videoGridIdx = 0;
        for (const auto& id : {QStringLiteral("screen-recording.clarity"),
                               QStringLiteral("screen-recording.frame-rate"),
                               QStringLiteral("screen-recording.video-quality"),
                               QStringLiteral("screen-recording.encoder"),
                               QStringLiteral("screen-recording.encoding-preset"),
                               QStringLiteral("screen-recording.api-mode")}) {
            addFieldToGrid(m_videoCard, id, videoGridIdx);
        }
        addFieldToSwitches(m_videoCard, QStringLiteral("screen-recording.separate-audio-tracks"));

        // Card 2: Animated image (each item on its own horizontal row: label + control on same line)
        addFieldToSwitches(m_animatedCard, QStringLiteral("screen-recording.animated-image-codec"));
        addFieldToSwitches(m_animatedCard,
                           QStringLiteral("screen-recording.animated-image-frame-rate"));
        addFieldToSwitches(m_animatedCard, QStringLiteral("screen-recording.loop-animated-images"));

        // Card 3: Behavior & interaction
        for (const auto& id :
             {QStringLiteral("screen-recording.auto-hide-toolbar"),
              QStringLiteral("screen-recording.auto-exit-after-recording-ends"),
              QStringLiteral("screen-recording.capture-toolbar"),
              QStringLiteral("screen-recording.notify-after-export-completes"),
              QStringLiteral("screen-recording.show-status-prompts"),
              QStringLiteral("screen-recording.delete-files-on-recording-close")}) {
            addFieldToSwitches(m_behaviorCard, id);
        }
        // Fallback: ensure no descriptor is ever dropped even if IDs evolve
        for (auto* field : m_fields) {
            const QString id = field->descriptor().id;
            if (!placedIds.contains(id)) {
                addFieldToSwitches(m_behaviorCard, id);
            }
        }

        cardsLayout->addWidget(m_videoCard.card);
        cardsLayout->addWidget(m_animatedCard.card);
        cardsLayout->addWidget(m_behaviorCard.card);
        cardsLayout->setSizeConstraint(QLayout::SetMinimumSize);

        m_scrollArea->setWidget(m_form);
        m_scrollArea->setMinimumHeight(240);
        m_scrollArea->setMaximumHeight(QWIDGETSIZE_MAX);
        rootLayout->addWidget(m_scrollArea, 1);

        // Custom footer matching preview: hint on left, Reset + Done on right
        auto* footer = new QWidget;
        footer->setObjectName(QStringLiteral("screenRecordingSettingsFooter"));
        auto* footerLayout = new QHBoxLayout(footer);
        footerLayout->setContentsMargins(0, 6, 0, 0);
        footerLayout->setSpacing(8);
        m_footerHint = new QLabel(footer);
        m_resetButton = new AdButton(footer);
        m_resetButton->setObjectName(QStringLiteral("screenRecordingSettingsReset"));
        m_resetButton->setButtonStyle(AdButton::ButtonStyle::Outline);
        m_doneButton = new AdButton(footer);
        m_doneButton->setObjectName(QStringLiteral("screenRecordingSettingsDone"));
        m_doneButton->setButtonStyle(AdButton::ButtonStyle::Solid);
        m_doneButton->setAccentRole(AdButton::AccentRole::Primary);
        footerLayout->addWidget(m_footerHint);
        footerLayout->addStretch(1);
        footerLayout->addWidget(m_resetButton);
        footerLayout->addWidget(m_doneButton);
        m_modal.setFooterWidget(footer);

        connect(m_resetButton, &AdButton::clicked, this, [this]() {
            if (!m_registry.pages().isEmpty()) {
                for (const auto& section : m_registry.pages().first().sections) {
                    if (section.reset != settings::SettingsSectionReset::None) {
                        m_session.reset(section.reset);
                    }
                }
            }
            for (auto* field : m_fields) {
                field->sync();
            }
        });
        connect(m_doneButton, &AdButton::clicked, &m_modal, &AdModal::accept);

        connect(&styles::ThemeManager::instance(), &styles::ThemeManager::themeChanged, this,
                [this](const styles::ThemeColorScheme& scheme) { applyTheme(scheme); });
        applyTheme(styles::ThemeManager::instance().themeColorScheme());

        retranslate();
        m_form->setInitialValues(m_form->values());
        m_form->resetFields();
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
    void applyTheme(const styles::ThemeColorScheme& scheme) {
        const QString pageBg = scheme.map.colorBgLayout.name();
        const QString cardBg = scheme.map.colorBgContainer.name();
        const QString border = scheme.map.colorBorderSecondary.name();
        const QString textPrimary = scheme.map.colorText.name();
        const QString textSecondary = scheme.map.colorTextSecondary.name();
        const QString dividerStyle = QStringLiteral("background-color: %1; border: none;").arg(border);

        AdModal::SemanticStyles modalStyles;
        modalStyles.header.backgroundColor = scheme.map.colorBgLayout;
        modalStyles.container.backgroundColor = scheme.map.colorBgLayout;
        modalStyles.body.backgroundColor = scheme.map.colorBgLayout;
        modalStyles.footer.backgroundColor = scheme.map.colorBgLayout;
        modalStyles.title.textColor = scheme.map.colorText;
        m_modal.setSemanticStyles(modalStyles);
        m_modal.setWindowIcon(QIcon(renderModalLogo(QSize(24, 24), this)));

        m_footerHint->setStyleSheet(
            QStringLiteral("font-size: 11.5px; color: %1;").arg(textSecondary));

        m_scrollArea->setStyleSheet(
            QStringLiteral("QScrollArea { background: %1; border: none; }"
                           "QScrollArea > QWidget > QWidget { background: %1; }"
                           "QScrollBar:vertical { width: 6px; background: transparent; }"
                           "QScrollBar::handle:vertical { background: %2; border-radius: 3px; min-height: 24px; }"
                           "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; }")
                .arg(pageBg, border));

        for (auto* sc : {&m_videoCard, &m_animatedCard, &m_behaviorCard}) {
            if (sc->card == nullptr) {
                continue;
            }
            sc->card->setStyleSheet(
                QStringLiteral("QFrame#%1 { background-color: %2; border: 1px solid %3; border-radius: 10px; }")
                    .arg(sc->card->objectName(), cardBg, border));
            sc->titleLabel->setStyleSheet(
                QStringLiteral("font-size: 12.5px; font-weight: 600; color: %1;").arg(textPrimary));
            sc->tagLabel->setStyleSheet(
                QStringLiteral("font-size: 11px; color: %1;").arg(textSecondary));
            sc->headDivider->setStyleSheet(dividerStyle);
            if (sc->switchDivider != nullptr) {
                sc->switchDivider->setStyleSheet(dividerStyle);
            }
            for (auto* sep : sc->rowDividers) {
                sep->setStyleSheet(dividerStyle);
            }
            for (const auto& row : sc->switchRows) {
                row.titleLabel->setStyleSheet(
                    QStringLiteral("font-size: 12.5px; font-weight: 500; color: %1;")
                        .arg(textPrimary));
                row.descLabel->setStyleSheet(
                    QStringLiteral("font-size: 11px; color: %1;").arg(textSecondary));
            }
        }
    }

    void retranslate() {
        m_modal.setWindowTitle(QCoreApplication::translate("ScreenRecordingSettingsDialog",
                                                           "Screen recording settings"));

        m_videoCard.titleLabel->setText(
            QCoreApplication::translate("ScreenRecordingSettingsDialog", "Video & audio"));
        m_videoCard.tagLabel->setText(
            QCoreApplication::translate("ScreenRecordingSettingsDialog", "MP4 / Encoder"));

        m_animatedCard.titleLabel->setText(
            QCoreApplication::translate("ScreenRecordingSettingsDialog", "Animated image"));
        m_animatedCard.tagLabel->setText(QStringLiteral("GIF / APNG / WebP"));

        m_behaviorCard.titleLabel->setText(
            QCoreApplication::translate("ScreenRecordingSettingsDialog", "Recording & behavior"));
        m_behaviorCard.tagLabel->setText(
            QCoreApplication::translate("ScreenRecordingSettingsDialog", "Toolbar & post-export"));

        m_footerHint->setText(QCoreApplication::translate("ScreenRecordingSettingsDialog",
                                                          "Changes take effect immediately"));
        m_resetButton->setText(
            QCoreApplication::translate("ScreenRecordingSettingsDialog", "Reset defaults"));
        m_doneButton->setText(QCoreApplication::translate("ScreenRecordingSettingsDialog", "Done"));

        for (auto* field : m_fields) {
            field->retranslateUi();
        }
        for (auto* sc : {&m_videoCard, &m_animatedCard, &m_behaviorCard}) {
            for (const auto& row : sc->switchRows) {
                if (row.field->descriptor().definition != nullptr) {
                    row.titleLabel->setText(
                        row.field->descriptor().definition->title.translated());
                    const QString desc =
                        row.field->descriptor().definition->description.translated();
                    row.descLabel->setText(desc);
                    row.descLabel->setVisible(!desc.isEmpty());
                }
            }
        }
    }

    AdModal& m_modal;
    settings::SettingsRegistry m_registry;
    GlobalShortcutManager m_shortcuts;
    settings::BuiltInSettingsBackend m_backend;
    settings::SettingsRuntimeSession m_session;
    QScrollArea* m_scrollArea = nullptr;
    AdForm* m_form = nullptr;
    QWidget* m_hiddenItemsHost = nullptr;
    QLabel* m_footerHint = nullptr;
    AdButton* m_resetButton = nullptr;
    AdButton* m_doneButton = nullptr;
    SectionCard m_videoCard;
    SectionCard m_animatedCard;
    SectionCard m_behaviorCard;
    QVector<settings::SettingsFormField*> m_fields;
};
} // namespace

adqt::widgets::AdModal* createScreenRecordingSettingsDialog(QWidget* owner, QObject* parent) {
    using namespace adqt::widgets;
    qInfo() << "createScreenRecordingSettingsDialog: creating modal, owner=" << owner;
    auto* modal = snow_shot::presentation::createScreenRecordingModal(parent, owner);
    modal->setObjectName(QStringLiteral("screenRecordingSettingsModal"));
    modal->setWindowResizable(true);
    modal->setWindowPreferredSize(QSize(680, 720));
    modal->setWindowMinimumSize(QSize(560, 480));
    modal->setPreferredWidth(680);
    modal->setStandardButtons(AdModal::StandardButton::NoButton);
    qInfo() << "createScreenRecordingSettingsDialog: constructing body";
    modal->setContentWidget(new ScreenRecordingSettingsBody(*modal));
    QObject::connect(modal, &AdModal::finished, modal, &QObject::deleteLater);
    qInfo() << "createScreenRecordingSettingsDialog: ready";
    return modal;
}
} // namespace snow_shot::presentation

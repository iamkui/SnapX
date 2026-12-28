#include "snapx/presentation/components/aboutpagewidget.h"

#include "snapx/app/edition.h"
#include "snapx/presentation/components/icons/icons.h"
#include "snapx/presentation/components/pagecontainerwidget.h"
#include "snapx/presentation/styles/mainwindowcomponenttoken.h"
#include "snapx/presentation/styles/thememanager.h"

#include "antd_icons.h"
#include "icon_renderer.h"
#include "theme/theme.h"
#include "widgets/button.h"
#include "widgets/divider.h"
#include "widgets/scroll_area.h"

#include <QAbstractButton>
#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QProcess>
#include <QProgressBar>
#include <QSaveFile>
#include <QStackedLayout>
#include <QStandardPaths>
#include <QTimer>
#include <QVBoxLayout>
#include <QVersionNumber>

#include <algorithm>
#include <utility>

namespace {
namespace styles = snow_shot::presentation::styles;
namespace custom = snow_shot::presentation::icons::custom;
namespace outlined = adqt::icons::antd::outlined;
using adqt::widgets::AdButton;
using adqt::widgets::AdDivider;

QLabel* makeLabel(const QString& objectName, QWidget* parent) {
    auto* label = new QLabel(parent);
    label->setObjectName(objectName);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    label->setMinimumWidth(0);
    label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    return label;
}

void styleLabel(QLabel* label, int pixelSize, QFont::Weight weight, const QColor& color) {
    if (label == nullptr) {
        return;
    }
    QFont font = label->font();
    font.setPixelSize(pixelSize);
    font.setWeight(weight);
    label->setFont(font);
    label->setForegroundRole(QPalette::WindowText);
    QPalette palette = label->palette();
    palette.setColor(QPalette::WindowText, color);
    label->setPalette(palette);
}

QPixmap renderIcon(const adqt::icons::IconRef& icon, const QSize& size, const QWidget* widget,
                   const QColor& color = {}) {
    adqt::icons::IconRenderRequest request;
    request.logicalSize = size;
    request.devicePixelRatio = widget->devicePixelRatioF();
    const auto colored =
        color.isValid() ? icon.withColors(adqt::icons::IconColors::primary(color)) : icon;
    return adqt::icons::renderIconPixmap(colored, request);
}

class AboutCardFrame final : public QFrame {
  public:
    explicit AboutCardFrame(QWidget* parent = nullptr) : QFrame(parent) {
        setFrameShape(QFrame::NoFrame);
        setAutoFillBackground(false);
    }

    void setTheme(const styles::ThemeColorScheme& scheme) {
        m_bg = scheme.map.colorBgContainer;
        m_border = scheme.map.colorBorderSecondary;
        m_radius = 12;
        update();
    }

  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        QPainterPath path;
        path.addRoundedRect(r, m_radius, m_radius);
        painter.fillPath(path, m_bg);
        painter.setPen(QPen(m_border, 1.0));
        painter.drawPath(path);
    }

  private:
    QColor m_bg = QColor(0xFF, 0xFF, 0xFF);
    QColor m_border = QColor(0xE4, 0xE4, 0xE7);
    int m_radius = 12;
};

class AboutLinkRow final : public QWidget {
  public:
    AboutLinkRow(const QString& objectName, const adqt::icons::IconRef& icon, QWidget* parent)
        : QWidget(parent), m_iconRef(icon) {
        setObjectName(objectName);
        setCursor(Qt::PointingHandCursor);

        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(16, 13, 16, 13);
        layout->setSpacing(12);

        m_iconBox = new QLabel(this);
        m_iconBox->setFixedSize(32, 32);
        m_iconBox->setAlignment(Qt::AlignCenter);
        layout->addWidget(m_iconBox, 0, Qt::AlignVCenter);

        auto* textCol = new QVBoxLayout;
        textCol->setContentsMargins(0, 0, 0, 0);
        textCol->setSpacing(2);
        m_title = makeLabel(objectName + QStringLiteral("Title"), this);
        m_subtitle = makeLabel(objectName + QStringLiteral("Subtitle"), this);
        textCol->addWidget(m_title);
        textCol->addWidget(m_subtitle);
        layout->addLayout(textCol, 1);

        m_actionBtn = new AdButton(this);
        m_actionBtn->setButtonStyle(AdButton::ButtonStyle::Outline);
        m_actionBtn->setSizeClass(AdButton::SizeClass::Small);
        m_actionBtn->setIconRef(outlined::Export());
        m_actionBtn->setIconPosition(AdButton::IconPosition::Trailing);
        m_actionBtn->setFocusPolicy(Qt::StrongFocus);
        layout->addWidget(m_actionBtn, 0, Qt::AlignVCenter);
    }

    void setCopy(const QString& title, const QString& subtitle, const QString& buttonText) {
        m_title->setText(title);
        m_subtitle->setText(subtitle);
        m_actionBtn->setText(buttonText);
    }

    void setTheme(const styles::ThemeColorScheme& scheme) {
        const auto& c = scheme.map;
        const bool dark = scheme.appearance == styles::ThemeAppearance::Dark;
        const QColor iconBg = dark ? QColor(255, 255, 255, 16) : QColor(0, 0, 0, 10);
        m_iconBox->setStyleSheet(
            QStringLiteral("background:%1; border-radius:8px;").arg(iconBg.name(QColor::HexArgb)));
        m_iconBox->setPixmap(renderIcon(m_iconRef, QSize(16, 16), this, c.colorTextSecondary));
        styleLabel(m_title, 14, QFont::Medium, c.colorText);
        styleLabel(m_subtitle, 12, QFont::Normal, c.colorTextTertiary);
    }

    AdButton* button() const { return m_actionBtn; }

  private:
    adqt::icons::IconRef m_iconRef;
    QLabel* m_iconBox = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_subtitle = nullptr;
    AdButton* m_actionBtn = nullptr;
};

enum class UiLang {
    ZhCN,
    ZhTW,
    En,
};

UiLang detectUiLang(const QString& translatedCheckText) {
    if (translatedCheckText == QStringLiteral("检查更新")) {
        return UiLang::ZhCN;
    }
    if (translatedCheckText == QStringLiteral("檢查更新")) {
        return UiLang::ZhTW;
    }
    return UiLang::En;
}

QUrl projectUrl(const QString& suffix = {}) {
    QString base = QStringLiteral(SNAPX_PROJECT_URL);
    if (base.endsWith(QLatin1Char('/'))) {
        base.chop(1);
    }
    return QUrl(base + suffix);
}

} // namespace

struct AboutPageWidget::Ui {
    enum class BuiltInUpdateState {
        Idle,
        Checking,
        UpToDate,
        Available,
        Downloading,
        Ready,
        Failed,
    };

    styles::ThemeColorScheme scheme;
    PageContainerWidget* container = nullptr;

    // Header title
    QLabel* pageTitle = nullptr;

    // Card 1: Brand + Version + Updater
    AboutCardFrame* brandCard = nullptr;
    QLabel* logo = nullptr;
    QLabel* productName = nullptr;
    QLabel* subtitle = nullptr;
    QLabel* versionBadge = nullptr;
    AdButton* copyButton = nullptr;
    QTimer* copyFeedbackTimer = nullptr;

    AdDivider* updateDivider = nullptr;
    QProgressBar* updateProgress = nullptr;
    QWidget* updateProgressWrap = nullptr;
    QStackedLayout* updateRail = nullptr;
    QLabel* updateIcon = nullptr;
    QLabel* updateStatus = nullptr;
    AdButton* updateCheck = nullptr;
    AdButton* updateAction = nullptr;
    AdButton* updateCancel = nullptr;
    QWidget* updateActionRow = nullptr;
    QWidget* updateActionBlank = nullptr;
    QStackedLayout* updateActions = nullptr;

    // Card 2: GitHub & Links
    AboutCardFrame* linksCard = nullptr;
    AboutLinkRow* repoRow = nullptr;
    AdDivider* linksDivider1 = nullptr;
    AboutLinkRow* releasesRow = nullptr;
    AdDivider* linksDivider2 = nullptr;
    AboutLinkRow* issuesRow = nullptr;

    // Card 3: Acknowledgments & License
    AboutCardFrame* ackCard = nullptr;
    QLabel* ackTitle = nullptr;
    QLabel* ackBody = nullptr;
    AdDivider* ackDivider = nullptr;
    QLabel* licenseTitle = nullptr;
    QLabel* licenseBody = nullptr;

    QLabel* linkError = nullptr;

    // Updater state
    QNetworkAccessManager* network = nullptr;
    QPointer<QNetworkReply> activeReply;
    BuiltInUpdateState updateState = BuiltInUpdateState::Idle;
    QString remoteVersion;
    QUrl releasePageUrl;
    QUrl installerDownloadUrl;
    QString downloadedInstallerPath;
    QString updateError;
    qint64 downloadReceived = 0;
    qint64 downloadTotal = 0;
    QSaveFile* downloadFile = nullptr;
};

AboutPageWidget::AboutPageWidget(QWidget* parent, UrlOpener urlOpener,
                                 snow_shot::update::UpdateService* updates)
    : QWidget(parent), m_version(QCoreApplication::applicationVersion()),
      m_urlOpener(urlOpener ? std::move(urlOpener) : QDesktopServices::openUrl),
      m_ui(std::make_unique<Ui>()) {
    Q_UNUSED(updates);
    setObjectName(QStringLiteral("aboutPage"));
    const auto& themeManager = styles::ThemeManager::instance();
    m_ui->scheme = themeManager.themeColorScheme();

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    m_ui->container = new PageContainerWidget(m_ui->scheme.metricAlias, this);
    root->addWidget(m_ui->container);

    auto* content = m_ui->container->contentWidget();
    auto* layout = m_ui->container->contentLayout();
    layout->setContentsMargins(24, 16, 24, 24);
    layout->setSpacing(14);

    // Page title
    m_ui->pageTitle = makeLabel(QStringLiteral("aboutPageTitle"), content);
    layout->addWidget(m_ui->pageTitle);

    // Card 1: Brand + Version + Built-in Updater
    m_ui->brandCard = new AboutCardFrame(content);
    auto* brandLayout = new QVBoxLayout(m_ui->brandCard);
    brandLayout->setContentsMargins(20, 18, 20, 16);
    brandLayout->setSpacing(14);

    auto* topRow = new QHBoxLayout;
    topRow->setSpacing(14);
    m_ui->logo = new QLabel(m_ui->brandCard);
    m_ui->logo->setObjectName(QStringLiteral("aboutLogo"));
    m_ui->logo->setFixedSize(44, 44);
    topRow->addWidget(m_ui->logo, 0, Qt::AlignVCenter);

    auto* identityCol = new QVBoxLayout;
    identityCol->setContentsMargins(0, 0, 0, 0);
    identityCol->setSpacing(3);
    auto* nameLine = new QHBoxLayout;
    nameLine->setContentsMargins(0, 0, 0, 0);
    nameLine->setSpacing(8);
    m_ui->productName = makeLabel(QStringLiteral("aboutProductName"), m_ui->brandCard);
    m_ui->productName->setWordWrap(false);
    m_ui->productName->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
    nameLine->addWidget(m_ui->productName, 0, Qt::AlignVCenter);

    m_ui->versionBadge = makeLabel(QStringLiteral("aboutVersionValue"), m_ui->brandCard);
    m_ui->versionBadge->setWordWrap(false);
    m_ui->versionBadge->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    m_ui->versionBadge->setTextInteractionFlags(Qt::TextSelectableByMouse);
    nameLine->addWidget(m_ui->versionBadge, 0, Qt::AlignVCenter);
    nameLine->addStretch(1);

    m_ui->subtitle = makeLabel(QStringLiteral("aboutSubtitle"), m_ui->brandCard);
    identityCol->addLayout(nameLine);
    identityCol->addWidget(m_ui->subtitle);
    topRow->addLayout(identityCol, 1);

    m_ui->copyButton = new AdButton(m_ui->brandCard);
    m_ui->copyButton->setObjectName(QStringLiteral("aboutCopyVersion"));
    m_ui->copyButton->setButtonStyle(AdButton::ButtonStyle::Outline);
    m_ui->copyButton->setSizeClass(AdButton::SizeClass::Small);
    m_ui->copyButton->setFocusPolicy(Qt::StrongFocus);
    topRow->addWidget(m_ui->copyButton, 0, Qt::AlignVCenter);
    brandLayout->addLayout(topRow);

    // Update rail (divider or download progress bar)
    m_ui->updateDivider = new AdDivider(m_ui->brandCard);
    m_ui->updateDivider->setDividerSize(AdDivider::Size::Small);
    m_ui->updateProgress = new QProgressBar(m_ui->brandCard);
    m_ui->updateProgress->setObjectName(QStringLiteral("aboutUpdateProgress"));
    m_ui->updateProgress->setRange(0, 1000);
    m_ui->updateProgress->setFixedHeight(4);
    m_ui->updateProgress->setTextVisible(false);
    m_ui->updateProgressWrap = new QWidget(m_ui->brandCard);
    auto* progressLayout = new QHBoxLayout(m_ui->updateProgressWrap);
    progressLayout->setContentsMargins(0, 4, 0, 4);
    progressLayout->addWidget(m_ui->updateProgress, 1);
    m_ui->updateRail = new QStackedLayout;
    m_ui->updateRail->addWidget(m_ui->updateDivider);
    m_ui->updateRail->addWidget(m_ui->updateProgressWrap);
    brandLayout->addLayout(m_ui->updateRail);

    // Update status + actions row
    auto* updateRow = new QHBoxLayout;
    updateRow->setSpacing(10);
    m_ui->updateIcon = new QLabel(m_ui->brandCard);
    m_ui->updateIcon->setFixedSize(16, 16);
    updateRow->addWidget(m_ui->updateIcon, 0, Qt::AlignVCenter);
    m_ui->updateStatus = makeLabel(QStringLiteral("aboutUpdateStatus"), m_ui->brandCard);
    updateRow->addWidget(m_ui->updateStatus, 1);

    m_ui->updateActions = new QStackedLayout;
    m_ui->updateActionRow = new QWidget(m_ui->brandCard);
    auto* actionRowLayout = new QHBoxLayout(m_ui->updateActionRow);
    actionRowLayout->setContentsMargins(0, 0, 0, 0);
    actionRowLayout->setSpacing(8);
    m_ui->updateCheck = new AdButton(m_ui->updateActionRow);
    m_ui->updateCheck->setObjectName(QStringLiteral("aboutUpdateCheck"));
    m_ui->updateCheck->setButtonStyle(AdButton::ButtonStyle::Link);
    m_ui->updateAction = new AdButton(m_ui->updateActionRow);
    m_ui->updateAction->setObjectName(QStringLiteral("aboutUpdateAction"));
    actionRowLayout->addWidget(m_ui->updateCheck);
    actionRowLayout->addWidget(m_ui->updateAction);
    m_ui->updateCancel = new AdButton(m_ui->brandCard);
    m_ui->updateCancel->setObjectName(QStringLiteral("aboutUpdateCancel"));
    m_ui->updateCancel->setButtonStyle(AdButton::ButtonStyle::Outline);
    m_ui->updateActionBlank = new QWidget(m_ui->brandCard);
    m_ui->updateActions->addWidget(m_ui->updateActionRow);
    m_ui->updateActions->addWidget(m_ui->updateCancel);
    m_ui->updateActions->addWidget(m_ui->updateActionBlank);
    for (auto* btn : {m_ui->updateCheck, m_ui->updateAction, m_ui->updateCancel}) {
        btn->setSizeClass(AdButton::SizeClass::Small);
        btn->setFocusPolicy(Qt::StrongFocus);
    }
    updateRow->addLayout(m_ui->updateActions);
    brandLayout->addLayout(updateRow);
    layout->addWidget(m_ui->brandCard);

    // Card 2: Project & Links
    m_ui->linksCard = new AboutCardFrame(content);
    auto* linksLayout = new QVBoxLayout(m_ui->linksCard);
    linksLayout->setContentsMargins(0, 4, 0, 4);
    linksLayout->setSpacing(0);
    m_ui->repoRow = new AboutLinkRow(QStringLiteral("aboutSourceCode"), outlined::Github(),
                                     m_ui->linksCard);
    m_ui->linksDivider1 = new AdDivider(m_ui->linksCard);
    m_ui->linksDivider1->setDividerSize(AdDivider::Size::Small);
    m_ui->releasesRow = new AboutLinkRow(QStringLiteral("aboutReleaseNotes"),
                                         outlined::Tag(), m_ui->linksCard);
    m_ui->linksDivider2 = new AdDivider(m_ui->linksCard);
    m_ui->linksDivider2->setDividerSize(AdDivider::Size::Small);
    m_ui->issuesRow = new AboutLinkRow(QStringLiteral("aboutFeedback"), outlined::Bug(),
                                       m_ui->linksCard);
    linksLayout->addWidget(m_ui->repoRow);
    linksLayout->addWidget(m_ui->linksDivider1);
    linksLayout->addWidget(m_ui->releasesRow);
    linksLayout->addWidget(m_ui->linksDivider2);
    linksLayout->addWidget(m_ui->issuesRow);
    layout->addWidget(m_ui->linksCard);

    // Card 3: Acknowledgments (Snow Shot) & License
    m_ui->ackCard = new AboutCardFrame(content);
    auto* ackLayout = new QVBoxLayout(m_ui->ackCard);
    ackLayout->setContentsMargins(20, 16, 20, 16);
    ackLayout->setSpacing(10);
    m_ui->ackTitle = makeLabel(QStringLiteral("aboutAckTitle"), m_ui->ackCard);
    m_ui->ackBody = makeLabel(QStringLiteral("aboutAckBody"), m_ui->ackCard);
    m_ui->ackBody->setTextFormat(Qt::RichText);
    m_ui->ackBody->setOpenExternalLinks(true);
    m_ui->ackDivider = new AdDivider(m_ui->ackCard);
    m_ui->ackDivider->setDividerSize(AdDivider::Size::Small);
    m_ui->licenseTitle = makeLabel(QStringLiteral("aboutLicenseTitle"), m_ui->ackCard);
    m_ui->licenseBody = makeLabel(QStringLiteral("aboutLicenseBody"), m_ui->ackCard);
    ackLayout->addWidget(m_ui->ackTitle);
    ackLayout->addWidget(m_ui->ackBody);
    ackLayout->addWidget(m_ui->ackDivider);
    ackLayout->addWidget(m_ui->licenseTitle);
    ackLayout->addWidget(m_ui->licenseBody);
    layout->addWidget(m_ui->ackCard);

    m_ui->linkError = makeLabel(QStringLiteral("aboutLinkError"), content);
    m_ui->linkError->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_ui->linkError->hide();
    layout->addWidget(m_ui->linkError);
    layout->addStretch(1);

    // Copy version feedback
    m_ui->copyFeedbackTimer = new QTimer(this);
    m_ui->copyFeedbackTimer->setSingleShot(true);
    m_ui->copyFeedbackTimer->setInterval(2000);
    connect(m_ui->copyButton, &AdButton::clicked, this, [this]() {
        if (!m_version.trimmed().isEmpty()) {
            QApplication::clipboard()->setText(m_version);
            m_ui->copyFeedbackTimer->start();
            retranslateUi();
        }
    });
    connect(m_ui->copyFeedbackTimer, &QTimer::timeout, this, &AboutPageWidget::retranslateUi);

    // Link row actions
    connect(m_ui->repoRow->button(), &AdButton::clicked, this,
            [this]() { openProjectLink(projectUrl()); });
    connect(m_ui->releasesRow->button(), &AdButton::clicked, this,
            [this]() { openProjectLink(projectUrl(QStringLiteral("/releases"))); });
    connect(m_ui->issuesRow->button(), &AdButton::clicked, this,
            [this]() { openProjectLink(projectUrl(QStringLiteral("/issues"))); });

    // Built-in GitHub Releases version check & online upgrader
    m_ui->network = new QNetworkAccessManager(this);
    const auto startVersionCheck = [this]() {
        if (m_ui->activeReply != nullptr) {
            m_ui->activeReply->abort();
            m_ui->activeReply = nullptr;
        }
        m_ui->updateState = Ui::BuiltInUpdateState::Checking;
        m_ui->updateError.clear();
        refreshUpdateStatus();

        QString repoPath = projectUrl().path().trimmed();
        while (repoPath.startsWith(QLatin1Char('/'))) {
            repoPath.remove(0, 1);
        }
        while (repoPath.endsWith(QLatin1Char('/'))) {
            repoPath.chop(1);
        }
        if (repoPath.endsWith(QStringLiteral(".git"), Qt::CaseInsensitive)) {
            repoPath.chop(4);
        }
        if (repoPath.isEmpty() || !repoPath.contains(QLatin1Char('/'))) {
            m_ui->updateState = Ui::BuiltInUpdateState::Failed;
            m_ui->updateError = QStringLiteral("Invalid GitHub repository URL");
            refreshUpdateStatus();
            return;
        }

        const auto applyResolvedTag = [this](QString rawTag, const QUrl& pageUrl,
                                             const QUrl& downloadUrl) {
            rawTag = rawTag.trimmed();
            if (rawTag.startsWith(QLatin1Char('v'), Qt::CaseInsensitive)) {
                rawTag.remove(0, 1);
            }
            const auto parseBaseVersion = [](const QString& ver, bool* isPrerelease) {
                const qsizetype dash = ver.indexOf(QLatin1Char('-'));
                if (isPrerelease != nullptr) {
                    *isPrerelease = dash >= 0;
                }
                return QVersionNumber::fromString(dash >= 0 ? ver.left(dash) : ver);
            };
            bool remotePre = false;
            bool localPre = false;
            const QVersionNumber remoteNum = parseBaseVersion(rawTag, &remotePre);
            const QVersionNumber localNum = parseBaseVersion(m_version, &localPre);
            const int cmp = QVersionNumber::compare(remoteNum, localNum);
            const bool newer = !remoteNum.isNull() &&
                               (cmp > 0 || (cmp == 0 && localPre && !remotePre));
            m_ui->remoteVersion = rawTag;
            m_ui->releasePageUrl = pageUrl;
            m_ui->installerDownloadUrl = downloadUrl;
            m_ui->updateState =
                newer ? Ui::BuiltInUpdateState::Available : Ui::BuiltInUpdateState::UpToDate;
            refreshUpdateStatus();
        };

        const auto checkViaWebRedirect = [this, repoPath, applyResolvedTag]() {
            const QUrl webLatestUrl(
                QStringLiteral("https://github.com/%1/releases/latest").arg(repoPath));
            QNetworkRequest webReq(webLatestUrl);
            webReq.setHeader(QNetworkRequest::UserAgentHeader,
                             QStringLiteral("SnapX/%1").arg(m_version));
            webReq.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                                QNetworkRequest::ManualRedirectPolicy);
            webReq.setTransferTimeout(15000);

            QNetworkReply* webReply = m_ui->network->head(webReq);
            m_ui->activeReply = webReply;
            connect(webReply, &QNetworkReply::finished, this,
                    [this, webReply, repoPath, applyResolvedTag]() {
                webReply->deleteLater();
                if (m_ui->activeReply == webReply) {
                    m_ui->activeReply = nullptr;
                }
                if (webReply->error() == QNetworkReply::OperationCanceledError) {
                    return;
                }
                const int status =
                    webReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                const QString location =
                    webReply->attribute(QNetworkRequest::RedirectionTargetAttribute)
                        .toUrl()
                        .toString()
                        .trimmed();
                const QString resolvedUrlStr = location.isEmpty()
                                                   ? webReply->url().toString()
                                                   : webReply->url().resolved(QUrl(location)).toString();
                const QString tagMarker = QStringLiteral("/releases/tag/");
                const qsizetype tagIdx = resolvedUrlStr.indexOf(tagMarker);
                if (tagIdx >= 0) {
                    QString rawTag = resolvedUrlStr.mid(tagIdx + tagMarker.size());
                    const qsizetype queryIdx = rawTag.indexOf(QLatin1Char('?'));
                    if (queryIdx >= 0) {
                        rawTag.truncate(queryIdx);
                    }
                    const qsizetype hashIdx = rawTag.indexOf(QLatin1Char('#'));
                    if (hashIdx >= 0) {
                        rawTag.truncate(hashIdx);
                    }
                    if (!rawTag.isEmpty()) {
                        const QUrl pageUrl(resolvedUrlStr);
                        const QUrl dlUrl(QStringLiteral(
                                             "https://github.com/%1/releases/download/%2/SnapX-Setup.exe")
                                             .arg(repoPath, rawTag));
                        applyResolvedTag(rawTag, pageUrl, dlUrl);
                        return;
                    }
                }
                if (status == 404 || resolvedUrlStr.endsWith(QStringLiteral("/releases"))) {
                    m_ui->remoteVersion = m_version;
                    m_ui->updateState = Ui::BuiltInUpdateState::UpToDate;
                    refreshUpdateStatus();
                    return;
                }
                m_ui->updateState = Ui::BuiltInUpdateState::Failed;
                m_ui->updateError = status > 0
                                        ? QStringLiteral("HTTP %1").arg(status)
                                        : webReply->errorString();
                refreshUpdateStatus();
            });
        };

        const QUrl apiUrl(
            QStringLiteral("https://api.github.com/repos/%1/releases/latest").arg(repoPath));
        QNetworkRequest request(apiUrl);
        request.setHeader(QNetworkRequest::UserAgentHeader,
                          QStringLiteral("SnapX/%1").arg(m_version));
        request.setRawHeader("Accept", "application/vnd.github+json");
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                             QNetworkRequest::NoLessSafeRedirectPolicy);
        request.setTransferTimeout(15000);

        QNetworkReply* reply = m_ui->network->get(request);
        m_ui->activeReply = reply;
        connect(reply, &QNetworkReply::finished, this,
                [this, reply, applyResolvedTag, checkViaWebRedirect]() {
            reply->deleteLater();
            if (m_ui->activeReply == reply) {
                m_ui->activeReply = nullptr;
            }
            const int httpStatus =
                reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (httpStatus == 404) {
                m_ui->remoteVersion = m_version;
                m_ui->updateState = Ui::BuiltInUpdateState::UpToDate;
                refreshUpdateStatus();
                return;
            }
            if (reply->error() != QNetworkReply::NoError) {
                if (reply->error() == QNetworkReply::OperationCanceledError) {
                    return;
                }
                // GitHub REST API has a strict 60 req/hr per-IP limit (HTTP 403/429);
                // fall back to the web /releases/latest redirect which has no API quota.
                checkViaWebRedirect();
                return;
            }
            const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
            if (!doc.isObject()) {
                checkViaWebRedirect();
                return;
            }
            const QJsonObject obj = doc.object();
            const QString tag = obj.value(QStringLiteral("tag_name")).toString().trimmed();
            const QUrl pageUrl(obj.value(QStringLiteral("html_url")).toString());
            QUrl downloadUrl;
            const QJsonArray assets = obj.value(QStringLiteral("assets")).toArray();
            for (const QJsonValue& assetVal : assets) {
                const QJsonObject asset = assetVal.toObject();
                const QString name = asset.value(QStringLiteral("name")).toString();
                const QUrl dlUrl(asset.value(QStringLiteral("browser_download_url")).toString());
                if (!name.endsWith(QStringLiteral(".exe"), Qt::CaseInsensitive) ||
                    !dlUrl.isValid()) {
                    continue;
                }
                if (downloadUrl.isEmpty() ||
                    name.contains(QStringLiteral("setup"), Qt::CaseInsensitive)) {
                    downloadUrl = dlUrl;
                }
            }
            applyResolvedTag(tag, pageUrl, downloadUrl);
        });
    };

    const auto startDownload = [this]() {
        if (!m_ui->installerDownloadUrl.isValid()) {
            openProjectLink(m_ui->releasePageUrl.isValid()
                                ? m_ui->releasePageUrl
                                : projectUrl(QStringLiteral("/releases")));
            return;
        }
        if (m_ui->activeReply != nullptr) {
            m_ui->activeReply->abort();
            m_ui->activeReply = nullptr;
        }
        if (m_ui->downloadFile != nullptr) {
            m_ui->downloadFile->cancelWriting();
            delete m_ui->downloadFile;
            m_ui->downloadFile = nullptr;
        }
        const QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
        const QString safeVer =
            m_ui->remoteVersion.isEmpty() ? QStringLiteral("latest") : m_ui->remoteVersion;
        m_ui->downloadedInstallerPath =
            QDir(tempDir).filePath(QStringLiteral("SnapX-Setup-%1.exe").arg(safeVer));
        m_ui->downloadFile = new QSaveFile(m_ui->downloadedInstallerPath, this);
        if (!m_ui->downloadFile->open(QIODevice::WriteOnly)) {
            m_ui->updateState = Ui::BuiltInUpdateState::Failed;
            m_ui->updateError = m_ui->downloadFile->errorString();
            delete m_ui->downloadFile;
            m_ui->downloadFile = nullptr;
            refreshUpdateStatus();
            return;
        }
        m_ui->downloadReceived = 0;
        m_ui->downloadTotal = 0;
        m_ui->updateState = Ui::BuiltInUpdateState::Downloading;
        m_ui->updateError.clear();
        refreshUpdateStatus();

        QNetworkRequest request(m_ui->installerDownloadUrl);
        request.setHeader(QNetworkRequest::UserAgentHeader,
                          QStringLiteral("SnapX/%1").arg(m_version));
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                             QNetworkRequest::NoLessSafeRedirectPolicy);
        request.setTransferTimeout(180000);
        QNetworkReply* reply = m_ui->network->get(request);
        m_ui->activeReply = reply;
        connect(reply, &QNetworkReply::readyRead, this, [this, reply]() {
            if (m_ui->downloadFile != nullptr) {
                m_ui->downloadFile->write(reply->readAll());
            }
        });
        connect(reply, &QNetworkReply::downloadProgress, this,
                [this](qint64 received, qint64 total) {
                    m_ui->downloadReceived = received;
                    m_ui->downloadTotal = total;
                    refreshUpdateStatus();
                });
        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            reply->deleteLater();
            if (m_ui->activeReply == reply) {
                m_ui->activeReply = nullptr;
            }
            if (m_ui->downloadFile != nullptr) {
                m_ui->downloadFile->write(reply->readAll());
            }
            if (reply->error() == QNetworkReply::OperationCanceledError) {
                if (m_ui->downloadFile != nullptr) {
                    m_ui->downloadFile->cancelWriting();
                    delete m_ui->downloadFile;
                    m_ui->downloadFile = nullptr;
                }
                m_ui->updateState = Ui::BuiltInUpdateState::Available;
                refreshUpdateStatus();
                return;
            }
            if (reply->error() != QNetworkReply::NoError || m_ui->downloadFile == nullptr ||
                !m_ui->downloadFile->commit()) {
                m_ui->updateState = Ui::BuiltInUpdateState::Failed;
                m_ui->updateError =
                    reply->error() != QNetworkReply::NoError
                        ? reply->errorString()
                        : (m_ui->downloadFile ? m_ui->downloadFile->errorString()
                                              : QStringLiteral("Failed to save installer"));
                if (m_ui->downloadFile != nullptr) {
                    m_ui->downloadFile->cancelWriting();
                    delete m_ui->downloadFile;
                    m_ui->downloadFile = nullptr;
                }
                refreshUpdateStatus();
                return;
            }
            delete m_ui->downloadFile;
            m_ui->downloadFile = nullptr;
            m_ui->updateState = Ui::BuiltInUpdateState::Ready;
            refreshUpdateStatus();
        });
    };

    connect(m_ui->updateCheck, &AdButton::clicked, this, startVersionCheck);
    connect(m_ui->updateCancel, &AdButton::clicked, this, [this]() {
        if (m_ui->activeReply != nullptr) {
            m_ui->activeReply->abort();
        }
    });
    connect(m_ui->updateAction, &AdButton::clicked, this,
            [this, startVersionCheck, startDownload]() {
                switch (m_ui->updateState) {
                case Ui::BuiltInUpdateState::Available:
                    startDownload();
                    break;
                case Ui::BuiltInUpdateState::Ready:
                    if (QFileInfo::exists(m_ui->downloadedInstallerPath) &&
                        QProcess::startDetached(m_ui->downloadedInstallerPath, {})) {
                        QCoreApplication::quit();
                    } else {
                        m_ui->updateState = Ui::BuiltInUpdateState::Failed;
                        m_ui->updateError = QStringLiteral("Could not launch installer");
                        refreshUpdateStatus();
                    }
                    break;
                default:
                    startVersionCheck();
                    break;
                }
            });

    connect(&themeManager, &styles::ThemeManager::themeChanged, this, &AboutPageWidget::applyTheme);
    applyTheme(m_ui->scheme);
}

AboutPageWidget::~AboutPageWidget() {
    if (m_ui->activeReply != nullptr) {
        m_ui->activeReply->abort();
        m_ui->activeReply = nullptr;
    }
    if (m_ui->downloadFile != nullptr) {
        m_ui->downloadFile->cancelWriting();
        delete m_ui->downloadFile;
        m_ui->downloadFile = nullptr;
    }
}

void AboutPageWidget::applyTheme(const styles::ThemeColorScheme& scheme) {
    m_ui->scheme = scheme;
    const auto& c = scheme.map;
    const bool dark = scheme.appearance == styles::ThemeAppearance::Dark;

    styleLabel(m_ui->pageTitle, 20, QFont::DemiBold, c.colorText);

    m_ui->brandCard->setTheme(scheme);
    m_ui->logo->setPixmap(renderIcon(custom::app::ApplicationIcon(), m_ui->logo->size(), this));
    styleLabel(m_ui->productName, 18, QFont::DemiBold, c.colorText);
    styleLabel(m_ui->subtitle, 13, QFont::Normal, c.colorTextSecondary);
    styleLabel(m_ui->versionBadge, 12, QFont::Medium, c.colorTextSecondary);
    const QColor badgeBg = dark ? QColor(255, 255, 255, 18) : QColor(0, 0, 0, 10);
    m_ui->versionBadge->setStyleSheet(
        QStringLiteral("background:%1; border-radius:6px; padding:2px 8px;")
            .arg(badgeBg.name(QColor::HexArgb)));

    const QColor trackBg = dark ? QColor(255, 255, 255, 24) : QColor(0, 0, 0, 18);
    m_ui->updateProgress->setStyleSheet(
        QStringLiteral("QProgressBar{border:none; border-radius:2px; background:%1;}"
                       "QProgressBar::chunk{border-radius:2px; background:%2;}")
            .arg(trackBg.name(QColor::HexArgb), c.colorPrimary.name()));

    m_ui->linksCard->setTheme(scheme);
    m_ui->repoRow->setTheme(scheme);
    m_ui->releasesRow->setTheme(scheme);
    m_ui->issuesRow->setTheme(scheme);

    m_ui->ackCard->setTheme(scheme);
    styleLabel(m_ui->ackTitle, 14, QFont::DemiBold, c.colorText);
    styleLabel(m_ui->ackBody, 13, QFont::Normal, c.colorTextSecondary);
    styleLabel(m_ui->licenseTitle, 14, QFont::DemiBold, c.colorText);
    styleLabel(m_ui->licenseBody, 13, QFont::Normal, c.colorTextSecondary);
    styleLabel(m_ui->linkError, 12, QFont::Normal, c.colorErrorText);

    retranslateUi();
}

void AboutPageWidget::retranslateUi() {
    const UiLang lang = detectUiLang(tr("Check for updates"));
    const bool hasVersion = !m_version.trimmed().isEmpty();

    if (lang == UiLang::ZhCN) {
        m_ui->pageTitle->setText(QStringLiteral("关于"));
        m_ui->subtitle->setText(QStringLiteral("截图 · 搜索 · 标注 · 剪贴板历史 · OCR 与录屏"));
        m_ui->repoRow->setCopy(QStringLiteral("GitHub 开源仓库"),
                               QStringLiteral("查看源代码、提交 Star 或参与贡献"),
                               QStringLiteral("访问"));
        m_ui->releasesRow->setCopy(QStringLiteral("版本发布与更新日志"),
                                   QStringLiteral("查看历史发布版本与安装包下载"),
                                   QStringLiteral("查看"));
        m_ui->issuesRow->setCopy(QStringLiteral("问题反馈与建议"),
                                 QStringLiteral("提交 Bug 报告或新功能建议"),
                                 QStringLiteral("反馈"));
        m_ui->ackTitle->setText(QStringLiteral("开源致谢"));
        m_ui->ackBody->setText(QStringLiteral(
            "特别鸣谢开源项目 <a href=\"https://github.com/mg-chao/snow-shot\" "
            "style=\"color:%1; text-decoration:none;\">Snow Shot</a>（mg-chao）"
            "提供核心截图、标注、OCR 与底层架构基础；同时感谢 Qt、Ant Design Qt、"
            "PaddleOCR、OpenCV、FFmpeg 与 Everything 等优秀项目。")
                                   .arg(m_ui->scheme.map.colorPrimary.name()));
        m_ui->licenseTitle->setText(QStringLiteral("开源协议"));
        m_ui->licenseBody->setText(
            QStringLiteral("GNU General Public License v3.0 or later (GPL-3.0-or-later) · 自由开源软件"));
    } else if (lang == UiLang::ZhTW) {
        m_ui->pageTitle->setText(QStringLiteral("關於"));
        m_ui->subtitle->setText(QStringLiteral("截圖 · 搜尋 · 標註 · 剪貼簿歷史 · OCR 與錄影"));
        m_ui->repoRow->setCopy(QStringLiteral("GitHub 開源倉庫"),
                               QStringLiteral("檢視原始碼、給予 Star 或參與貢獻"),
                               QStringLiteral("前往"));
        m_ui->releasesRow->setCopy(QStringLiteral("版本發佈與更新日誌"),
                                   QStringLiteral("檢視歷史發佈版本與安裝包下載"),
                                   QStringLiteral("檢視"));
        m_ui->issuesRow->setCopy(QStringLiteral("問題回報與建議"),
                                 QStringLiteral("提交 Bug 報告或新功能建議"),
                                 QStringLiteral("回報"));
        m_ui->ackTitle->setText(QStringLiteral("開源致謝"));
        m_ui->ackBody->setText(QStringLiteral(
            "特別鳴謝開源專案 <a href=\"https://github.com/mg-chao/snow-shot\" "
            "style=\"color:%1; text-decoration:none;\">Snow Shot</a>（mg-chao）"
            "提供核心截圖、標註、OCR 與底層架構基礎；同時感謝 Qt、Ant Design Qt、"
            "PaddleOCR、OpenCV、FFmpeg 與 Everything 等優秀專案。")
                                   .arg(m_ui->scheme.map.colorPrimary.name()));
        m_ui->licenseTitle->setText(QStringLiteral("開源授權"));
        m_ui->licenseBody->setText(
            QStringLiteral("GNU General Public License v3.0 or later (GPL-3.0-or-later) · 自由開源軟體"));
    } else {
        m_ui->pageTitle->setText(tr("About"));
        m_ui->subtitle->setText(
            QStringLiteral("Capture · Search · Annotate · Clipboard · OCR & Recording"));
        m_ui->repoRow->setCopy(QStringLiteral("GitHub Repository"),
                               QStringLiteral("View source code, star, or contribute"),
                               QStringLiteral("Open"));
        m_ui->releasesRow->setCopy(QStringLiteral("Releases & Changelog"),
                                   QStringLiteral("Browse release notes and installers"),
                                   QStringLiteral("View"));
        m_ui->issuesRow->setCopy(QStringLiteral("Feedback & Issues"),
                                 QStringLiteral("Report bugs or suggest improvements"),
                                 QStringLiteral("Open"));
        m_ui->ackTitle->setText(QStringLiteral("Acknowledgments"));
        m_ui->ackBody->setText(QStringLiteral(
            "Special thanks to <a href=\"https://github.com/mg-chao/snow-shot\" "
            "style=\"color:%1; text-decoration:none;\">Snow Shot</a> (mg-chao) for the core "
            "capture, annotation, OCR, and architecture foundation, as well as Qt, Ant Design Qt, "
            "PaddleOCR, OpenCV, FFmpeg, and Everything.")
                                   .arg(m_ui->scheme.map.colorPrimary.name()));
        m_ui->licenseTitle->setText(QStringLiteral("License"));
        m_ui->licenseBody->setText(
            QStringLiteral("GNU General Public License v3.0 or later (GPL-3.0-or-later)"));
    }

    m_ui->productName->setText(snow_shot::app::edition::productName());
    m_ui->versionBadge->setText(hasVersion ? QStringLiteral("v%1").arg(m_version)
                                           : tr("Unavailable"));
    m_ui->copyButton->setEnabled(hasVersion);
    m_ui->copyButton->setText(m_ui->copyFeedbackTimer->isActive() ? tr("Copied")
                                                                  : tr("Copy version number"));
    m_ui->copyButton->setIconRef(m_ui->copyFeedbackTimer->isActive() ? outlined::Check()
                                                                     : outlined::Copy());
    m_ui->linkError->setText(m_failedUrl.isEmpty()
                                 ? QString()
                                 : tr("Could not open the link. Open %1 in your browser")
                                       .arg(m_failedUrl.toDisplayString()));
    m_ui->linkError->setVisible(!m_failedUrl.isEmpty());

    refreshUpdateStatus();
}

void AboutPageWidget::updateLayout() {}

void AboutPageWidget::openProjectLink(const QUrl& url) {
    m_failedUrl = m_urlOpener(url) ? QUrl() : url;
    retranslateUi();
    if (!m_failedUrl.isEmpty()) {
        QTimer::singleShot(0, this, [this]() {
            if (!m_failedUrl.isEmpty()) {
                m_ui->container->scrollArea()->ensureWidgetVisible(m_ui->linkError);
            }
        });
    }
}

void AboutPageWidget::refreshUpdateStatus() {
    if (m_ui->updateStatus == nullptr) {
        return;
    }
    const auto& colors = m_ui->scheme.map;
    QColor statusColor = colors.colorTextSecondary;
    auto statusIcon = outlined::InfoCircle();
    auto actionIcon = outlined::Sync();
    QString text;
    const QString checkAction = tr("Check for updates");
    QString action = checkAction;
    switch (m_ui->updateState) {
    case Ui::BuiltInUpdateState::Idle:
        text = tr("Check for a newer version of SnapX");
        break;
    case Ui::BuiltInUpdateState::Checking:
        text = tr("Checking for updates…");
        statusIcon = outlined::Sync();
        break;
    case Ui::BuiltInUpdateState::UpToDate:
        text = tr("You are up to date");
        statusIcon = outlined::CheckCircle();
        statusColor = colors.colorSuccessText;
        break;
    case Ui::BuiltInUpdateState::Available:
        text = tr("Update available: %1").arg(m_ui->remoteVersion);
        action = m_ui->installerDownloadUrl.isValid() ? tr("Download update")
                                                      : tr("View update details");
        statusIcon = outlined::CloudDownload();
        actionIcon = outlined::Download();
        statusColor = colors.colorInfoText;
        break;
    case Ui::BuiltInUpdateState::Downloading:
        text = m_ui->downloadTotal > 0 ? tr("Downloading %1 of %2 MB")
                                             .arg(m_ui->downloadReceived / 1048576)
                                             .arg(m_ui->downloadTotal / 1048576)
                                       : tr("Downloading update…");
        statusIcon = outlined::CloudDownload();
        statusColor = colors.colorInfoText;
        break;
    case Ui::BuiltInUpdateState::Ready:
        text = tr("Ready to install %1").arg(m_ui->remoteVersion);
        action = tr("Restart and update");
        statusIcon = outlined::CheckCircle();
        actionIcon = outlined::Reload();
        statusColor = colors.colorSuccessText;
        break;
    case Ui::BuiltInUpdateState::Failed:
        text = tr("Update failed: %1").arg(m_ui->updateError);
        statusIcon = outlined::ExclamationCircle();
        statusColor = colors.colorErrorText;
        break;
    }
    styleLabel(m_ui->updateStatus, 13, QFont::Normal, statusColor);
    m_ui->updateIcon->setPixmap(renderIcon(statusIcon, m_ui->updateIcon->size(), this, statusColor));
    m_ui->updateStatus->setText(text);
    m_ui->updateCheck->setText(checkAction);
    m_ui->updateCheck->setVisible(m_ui->updateState == Ui::BuiltInUpdateState::Available);
    m_ui->updateCheck->setEnabled(m_ui->updateState != Ui::BuiltInUpdateState::Checking &&
                                   m_ui->updateState != Ui::BuiltInUpdateState::Downloading);
    m_ui->updateAction->setText(action);
    m_ui->updateAction->setIconRef(actionIcon);
    const bool primaryAction = m_ui->updateState == Ui::BuiltInUpdateState::Available ||
                               m_ui->updateState == Ui::BuiltInUpdateState::Ready;
    m_ui->updateAction->setButtonStyle(primaryAction ? AdButton::ButtonStyle::Solid
                                                     : AdButton::ButtonStyle::Outline);
    m_ui->updateAction->setAccentRole(primaryAction ? AdButton::AccentRole::Primary
                                                    : AdButton::AccentRole::Neutral);
    m_ui->updateAction->setEnabled(m_ui->updateState != Ui::BuiltInUpdateState::Checking &&
                                   m_ui->updateState != Ui::BuiltInUpdateState::Downloading);
    m_ui->updateCancel->setText(tr("Cancel download"));
    const bool downloading = m_ui->updateState == Ui::BuiltInUpdateState::Downloading;
    QWidget* currentAction = m_ui->updateActionBlank;
    if (downloading) {
        currentAction = m_ui->updateCancel;
    } else if (m_ui->updateAction->isEnabled()) {
        currentAction = m_ui->updateActionRow;
    }
    m_ui->updateActions->setCurrentWidget(currentAction);
    m_ui->updateRail->setCurrentWidget(downloading ? m_ui->updateProgressWrap
                                                   : m_ui->updateDivider);
    m_ui->updateProgress->setRange(0, m_ui->downloadTotal > 0 ? 1000 : 0);
    m_ui->updateProgress->setValue(
        m_ui->downloadTotal > 0
            ? qRound(std::clamp(static_cast<double>(m_ui->downloadReceived) /
                                    static_cast<double>(m_ui->downloadTotal),
                                0.0, 1.0) *
                     1000)
            : 0);
}

void AboutPageWidget::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
}

bool AboutPageWidget::eventFilter(QObject* watched, QEvent* event) {
    return QWidget::eventFilter(watched, event);
}

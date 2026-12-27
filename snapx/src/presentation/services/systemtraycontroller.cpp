#include "snapx/app/edition.h"
#include "snapx/presentation/systemtraycontroller.h"
#include "snapx/presentation/systemnotificationcontroller.h"
#include "systemtraymenuposition.h"
#include "imageqtcodec.h"
#include "snapx/storage/settingsadapters.h"
#include "snapx/presentation/shortcutdisplaytext.h"
#include "snapx/presentation/pinnedwindowgroupmanager.h"
#include "snapx/presentation/mainwindowskincontroller.h"
#include "snapx/storage/applicationstorage.h"

#include "snapx/presentation/languagemanager.h"
#include "snapx/presentation/settings/settingscatalog.h"
#include "snapx/presentation/styles/thememanager.h"
#include "snapx/presentation/styles/themecolorscheme.h"

#include "snapx/presentation/components/icons/icons.h"

#ifdef Q_OS_MACOS
#include "snapx/platform/macos/systemtraymenu.h"
#include "systemnotificationservice.h"
#endif

#include "antd_icons.h"
#include "icon_renderer.h"
#include "theme/theme_manager.h"
#include "widgets/context_menu.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QCursor>
#include <QDateTime>
#include <QEasingCurve>
#include <QElapsedTimer>
#include <QEnterEvent>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QImage>
#include <QIcon>
#include <QImageReader>
#include <QLabel>
#include <QEvent>
#include <QPointer>
#include <QPixmap>
#include <QPainter>
#include <QPainterPath>
#include <QSet>
#include <QSystemTrayIcon>
#include <QDir>
#include <QVBoxLayout>
#include <QVariant>
#include <QVariantAnimation>
#include <QWheelEvent>
#include <QWidgetAction>

#include <algorithm>

namespace snow_shot::presentation {
namespace {
constexpr auto DEFAULT_TRAY_ICON = "default";
constexpr auto DEFAULT_DARK_TRAY_ICON = "inherit";
constexpr auto DEFAULT_LEFT_CLICK_ACTION = "screenshot";
constexpr auto DEFAULT_MIDDLE_CLICK_ACTION = "screenshot_fixed";

namespace custom_outlined_icons = snow_shot::presentation::icons::custom::outlined;
namespace outlined_icons = adqt::icons::antd::outlined;

const QHash<QString, QString>& bundledIconResources() {
    static const QHash<QString, QString> resources{
        {QStringLiteral("default"),
         QStringLiteral(":/snapx/app-icons/tray-default.png")},
    };
    return resources;
}

QString normalizedIconSelection(const QString& selection) {
    return bundledIconResources().contains(selection) ? selection
                                                      : QString::fromLatin1(DEFAULT_TRAY_ICON);
}

QString bundledIconResource(const QString& selection) {
    return bundledIconResources().value(normalizedIconSelection(selection));
}

QIcon withShortcutsDisabledBadge(const QIcon& base, bool templateIcon) {
    QIcon result;
    // Supply native tray sizes and their high-DPI counterparts to keep the badge crisp.
    for (const int size : {16, 20, 22, 24, 32, 40, 44, 48, 64, 128, 256}) {
        QPixmap pixmap(size, size);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        base.paint(&painter, QRect(0, 0, size, size));
        painter.scale(size / 16.0, size / 16.0);
        const QRectF badge(4.25, 4.25, 7.5, 7.5);
        if (templateIcon) {
            // Template images use alpha only: separate the badge and cut out its slash.
            painter.setCompositionMode(QPainter::CompositionMode_Clear);
            painter.setPen(QPen(Qt::black, 0.75));
            painter.setBrush(Qt::black);
            painter.drawEllipse(badge);
            painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
            painter.setPen(Qt::NoPen);
            painter.drawEllipse(badge.adjusted(0.375, 0.375, -0.375, -0.375));
            painter.setCompositionMode(QPainter::CompositionMode_Clear);
        } else {
            // A white edge separates the centered red badge from light and dark artwork.
            painter.setPen(QPen(Qt::white, 0.75));
            painter.setBrush(QColor(QStringLiteral("#e53935")));
            painter.drawEllipse(badge);
        }
        painter.setPen(QPen(Qt::white, 1.15, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(6.45, 9.55), QPointF(9.55, 6.45));
        painter.end();
        result.addPixmap(pixmap);
    }
    return result;
}

QString normalizedClickAction(const QString& action, const char* defaultAction) {
    return action == QStringLiteral("none") || action == QStringLiteral("screenshot") ||
                   action == QStringLiteral("show_main_window") ||
                   action == QStringLiteral("screenshot_copy") ||
                   action == QStringLiteral("screenshot_fixed") ||
                   action == QStringLiteral("pin_clipboard_content") ||
                   action == QStringLiteral("restore_last_closed_windows") ||
                   action == QStringLiteral("hide_show_all_windows") ||
                   action == QStringLiteral("open_capture_history") ||
                   action == QStringLiteral("open_pin_to_screen_management") ||
                   action == QStringLiteral("open_function_settings")
               ? action
               : QString::fromLatin1(defaultAction);
}

// QSystemTrayIcon only reports that some balloon was clicked. macOS uses a native
// notification payload instead, because multiple delivered notifications coexist.
enum class BalloonKind { None, Capture, Warning, Update, RecordingExport };

class TrayImageCache final {
  public:
    QIcon load(const QString& path) {
        if (path.trimmed().isEmpty()) {
            clearEntry();
            return {};
        }

        const QFileInfo info(path);
        const qint64 size = info.exists() ? info.size() : -1;
        const QDateTime modified = info.exists() ? info.lastModified() : QDateTime();
        if (hasEntry_ && path == source_ && size == sourceFileSize_ &&
            modified == sourceModified_) {
            ++hitCount_;
            return icon_;
        }

        // Drop the old QIcon before decoding a replacement so a large custom image cannot remain
        // reachable through the one-entry cache after the source changes.
        clearEntry();
        ++missCount_;
        const QString suffix = info.suffix().toLower();
        if (suffix != QStringLiteral("png") && suffix != QStringLiteral("ico")) {
            remember(path, size, modified, {}, {}, {});
            return {};
        }

        if (suffix == QStringLiteral("ico")) {
            ++decodeCount_;
            QImage image = image_codec::decodeIconFile(path, 256);
            const QSize sourceSize = image.size();
            if (image.width() > 256 || image.height() > 256) {
                image =
                    image.scaled(QSize(256, 256), Qt::KeepAspectRatio, Qt::SmoothTransformation);
            }
            QIcon icon;
            if (!image.isNull()) {
                icon = QIcon(QPixmap::fromImage(image));
            }
            remember(path, size, modified, icon, sourceSize, image.size());
            return icon;
        }

        QImageReader reader(path);
        reader.setAutoTransform(true);
        if (!reader.canRead()) {
            remember(path, size, modified, {}, {}, {});
            return {};
        }

#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
        const QSize sourceSize = reader.effectiveSize();
#else
        QSize sourceSize = reader.size();
        if (sourceSize.isValid() && reader.autoTransform() &&
            (static_cast<int>(reader.transformation()) & 4)) {
            sourceSize = sourceSize.transposed();
        }
#endif
        if (!sourceSize.isValid() || sourceSize.width() <= 0 || sourceSize.height() <= 0 ||
            sourceSize.width() > 16384 || sourceSize.height() > 16384 ||
            static_cast<qint64>(sourceSize.width()) * sourceSize.height() > 64LL * 1024 * 1024) {
            remember(path, size, modified, {}, sourceSize, {});
            return {};
        }

        // The decoded size accounts for orientation; Qt applies setScaledSize before that
        // transformation, so request scaling in the encoded image's coordinate system.
        const QSize bounded = reader.size().scaled(QSize(256, 256), Qt::KeepAspectRatio);
        if (sourceSize.width() > 256 || sourceSize.height() > 256) {
            reader.setScaledSize(bounded);
        }
        ++decodeCount_;
        QImage image = reader.read();
        if (image.isNull()) {
            remember(path, size, modified, {}, sourceSize, {});
            return {};
        }
        if (image.width() > 256 || image.height() > 256) {
            image = image.scaled(QSize(256, 256), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        QIcon icon(QPixmap::fromImage(image));
        remember(path, size, modified, icon, sourceSize, image.size());
        return icon;
    }

    quint64 hitCount() const {
        return hitCount_;
    }
    quint64 missCount() const {
        return missCount_;
    }
    quint64 decodeCount() const {
        return decodeCount_;
    }
    QSize sourcePixelSize() const {
        return sourcePixelSize_;
    }
    QSize decodedPixelSize() const {
        return decodedPixelSize_;
    }

  private:
    void clearEntry() {
        source_.clear();
        sourceFileSize_ = -2;
        sourceModified_ = {};
        sourcePixelSize_ = {};
        decodedPixelSize_ = {};
        icon_ = QIcon();
        hasEntry_ = false;
    }

    void remember(const QString& source, qint64 size, const QDateTime& modified, const QIcon& icon,
                  const QSize& sourcePixelSize, const QSize& decodedPixelSize) {
        source_ = source;
        sourceFileSize_ = size;
        sourceModified_ = modified;
        sourcePixelSize_ = sourcePixelSize;
        decodedPixelSize_ = decodedPixelSize;
        icon_ = icon;
        hasEntry_ = true;
    }

    QString source_;
    qint64 sourceFileSize_ = -2;
    QDateTime sourceModified_;
    QSize sourcePixelSize_;
    QSize decodedPixelSize_;
    QIcon icon_;
    quint64 hitCount_ = 0;
    quint64 missCount_ = 0;
    quint64 decodeCount_ = 0;
    bool hasEntry_ = false;
};

QPixmap renderTrayTintedIcon(const adqt::icons::IconRef& icon, int logicalSize, const QColor& color,
                             qreal dpr) {
    if (!adqt::icons::isValid(icon) || logicalSize <= 0) {
        return {};
    }
    adqt::icons::IconRenderRequest request;
    request.logicalSize = QSize(logicalSize, logicalSize);
    request.devicePixelRatio = dpr;
    const QPixmap base = adqt::icons::renderIconPixmap(icon, request);
    if (base.isNull()) {
        return {};
    }
    QPixmap tinted(base.size());
    tinted.setDevicePixelRatio(base.devicePixelRatio());
    tinted.fill(Qt::transparent);
    QPainter p(&tinted);
    p.drawPixmap(0, 0, base);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(tinted.rect(), color);
    p.end();
    return tinted;
}

class TrayHeaderIconButton final : public QAbstractButton {
  public:
    explicit TrayHeaderIconButton(QWidget* parent = nullptr) : QAbstractButton(parent) {
        setFixedSize(26, 26);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
        setMouseTracking(true);
    }

    void setIconRef(const adqt::icons::IconRef& icon) {
        m_icon = icon;
        update();
    }

    void setTheme(const styles::ThemeColorScheme& scheme) {
        m_scheme = scheme;
        update();
    }

  protected:
    void enterEvent(QEnterEvent* event) override {
        QAbstractButton::enterEvent(event);
        update();
    }

    void leaveEvent(QEvent* event) override {
        QAbstractButton::leaveEvent(event);
        update();
    }

    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        const bool dark = m_scheme.appearance == styles::ThemeAppearance::Dark;
        if (underMouse()) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(dark ? QColor(255, 255, 255, 20) : QColor(0, 0, 0, 14));
            painter.drawRoundedRect(rect(), 6.0, 6.0);
        }
        const QColor fg = underMouse() ? m_scheme.map.colorText : m_scheme.map.colorTextTertiary;
        const QPixmap pix = renderTrayTintedIcon(m_icon, 14, fg, devicePixelRatioF());
        if (!pix.isNull()) {
            const qreal dpr = pix.devicePixelRatio() > 0 ? pix.devicePixelRatio() : 1.0;
            const qreal lw = pix.width() / dpr;
            const qreal lh = pix.height() / dpr;
            painter.drawPixmap(QPointF((width() - lw) / 2.0, (height() - lh) / 2.0), pix);
        }
    }

  private:
    adqt::icons::IconRef m_icon;
    styles::ThemeColorScheme m_scheme;
};

class TrayTileButton final : public QAbstractButton {
  public:
    TrayTileButton(const QString& title, const QString& subtitle, const adqt::icons::IconRef& icon,
                   bool wheelSwitchable = false, QWidget* parent = nullptr)
        : QAbstractButton(parent), m_title(title), m_subtitle(subtitle), m_icon(icon),
          m_wheelSwitchable(wheelSwitchable) {
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
        setMouseTracking(true);
        setFixedHeight(46);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        if (m_wheelSwitchable) {
            m_slideAnim = new QVariantAnimation(this);
            m_slideAnim->setDuration(140);
            m_slideAnim->setEasingCurve(QEasingCurve::OutCubic);
            connect(m_slideAnim, &QVariantAnimation::valueChanged, this,
                    [this](const QVariant& val) {
                        m_slideProgress = val.toReal();
                        update();
                    });
        }
    }

    void setDisplayData(const QString& title, const QString& subtitle,
                        const adqt::icons::IconRef& icon, int activeIndex = 0) {
        m_title = title;
        m_subtitle = subtitle;
        m_icon = icon;
        m_activeIndex = activeIndex;
        if (m_slideAnim != nullptr) {
            m_slideAnim->stop();
            m_slideProgress = 0.0;
            m_slideAnim->setStartValue(1.0);
            m_slideAnim->setEndValue(0.0);
            m_slideAnim->start();
        } else {
            update();
        }
    }

    int activeIndex() const {
        return m_activeIndex;
    }

    void setTheme(const styles::ThemeColorScheme& scheme) {
        m_scheme = scheme;
        update();
    }

    std::function<void(int direction)> onWheelDirection;

  protected:
    void enterEvent(QEnterEvent* event) override {
        QAbstractButton::enterEvent(event);
        update();
    }

    void leaveEvent(QEvent* event) override {
        QAbstractButton::leaveEvent(event);
        update();
    }

    void wheelEvent(QWheelEvent* event) override {
        if (m_wheelSwitchable && onWheelDirection) {
            const int delta = event->angleDelta().y() != 0 ? event->angleDelta().y()
                                                           : event->angleDelta().x();
            if (delta != 0) {
                if (m_wheelCooldown.isValid() && m_wheelCooldown.elapsed() < 220) {
                    event->accept();
                    return;
                }
                m_wheelDeltaAccum += delta;
                if (std::abs(m_wheelDeltaAccum) >= 120) {
                    const int direction = m_wheelDeltaAccum > 0 ? -1 : 1;
                    m_wheelDeltaAccum = 0;
                    m_wheelCooldown.restart();
                    onWheelDirection(direction);
                }
                event->accept();
                return;
            }
        }
        QAbstractButton::wheelEvent(event);
    }

    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const bool dark = m_scheme.appearance == styles::ThemeAppearance::Dark;
        const bool hovered = underMouse();
        const QColor primary =
            m_scheme.map.colorPrimary.isValid() ? m_scheme.map.colorPrimary : QColor(0x25, 0x63, 0xEB);
        const QColor bg =
            dark ? (hovered ? QColor(0x2E, 0x2E, 0x33) : QColor(0x26, 0x26, 0x2A))
                 : (hovered ? QColor(0xEC, 0xEC, 0xF0) : QColor(0xF4, 0xF4, 0xF6));
        const QColor border = hovered ? primary : QColor(Qt::transparent);

        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        painter.setPen(border.alpha() > 0 ? QPen(border, 1.0) : Qt::NoPen);
        painter.setBrush(bg);
        painter.drawRoundedRect(r, 8.0, 8.0);

        const QRectF iconBox(r.left() + 8.0, (height() - 26.0) / 2.0, 26.0, 26.0);
        QColor iconBg = primary;
        iconBg.setAlpha(dark ? 44 : 24);
        painter.setPen(Qt::NoPen);
        painter.setBrush(iconBg);
        painter.drawRoundedRect(iconBox, 6.0, 6.0);

        const QPixmap iconPix = renderTrayTintedIcon(m_icon, 15, primary, devicePixelRatioF());
        if (!iconPix.isNull()) {
            const qreal dpr = iconPix.devicePixelRatio() > 0 ? iconPix.devicePixelRatio() : 1.0;
            const qreal lw = iconPix.width() / dpr;
            const qreal lh = iconPix.height() / dpr;
            painter.drawPixmap(
                QPointF(iconBox.center().x() - lw / 2.0, iconBox.center().y() - lh / 2.0), iconPix);
        }

        const qreal slideOffset = m_slideProgress * 6.0;
        const qreal textLeft = iconBox.right() + 7.0;
        const qreal textRight = m_wheelSwitchable ? (r.right() - 14.0) : (r.right() - 6.0);
        const qreal textW = std::max<qreal>(10.0, textRight - textLeft);

        painter.save();
        painter.setOpacity(1.0 - m_slideProgress * 0.65);

        QFont titleFont = font();
        titleFont.setPixelSize(12);
        titleFont.setWeight(QFont::DemiBold);
        painter.setFont(titleFont);
        painter.setPen(m_scheme.map.colorText);
        const QRectF titleRect(textLeft, 7.0 + slideOffset, textW, 17.0);
        painter.drawText(titleRect, Qt::AlignLeft | Qt::AlignVCenter,
                         QFontMetrics(titleFont).elidedText(m_title, Qt::ElideRight, qRound(textW)));

        QFont subFont = font();
        subFont.setPixelSize(10);
        painter.setFont(subFont);
        painter.setPen(m_scheme.map.colorTextTertiary);
        const QRectF subRect(textLeft, 24.0 + slideOffset, textW, 14.0);
        painter.drawText(subRect, Qt::AlignLeft | Qt::AlignVCenter,
                         QFontMetrics(subFont).elidedText(m_subtitle, Qt::ElideRight, qRound(textW)));
        painter.restore();

        if (m_wheelSwitchable) {
            const qreal dotX = r.right() - 8.0;
            for (int i = 0; i < 2; ++i) {
                const bool activeDot = (i == m_activeIndex);
                const qreal dotH = activeDot ? 7.0 : 4.0;
                const qreal dotY = (i == 0) ? 7.0 : (activeDot ? 13.0 : 16.0);
                QColor dotColor = activeDot ? primary : m_scheme.map.colorTextTertiary;
                if (!activeDot) {
                    dotColor.setAlpha(90);
                }
                painter.setPen(Qt::NoPen);
                painter.setBrush(dotColor);
                painter.drawRoundedRect(QRectF(dotX, dotY, 3.5, dotH), 1.75, 1.75);
            }
        }
    }

  private:
    QString m_title;
    QString m_subtitle;
    adqt::icons::IconRef m_icon;
    bool m_wheelSwitchable = false;
    int m_activeIndex = 0;
    int m_wheelDeltaAccum = 0;
    QElapsedTimer m_wheelCooldown;
    qreal m_slideProgress = 0.0;
    QVariantAnimation* m_slideAnim = nullptr;
    styles::ThemeColorScheme m_scheme;
};

class TrayQuickHeaderWidget final : public QWidget {
  public:
    TrayQuickHeaderWidget(std::function<void()> onScreenshot,
                          std::function<void()> onPinClipboard, std::function<void()> onRecord,
                          std::function<void()> onOcr, std::function<void()> onTranslate,
                          std::function<void()> onOpenSettings,
                          std::function<void()> onDismissMenu, QWidget* parent = nullptr)
        : QWidget(parent), m_onScreenshot(std::move(onScreenshot)),
          m_onPinClipboard(std::move(onPinClipboard)), m_onDismissMenu(std::move(onDismissMenu)) {
        setFixedWidth(248);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(0);

        // Top brand bar
        m_headerBar = new QWidget(this);
        m_headerBar->setFixedHeight(38);
        auto* headerLayout = new QHBoxLayout(m_headerBar);
        headerLayout->setContentsMargins(10, 4, 6, 4);
        headerLayout->setSpacing(6);

        m_brandTitle = new QLabel(snow_shot::app::edition::productName(), m_headerBar);
        m_brandTitle->setContentsMargins(26, 0, 0, 0);
        QFont brandFont = m_brandTitle->font();
        brandFont.setPixelSize(13);
        brandFont.setWeight(QFont::Bold);
        m_brandTitle->setFont(brandFont);

        m_themeBtn = new TrayHeaderIconButton(m_headerBar);
        m_settingsBtn = new TrayHeaderIconButton(m_headerBar);
        m_settingsBtn->setIconRef(outlined_icons::Setting());

        headerLayout->addWidget(m_brandTitle, 1, Qt::AlignVCenter);
        headerLayout->addWidget(m_themeBtn);
        headerLayout->addWidget(m_settingsBtn);
        root->addWidget(m_headerBar);

        connect(m_themeBtn, &QAbstractButton::clicked, this, [this]() {
            auto& themeManager = styles::ThemeManager::instance();
            const bool isDark =
                themeManager.themeColorScheme().appearance == styles::ThemeAppearance::Dark;
            themeManager.setThemeAppearance(isDark ? styles::ThemeAppearance::Light
                                                   : styles::ThemeAppearance::Dark);
            applyTheme(themeManager.themeColorScheme());
        });
        connect(m_settingsBtn, &QAbstractButton::clicked, this, [onOpenSettings, this]() {
            if (m_onDismissMenu) {
                m_onDismissMenu();
            }
            if (onOpenSettings) {
                onOpenSettings();
            }
        });

        // 2x2 Quick Action Grid
        auto* gridWidget = new QWidget(this);
        auto* grid = new QGridLayout(gridWidget);
        grid->setContentsMargins(4, 6, 4, 6);
        grid->setHorizontalSpacing(6);
        grid->setVerticalSpacing(6);

        m_wheelTile = new TrayTileButton(QString(), QString(), custom_outlined_icons::RecordingCamera(),
                                         true, gridWidget);
        m_recordTile = new TrayTileButton(QString(), QStringLiteral("Record"),
                                          custom_outlined_icons::RecordScreen(), false, gridWidget);
        m_ocrTile = new TrayTileButton(QString(), QStringLiteral("OCR"),
                                       custom_outlined_icons::TextRecognition(), false, gridWidget);
        m_translateTile = new TrayTileButton(QString(), QStringLiteral("Translate"),
                                             custom_outlined_icons::OcrTranslate(), false, gridWidget);

        grid->addWidget(m_wheelTile, 0, 0);
        grid->addWidget(m_recordTile, 0, 1);
        grid->addWidget(m_ocrTile, 1, 0);
        grid->addWidget(m_translateTile, 1, 1);
        root->addWidget(gridWidget);

        m_wheelTile->onWheelDirection = [this](int direction) {
            const bool nextPinMode = direction > 0;
            if (m_pinMode == nextPinMode) {
                return;
            }
            m_pinMode = nextPinMode;
            syncWheelTileText();
        };
        connect(m_wheelTile, &QAbstractButton::clicked, this, [this]() {
            if (m_onDismissMenu) {
                m_onDismissMenu();
            }
            if (m_pinMode) {
                if (m_onPinClipboard) {
                    m_onPinClipboard();
                }
            } else if (m_onScreenshot) {
                m_onScreenshot();
            }
        });
        connect(m_recordTile, &QAbstractButton::clicked, this, [onRecord, this]() {
            if (m_onDismissMenu) {
                m_onDismissMenu();
            }
            if (onRecord) {
                onRecord();
            }
        });
        connect(m_ocrTile, &QAbstractButton::clicked, this, [onOcr, this]() {
            if (m_onDismissMenu) {
                m_onDismissMenu();
            }
            if (onOcr) {
                onOcr();
            }
        });
        connect(m_translateTile, &QAbstractButton::clicked, this, [onTranslate, this]() {
            if (m_onDismissMenu) {
                m_onDismissMenu();
            }
            if (onTranslate) {
                onTranslate();
            }
        });

        retranslateUi();
        applyTheme(styles::ThemeManager::instance().themeColorScheme());
        connect(&styles::ThemeManager::instance(), &styles::ThemeManager::themeChanged, this,
                &TrayQuickHeaderWidget::applyTheme);
    }

    void retranslateUi() {
        const bool isZh =
            LanguageManager::instance().currentLocale().language() == QLocale::Chinese;
        if (m_themeBtn != nullptr) {
            m_themeBtn->setToolTip(QCoreApplication::translate("TitleBarWidget", "Switch light / dark theme"));
        }
        if (m_settingsBtn != nullptr) {
            m_settingsBtn->setToolTip(QCoreApplication::translate("SettingsCatalog", "Settings"));
        }
        if (m_recordTile != nullptr) {
            m_recordTile->setDisplayData(
                QCoreApplication::translate("SettingsCatalog", "Screen recording"),
                isZh ? QStringLiteral("区域录屏") : QStringLiteral("Record"),
                custom_outlined_icons::RecordScreen());
        }
        if (m_ocrTile != nullptr) {
            m_ocrTile->setDisplayData(
                QCoreApplication::translate("SettingsCatalog", "Text recognition"),
                QStringLiteral("OCR"), custom_outlined_icons::TextRecognition());
        }
        if (m_translateTile != nullptr) {
            m_translateTile->setDisplayData(
                QCoreApplication::translate("SettingsCatalog", "Text translation"),
                isZh ? QStringLiteral("文本翻译") : QStringLiteral("Translate"),
                custom_outlined_icons::OcrTranslate());
        }
        syncWheelTileText();
    }

    void applyTheme(const styles::ThemeColorScheme& scheme) {
        m_scheme = scheme;
        const bool dark = scheme.appearance == styles::ThemeAppearance::Dark;
        if (m_brandTitle != nullptr) {
            QPalette pal = m_brandTitle->palette();
            pal.setColor(QPalette::WindowText, scheme.map.colorText);
            m_brandTitle->setPalette(pal);
        }
        if (m_themeBtn != nullptr) {
            m_themeBtn->setIconRef(dark ? outlined_icons::Sun() : outlined_icons::Moon());
            m_themeBtn->setTheme(scheme);
        }
        if (m_settingsBtn != nullptr) {
            m_settingsBtn->setTheme(scheme);
        }
        for (auto* tile : {m_wheelTile, m_recordTile, m_ocrTile, m_translateTile}) {
            if (tile != nullptr) {
                tile->setTheme(scheme);
            }
        }
        update();
    }

  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const int headerH = m_headerBar->height();
        painter.fillRect(QRect(4, headerH, std::max(0, width() - 8), 1), m_scheme.map.colorSplit);

        // Draw SnapX mini app icon on the top-left of headerBar
        const QRectF iconRect(10.0, (headerH - 20.0) / 2.0, 20.0, 20.0);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0x0F, 0x17, 0x2A));
        painter.drawRoundedRect(iconRect, 5.5, 5.5);
        painter.setPen(QPen(Qt::white, 1.7, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(iconRect.left() + 6.0, iconRect.top() + 6.0),
                         QPointF(iconRect.right() - 6.0, iconRect.bottom() - 6.0));
        painter.drawLine(QPointF(iconRect.right() - 6.0, iconRect.top() + 6.0),
                         QPointF(iconRect.left() + 6.0, iconRect.bottom() - 6.0));
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0x0F, 0x17, 0x2A));
        painter.drawEllipse(iconRect.center(), 2.8, 2.8);
        painter.setBrush(QColor(0xFB, 0xBF, 0x24));
        painter.drawEllipse(iconRect.center(), 1.6, 1.6);
    }

  private:
    void syncWheelTileText() {
        if (m_wheelTile == nullptr) {
            return;
        }
        const bool isZh =
            LanguageManager::instance().currentLocale().language() == QLocale::Chinese;
        if (m_pinMode) {
            m_wheelTile->setDisplayData(
                QCoreApplication::translate("SettingsCatalog", "Pin to screen"),
                isZh ? QStringLiteral("滚轮切截屏") : QStringLiteral("Scroll: Capture"),
                custom_outlined_icons::PinToScreen(), 1);
        } else {
            m_wheelTile->setDisplayData(
                QCoreApplication::translate("SettingsCatalog", "Screenshot"),
                isZh ? QStringLiteral("滚轮切贴图") : QStringLiteral("Scroll: Pin"),
                custom_outlined_icons::RecordingCamera(), 0);
        }
    }

    bool m_pinMode = false;
    QWidget* m_headerBar = nullptr;
    QLabel* m_brandTitle = nullptr;
    TrayHeaderIconButton* m_themeBtn = nullptr;
    TrayHeaderIconButton* m_settingsBtn = nullptr;
    TrayTileButton* m_wheelTile = nullptr;
    TrayTileButton* m_recordTile = nullptr;
    TrayTileButton* m_ocrTile = nullptr;
    TrayTileButton* m_translateTile = nullptr;
    styles::ThemeColorScheme m_scheme;
    std::function<void()> m_onScreenshot;
    std::function<void()> m_onPinClipboard;
    std::function<void()> m_onDismissMenu;
};

// Each popup has its own viewport; decoding and preparation are shared by the
// application-owned skin service. Native tray menus never attach a skin view.
class TrayMenuSkinBinding final : public QObject {
  public:
    explicit TrayMenuSkinBinding(adqt::widgets::AdContextMenu* menu) : QObject(menu), menu_(menu) {
        menu_->installEventFilter(this);
        // Qt deletes children after the menu's derived state has been released.
        // End this binding while its event filter and settings callbacks can still use menu APIs.
        QObject::connect(menu_, &adqt::widgets::AdContextMenu::aboutToDestroy, this,
                         [this] { delete this; });
        connectConfiguration();
    }

    ~TrayMenuSkinBinding() override {
        QObject::disconnect(configurationConnection_);
        menu_->removeEventFilter(this);
        releaseFrame();
    }

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched != menu_) {
            return QObject::eventFilter(watched, event);
        }
        const auto type = event->type();
        if (type != QEvent::Show && type != QEvent::Hide &&
            ((type != QEvent::Resize && type != QEvent::DevicePixelRatioChange) || !controller_ ||
             !attached_)) {
            return QObject::eventFilter(watched, event);
        }
        const QPointer<TrayMenuSkinBinding> lifetime(this);
        const QPointer<QObject> watchedLifetime(watched);
        switch (event->type()) {
        case QEvent::Show:
            syncVisibility(true);
            break;
        case QEvent::Hide:
            releaseFrame();
            break;
        case QEvent::Resize:
        case QEvent::DevicePixelRatioChange:
            if (controller_ && attached_) {
                controller_->setViewport(menu_, menu_->size(), menu_->devicePixelRatioF(),
                                         event->type() == QEvent::DevicePixelRatioChange);
            }
            break;
        default:
            break;
        }
        return !lifetime || !watchedLifetime ? true : QObject::eventFilter(watched, event);
    }

  private:
    void connectConfiguration() {
        auto& appStorage = storage::ApplicationStorage::instance();
        if (!appStorage.isInitialized()) {
            return;
        }
        auto* configuration = &appStorage.configuration();
        if (configuration_ == configuration) {
            return;
        }
        QObject::disconnect(configurationConnection_);
        configuration_ = configuration;
        configurationConnection_ =
            QObject::connect(configuration, &storage::ConfigurationStore::valueChanged, this,
                             [this](const QString& key) {
                                 if (key == QStringLiteral("interface/tray_menu_skin_path") ||
                                     key == QStringLiteral("interface/skin_opacity")) {
                                     syncVisibility();
                                 }
                             });
    }

    void releaseFrame() {
        const auto controller = controller_;
        auto* menu = menu_;
        const bool attached = attached_;
        if (controller)
            QObject::disconnect(controller, nullptr, this, nullptr);
        attached_ = false;
        controller_.clear();
        menu->resetBackgroundFrame();
        if (controller && attached)
            controller->detach(menu);
    }

    void syncVisibility(bool showing = false) {
        connectConfiguration();
        if (menu_->nativeMenuEnabled() || (!showing && !menu_->isVisible()) ||
            !storage::ApplicationStorage::instance().isInitialized() || !configuration_ ||
            configuration_->value(QStringLiteral("interface/skin_opacity")).toInt(100) <= 0 ||
            configuration_->value(QStringLiteral("interface/tray_menu_skin_path"))
                .toString()
                .isEmpty()) {
            releaseFrame();
            return;
        }
        if (!controller_) {
            attached_ = false;
            controller_ = &MainWindowSkinController::instance();
            QObject::connect(controller_, &MainWindowSkinController::viewFrameChanged, this,
                             [this](QObject* view) {
                                 if (view == menu_ && attached_) {
                                     syncFrame();
                                 }
                             });
            QObject::connect(controller_, &MainWindowSkinController::appearanceChanged, this,
                             [this]() {
                                 if (attached_) {
                                     syncFrame();
                                 }
                             });
        }
        if (!attached_) {
            attached_ = true;
            const QPointer<TrayMenuSkinBinding> lifetime(this);
            controller_->attach(menu_, SkinSurface::TrayMenu, menu_->size(),
                                menu_->devicePixelRatioF());
            if (!lifetime) {
                return;
            }
        }
        syncFrame();
    }

    void syncFrame() {
        if (!controller_) {
            attached_ = false;
            menu_->resetBackgroundFrame();
            return;
        }
        menu_->setBackgroundFrame({controller_->pixmap(menu_),
                                   controller_->normalizedPlacement(menu_), controller_->opacity(),
                                   controller_->maskOpacity()});
    }

    adqt::widgets::AdContextMenu* menu_;
    QPointer<MainWindowSkinController> controller_;
    QPointer<storage::ConfigurationStore> configuration_;
    QMetaObject::Connection configurationConnection_;
    bool attached_ = false;
};

} // namespace

class SystemTrayController::Impl {
  public:
    Impl(SystemTrayController& owner, const settings::TrayCommandManifest& sourceManifest,
         PinnedWindowGroupManager* groupManager)
        : q(owner), trayIcon(new QSystemTrayIcon(&owner)), manifest(sourceManifest),
          groups(manifest.groups), groupManager(groupManager) {
        if (this->groupManager == nullptr) {
            ownedGroupManager = std::make_unique<PinnedWindowGroupManager>();
            this->groupManager = ownedGroupManager.get();
        }
        q.setObjectName(QStringLiteral("systemTrayController"));
        trayIcon->setObjectName(QStringLiteral("snowShotSystemTrayIcon"));
        trayIcon->setToolTip(app::edition::productName());
#ifdef Q_OS_MACOS
        notifications = std::make_unique<platform::macos::SystemNotificationService>(&q);
        using NotificationService = platform::macos::SystemNotificationService;
        QObject::connect(notifications.get(), &NotificationService::activated, &q,
                         [this](NotificationService::Action action, const QString& path) {
                             if (action == NotificationService::Action::OpenAbout)
                                 activateMessage(BalloonKind::Update, {});
                             else if (action == NotificationService::Action::OpenRecording)
                                 activateMessage(BalloonKind::RecordingExport, path);
                         });
        platform::SystemNotificationDelivery delivery =
            [native = notifications.get()](const platform::SystemNotificationRequest& request,
                                           platform::SystemNotificationCompletion completed) {
                native->show(request, std::move(completed));
            };
#else
        const QPointer<QSystemTrayIcon> trayGuard(trayIcon);
        platform::SystemNotificationDelivery delivery =
            [trayGuard](const platform::SystemNotificationRequest& request,
                        platform::SystemNotificationCompletion completed) {
                if (!trayGuard || !trayGuard->isVisible() ||
                    !QSystemTrayIcon::isSystemTrayAvailable() ||
                    !QSystemTrayIcon::supportsMessages()) {
                    completed({platform::SystemNotificationResult::Status::Unavailable,
                               QStringLiteral("System tray notifications are unavailable.")});
                    return;
                }
                const auto icon =
                    request.severity == platform::SystemNotificationSeverity::Error
                        ? QSystemTrayIcon::Critical
                    : request.severity == platform::SystemNotificationSeverity::Warning
                        ? QSystemTrayIcon::Warning
                        : QSystemTrayIcon::Information;
                trayGuard->showMessage(request.title, request.body, icon);
                completed({});
            };
#endif
        notificationDelivery =
            std::make_unique<SystemNotificationController>(std::move(delivery), &q);
        QObject::connect(notificationDelivery.get(),
                         &SystemNotificationController::deliveryFinished, &q,
                         &SystemTrayController::notificationDeliveryFinished);
        updateIcon();

        setMenuOptions({});

        // Cocoa opens an attached menu on left-click too. Handle Context explicitly there.
        QObject::connect(trayIcon, &QSystemTrayIcon::activated, &q,
                         [this](QSystemTrayIcon::ActivationReason reason) {
#ifdef Q_OS_MACOS
                             // AppKit/Qt emits another activation when our attached menu starts
                             // tracking. It is presentation, not another user click.
                             if (trayIcon->contextMenu()) {
                                 return;
                             }
#endif
                             if (reason == QSystemTrayIcon::Trigger) {
                                 dispatchClickAction(leftClickAction);
                             } else if (reason == QSystemTrayIcon::MiddleClick) {
                                 dispatchClickAction(middleClickAction);
                             } else if (reason == QSystemTrayIcon::Context) {
                                 if (menu && menu->isPopupVisible())
                                     return;
                                 auto* popup = createMenu();
#ifdef Q_OS_MACOS
                                 platform::macos::showSystemTrayMenu(trayIcon, popup);
#else
                                 popup->popupAt(
                                     systemTrayMenuPosition(trayIcon->geometry(), QCursor::pos()));
#endif
                             }
                         });
#ifndef Q_OS_MACOS
        QObject::connect(trayIcon, &QSystemTrayIcon::messageClicked, &q,
                         [this]() { activateMessage(lastBalloonKind, lastBalloonFilePath); });
#endif
        QObject::connect(&LanguageManager::instance(), &LanguageManager::languageChanged, &q,
                         [this](const QString&, const QLocale&) { retranslateUi(); });
        QObject::connect(&shortcuts::ShortcutDisplayService::instance(),
                         &shortcuts::ShortcutDisplayService::displayChanged, &q,
                         [this]() { retranslateUi(); });
        QObject::connect(&adqt::theme::ThemeManager::instance(),
                         &adqt::theme::ThemeManager::themeChanged, &q, [this]() {
                             const bool nextDarkTheme =
                                 adqt::theme::ThemeManager::instance().config().scheme ==
                                 adqt::theme::ThemeScheme::Dark;
                             if (darkTheme != nextDarkTheme) {
                                 darkTheme = nextDarkTheme;
                                 updateIcon();
                             }
                         });
        connectGroupManagerSignals();
    }

    ~Impl() {
        trayIcon->hide();
        trayIcon->setContextMenu(nullptr);
        for (const auto& popup : menus)
            delete popup.data();
    }

    adqt::widgets::AdContextMenu* createMenu() {
        if (menu)
            menu->dismissPopup();
        menu = new adqt::widgets::AdContextMenu;
        menus.removeIf([](const auto& popup) { return popup.isNull(); });
        menus.append(menu);
        menu->setDeleteOnHide();
        menu->setObjectName(QStringLiteral("systemTrayMenu"));
        menu->setFixedWidth(256);
        adqt::widgets::AdContextMenu::ComponentTokens menuTokens = menu->componentTokens();
        menuTokens.borderRadius = 12;
        menuTokens.itemBorderRadius = 7;
        menuTokens.itemHeight = 32;
        menuTokens.menuPadding = 4;
        menuTokens.horizontalPadding = 8;
        menuTokens.iconSize = 14;
        menuTokens.iconTextGap = 8;
        menuTokens.shortcutGap = 6;
        menuTokens.trailingColumnGap = 4;
        menuTokens.minimumWidth = 256;
        menu->setComponentTokens(menuTokens);
        new TrayMenuSkinBinding(menu);
        actions.clear();
        checkableQuickActions.clear();
        separatorsBeforeGroup.clear();
        buildMenu();
        retranslateUi();
        setMenuOptions(menuOptions);
        return menu;
    }

    void dispatchClickAction(const QString& action) {
        if (action == QStringLiteral("none")) {
            return;
        }
        if (action == QStringLiteral("show_main_window")) {
            emit q.showMainWindowRequested();
        } else if (action == QStringLiteral("screenshot_copy")) {
            emit q.quickActionRequested(GlobalShortcutAction::ScreenshotCopy);
        } else if (action == QStringLiteral("screenshot_fixed")) {
            emit q.quickActionRequested(GlobalShortcutAction::ScreenshotPinToScreen);
        } else if (action == QStringLiteral("pin_clipboard_content")) {
            emit q.quickActionRequested(GlobalShortcutAction::PinClipboardContent);
        } else if (action == QStringLiteral("restore_last_closed_windows")) {
            emit q.quickActionRequested(GlobalShortcutAction::RestoreLastClosedWindows);
        } else if (action == QStringLiteral("hide_show_all_windows")) {
            emit q.quickActionRequested(GlobalShortcutAction::HideShowAllWindows);
        } else if (action == QStringLiteral("open_capture_history")) {
            emit q.quickActionRequested(GlobalShortcutAction::OpenCaptureHistory);
        } else if (action == QStringLiteral("open_pin_to_screen_management")) {
            emit q.quickActionRequested(GlobalShortcutAction::OpenPinToScreenManagement);
        } else if (action == QStringLiteral("open_function_settings")) {
            emit q.openFunctionSettingsRequested();
        } else {
            emit q.screenshotRequested();
        }
    }

    void activateMessage(BalloonKind kind, const QString& filePath) {
#ifndef Q_OS_MACOS
        if (!enabled)
            return;
#endif
        if (kind == BalloonKind::Update) {
            emit q.openAboutRequested();
        } else if (kind == BalloonKind::RecordingExport) {
            const QString path = filePath;
            emit q.openRecordingFileRequested(path);
        }
    }

    void showBalloon(const QString& title, const QString& message,
                     QSystemTrayIcon::MessageIcon icon, BalloonKind kind,
                     const QString& filePath = {}) {
        // Tray visibility governs only the icon/menu. macOS delivery and the actions
        // of already delivered notifications have their own lifetime and payloads.
#ifndef Q_OS_MACOS
        if (enabled) {
#endif
            lastBalloonKind = kind;
            lastBalloonFilePath = filePath;
            trayIcon->setProperty("lastBalloonTitle", title);
            trayIcon->setProperty("lastBalloonMessage", message);
            trayIcon->setProperty("lastBalloonIcon", static_cast<int>(icon));
#ifndef Q_OS_MACOS
        }
#endif
        using Action = platform::SystemNotificationAction;
        const Action action = kind == BalloonKind::Update            ? Action::OpenAbout
                              : kind == BalloonKind::RecordingExport ? Action::OpenRecording
                                                                     : Action::None;
        const auto severity =
            icon == QSystemTrayIcon::Critical  ? platform::SystemNotificationSeverity::Error
            : icon == QSystemTrayIcon::Warning ? platform::SystemNotificationSeverity::Warning
                                               : platform::SystemNotificationSeverity::Information;
        notificationDelivery->show({title, message, severity, action, filePath});
    }

    void buildMenu() {
        auto* headerAction = new QWidgetAction(menu);
        auto* headerWidget = new TrayQuickHeaderWidget(
            [this]() { emit q.screenshotRequested(); },
            [this]() { emit q.quickActionRequested(GlobalShortcutAction::ScreenshotPinToScreen); },
            [this]() { emit q.quickActionRequested(GlobalShortcutAction::ScreenRecord); },
            [this]() { emit q.quickActionRequested(GlobalShortcutAction::ScreenshotOcr); },
            [this]() { emit q.quickActionRequested(GlobalShortcutAction::ScreenshotTranslation); },
            [this]() { emit q.openFunctionSettingsRequested(); },
            [popup = QPointer<adqt::widgets::AdContextMenu>(menu)]() {
                if (popup != nullptr) {
                    popup->dismissPopup();
                }
            },
            menu);
        headerAction->setDefaultWidget(headerWidget);
        menu->addAction(headerAction);
        menu->addSeparator();

        separatorsBeforeGroup.resize(groups.size());
        QString windowGroupingOptionId;
        for (int groupIndex = 0; groupIndex < groups.size(); ++groupIndex) {
            const settings::SettingsTrayMenuGroupDefinition& group = groups.at(groupIndex);
            if (groupIndex > 0) {
                QAction* separator = menu->addSeparator();
                separator->setObjectName(QStringLiteral("trayMenuSeparator-%1").arg(group.id));
                separatorsBeforeGroup[groupIndex] = separator;
            }
            for (const settings::SettingsTrayMenuOptionDefinition& option : group.options) {
                if (option.kind == settings::SettingsTrayMenuOptionKind::WindowGrouping) {
                    // The window group submenu created below stands in for this
                    // option, so it must not spawn a second menu action.
                    windowGroupingOptionId = option.id;
                    continue;
                }
                const adqt::icons::IconRef icon =
                    option.iconFactory ? option.iconFactory() : adqt::icons::IconRef{};
                QAction* action = menu->addItem(QString(), icon);
                action->setObjectName(
                    settings::generatedObjectName(QStringLiteral("tray-menu-action"), option.id));
                action->setData(option.id);
                actions.insert(option.id, action);
                switch (option.kind) {
                case settings::SettingsTrayMenuOptionKind::QuickAction:
                    QObject::connect(action, &QAction::triggered, &q,
                                     [this, shortcutAction = option.shortcutAction]() {
                                         emit q.quickActionRequested(shortcutAction);
                                     });
                    if (option.checkable) {
                        // The checkmark is a view of owner state; nothing
                        // listens to toggled() here.
                        action->setCheckable(true);
                        action->setChecked(checkedQuickActions.value(option.shortcutAction));
                        checkableQuickActions.insert(option.shortcutAction, action);
                    }
                    break;
                case settings::SettingsTrayMenuOptionKind::ShowMainWindow:
                    QObject::connect(action, &QAction::triggered, &q,
                                     &SystemTrayController::showMainWindowRequested);
                    break;
                case settings::SettingsTrayMenuOptionKind::RestartApp:
                    QObject::connect(action, &QAction::triggered, &q,
                                     &SystemTrayController::restartRequested);
                    break;
                case settings::SettingsTrayMenuOptionKind::Exit:
                    menu->setActionDanger(action);
                    QObject::connect(action, &QAction::triggered, &q,
                                     &SystemTrayController::exitRequested);
                    break;
                case settings::SettingsTrayMenuOptionKind::WindowGrouping:
                    break;
                }
            }
        }
        QAction* showMainWindow = actions.value(QStringLiteral("tray.show-main-window"));
        groupMenuAction = menu->addLazySubMenu(
            QString(),
            [this](auto* popup) {
                groupMenu = popup;
                popup->setObjectName(QStringLiteral("systemTrayWindowGroupMenu"));
                popup->setMinimumWidth(300);
                new TrayMenuSkinBinding(popup);
                rebuildGroupMenu();
            },
            custom_outlined_icons::Group());
        groupMenuAction->setObjectName(QStringLiteral("systemTrayWindowGroupAction"));
        if (!windowGroupingOptionId.isEmpty()) {
            groupMenuAction->setData(windowGroupingOptionId);
            actions.insert(windowGroupingOptionId, groupMenuAction);
        }
        if (showMainWindow != nullptr)
            menu->insertAction(showMainWindow, groupMenuAction);
        updateGroupMenuTitle();
    }

    void updateGroupMenuTitle() {
        if (groupMenuAction)
            groupMenuAction->setText(
                QCoreApplication::translate("SystemTrayController", "Window group: %1")
                    .arg(groupManager->displayName(groupManager->activeGroupId())));
    }

    void requestGroupMenuRefresh() {
        updateGroupMenuTitle();
        if (groupMenu && groupMenu->isPopupVisible() && !groupMenu->isRetiring())
            rebuildGroupMenu();
    }

    void rebuildGroupMenu() {
        if (groupMenu == nullptr || groupManager == nullptr) {
            return;
        }
        groupMenu->clear();
        updateGroupMenuTitle();
        const auto currentGroups = groupManager->displaySnapshot();
        bool hasDeletableEmptyGroups = false;
        for (const auto& group : currentGroups) {
            const auto counts = group.counts;
            hasDeletableEmptyGroups =
                hasDeletableEmptyGroups ||
                (group.id != QStringLiteral("default") && counts.nonIgnored == 0);
            QAction* action = groupMenu->addItem(group.name);
            groupMenu->setActionBadge(
                action, QStringLiteral("%1/%2").arg(counts.nonIgnored).arg(counts.total));
            action->setObjectName(QStringLiteral("systemTrayGroupAction-%1").arg(group.id));
            action->setData(group.id);
            action->setCheckable(true);
            action->setChecked(group.id == groupManager->activeGroupId());
            QObject::connect(action, &QAction::triggered, &q,
                             [this, id = group.id]() { groupManager->setActiveGroup(id); });
        }
        groupMenu->addSeparator();
        QAction* newGroup =
            groupMenu->addItem(QCoreApplication::translate("SystemTrayController", "New group"),
                               outlined_icons::FolderAdd());
        newGroup->setObjectName(QStringLiteral("systemTrayNewGroupAction"));
        QObject::connect(newGroup, &QAction::triggered, &q,
                         [this]() { groupManager->openCreateGroupModal(nullptr); });
        QAction* deleteEmpty = groupMenu->addItem(
            QCoreApplication::translate("SystemTrayController", "Delete empty groups"),
            outlined_icons::Clear());
        deleteEmpty->setObjectName(QStringLiteral("systemTrayDeleteEmptyGroupsAction"));
        deleteEmpty->setEnabled(hasDeletableEmptyGroups);
        QObject::connect(deleteEmpty, &QAction::triggered, &q,
                         [this]() { groupManager->openDeleteEmptyGroupsConfirmation(nullptr); });

        auto* deleteSpecified = groupMenu->addLazySubMenu(
            QCoreApplication::translate("SystemTrayController", "Delete specified group"),
            [this](auto* popup) {
                popup->setObjectName(QStringLiteral("systemTrayDeleteSpecifiedGroupMenu"));
                popup->setMinimumWidth(300);
                new TrayMenuSkinBinding(popup);
                for (const auto& group : groupManager->displaySnapshot()) {
                    const auto counts = group.counts;
                    QAction* action = popup->addItem(group.name);
                    popup->setActionBadge(
                        action, QStringLiteral("%1/%2").arg(counts.nonIgnored).arg(counts.total));
                    action->setObjectName(
                        QStringLiteral("systemTrayDeleteSpecifiedGroupAction-%1").arg(group.id));
                    action->setData(group.id);
                    QObject::connect(action, &QAction::triggered, &q, [this, id = group.id]() {
                        groupManager->openDeleteSpecifiedGroupConfirmation(id, nullptr);
                    });
                }
            },
            custom_outlined_icons::Delete());
        deleteSpecified->setObjectName(QStringLiteral("systemTrayDeleteSpecifiedGroupAction"));
    }

    void connectGroupManagerSignals() {
        if (groupManager == nullptr) {
            return;
        }
        QObject::disconnect(groupManager, nullptr, &q, nullptr);
        QObject::connect(groupManager, &PinnedWindowGroupManager::groupsChanged, &q,
                         [this]() { requestGroupMenuRefresh(); });
        QObject::connect(groupManager, &PinnedWindowGroupManager::activeGroupChanged, &q,
                         [this](const QString&) { requestGroupMenuRefresh(); });
    }

    void retranslateUi() {
        if (app::edition::isMini)
            trayIcon->setToolTip(app::edition::productName());
        for (const settings::SettingsTrayMenuGroupDefinition& group : groups) {
            for (const settings::SettingsTrayMenuOptionDefinition& option : group.options) {
                if (QAction* action = actions.value(option.id)) {
                    const QString label =
                        option.kind == settings::SettingsTrayMenuOptionKind::QuickAction
                            ? manifest.shortcutActionTitle(option.shortcutAction,
                                                           screenshotDelaySeconds)
                            : option.label.translated();
                    Q_ASSERT(!label.isEmpty());
                    QString shortcut;
                    if (option.kind == settings::SettingsTrayMenuOptionKind::QuickAction) {
                        const auto bindings = shortcutBindings.value(option.shortcutAction);
                        if (!bindings.isEmpty()) {
                            shortcut = snow_shot::presentation::formatShortcutDisplayText(
                                bindings.constFirst());
                        }
                    }
                    action->setText(label);
                    action->setToolTip(shortcut.isEmpty() ? label
                                                        : QStringLiteral("%1 (%2)").arg(label, shortcut));
                }
            }
        }
        requestGroupMenuRefresh();
    }

    void setMenuOptions(const QStringList& options) {
        const QSet<QString> requested(options.cbegin(), options.cend());
        const QString mouseToggleId = QStringLiteral("quick.toggle-global-mouse");
        const bool mouseToggleWasVisible = menuOptions.contains(mouseToggleId);
        QStringList normalized;
        QVector<bool> visibleGroups(groups.size(), false);
        bool toggleVisible = false;
        for (int groupIndex = 0; groupIndex < groups.size(); ++groupIndex) {
            for (const settings::SettingsTrayMenuOptionDefinition& option :
                 groups.at(groupIndex).options) {
                QAction* action = actions.value(option.id).data();
                const bool visible =
                    requested.contains(option.id)
#if SNAPX_ENABLE_EXTENDED_FEATURES
                    && (option.shortcutAction != GlobalShortcutAction::TranslateSelectedText ||
                        snow_shot::storage::ExtendedFeaturesSettings().translationPageEnabled())
#endif
                    ;
                if (option.shortcutAction == GlobalShortcutAction::ToggleGlobalShortcuts)
                    toggleVisible = visible;
                if (action != nullptr) {
                    action->setVisible(visible);
                }
                if (visible) {
                    normalized.push_back(option.id);
                    visibleGroups[groupIndex] = true;
                }
            }
        }
        menuOptions = normalized;

        bool priorGroupVisible = visibleGroups.value(0, false);
        for (int groupIndex = 1; groupIndex < groups.size(); ++groupIndex) {
            if (QAction* separator = separatorsBeforeGroup.value(groupIndex)) {
                separator->setVisible(priorGroupVisible && visibleGroups.at(groupIndex));
            }
            priorGroupVisible = priorGroupVisible || visibleGroups.at(groupIndex);
        }

        const auto clearManualPause = [this](GlobalShortcutAction toggle) {
            if (!checkedQuickActions.value(toggle))
                return;
            checkedQuickActions.insert(toggle, false);
            if (auto* action = checkableQuickActions.value(toggle).data())
                action->setChecked(false);
            emit q.quickActionRequested(toggle);
        };
        if (mouseToggleWasVisible && !normalized.contains(mouseToggleId))
            clearManualPause(GlobalShortcutAction::ToggleGlobalMouse);
        if (!toggleVisible)
            clearManualPause(GlobalShortcutAction::ToggleGlobalShortcuts);
    }

    void updateIcon() {
        const bool dedicatedDarkIcon =
            darkTheme && darkIconSelection != QString::fromLatin1(DEFAULT_DARK_TRAY_ICON);
        const QString selection = dedicatedDarkIcon ? darkIconSelection : iconSelection;
        // Selecting dedicated bundled artwork also opts out of the regular custom image.
        QString path = dedicatedDarkIcon ? QString() : customIconPath;
        if (darkTheme && !darkCustomIconPath.trimmed().isEmpty()) {
            path = darkCustomIconPath;
        }
        QIcon icon = iconCache.load(path);
        QString resolvedSource = path;
        if (icon.isNull()) {
            resolvedSource = bundledIconResource(selection);
            icon = QIcon(resolvedSource);
        }
        if (icon.isNull()) {
            resolvedSource = QStringLiteral("application-window-icon");
            icon = QApplication::windowIcon();
        }
        if (icon.isNull()) {
            resolvedSource = QCoreApplication::applicationFilePath();
            icon = QIcon(QCoreApplication::applicationFilePath());
        }
#ifdef Q_OS_MACOS
        const bool templateIcon = useSystemIconColor;
#else
        constexpr bool templateIcon = false;
#endif
        if (globalShortcutsDisabled || focusedFullscreenSuppressionActive) {
            icon = withShortcutsDisabledBadge(icon, templateIcon);
        }
        icon.setIsMask(templateIcon);
        trayIcon->setIcon(icon);
        emit q.trayIconChanged(icon);
        trayIcon->setProperty("resolvedIconSource", resolvedSource);
        trayIcon->setProperty("customIconCacheHits",
                              QVariant::fromValue<qulonglong>(iconCache.hitCount()));
        trayIcon->setProperty("customIconCacheMisses",
                              QVariant::fromValue<qulonglong>(iconCache.missCount()));
        trayIcon->setProperty("customIconDecodeCount",
                              QVariant::fromValue<qulonglong>(iconCache.decodeCount()));
        trayIcon->setProperty("customIconSourcePixelSize", iconCache.sourcePixelSize());
        trayIcon->setProperty("customIconDecodedPixelSize", iconCache.decodedPixelSize());
    }

    SystemTrayController& q;
    QPointer<adqt::widgets::AdContextMenu> menu;
    QList<QPointer<adqt::widgets::AdContextMenu>> menus;
    QSystemTrayIcon* trayIcon = nullptr;
#ifdef Q_OS_MACOS
    std::unique_ptr<platform::macos::SystemNotificationService> notifications;
#endif
    std::unique_ptr<SystemNotificationController> notificationDelivery;
    settings::TrayCommandManifest manifest;
    QVector<settings::SettingsTrayMenuGroupDefinition> groups;
    std::unique_ptr<PinnedWindowGroupManager> ownedGroupManager;
    PinnedWindowGroupManager* groupManager = nullptr;
    QPointer<adqt::widgets::AdContextMenu> groupMenu;
    QPointer<QAction> groupMenuAction;
    QHash<QString, QPointer<QAction>> actions;
    QHash<GlobalShortcutAction, shortcuts::ShortcutBindingList> shortcutBindings;
    QHash<GlobalShortcutAction, QPointer<QAction>> checkableQuickActions;
    QHash<GlobalShortcutAction, bool> checkedQuickActions;
    QVector<QPointer<QAction>> separatorsBeforeGroup;
    TrayImageCache iconCache;
    QStringList menuOptions;
    QString iconSelection = QString::fromLatin1(DEFAULT_TRAY_ICON);
    QString customIconPath;
    QString darkIconSelection = QString::fromLatin1(DEFAULT_DARK_TRAY_ICON);
    QString darkCustomIconPath;
    QString leftClickAction = QString::fromLatin1(DEFAULT_LEFT_CLICK_ACTION);
    QString middleClickAction = QString::fromLatin1(DEFAULT_MIDDLE_CLICK_ACTION);
    int screenshotDelaySeconds = 3;
    BalloonKind lastBalloonKind = BalloonKind::None;
    QString lastBalloonFilePath;
    bool enabled = true;
    bool useSystemIconColor = false;
    bool darkTheme =
        adqt::theme::ThemeManager::instance().config().scheme == adqt::theme::ThemeScheme::Dark;
    bool globalShortcutsDisabled = false;
    bool focusedFullscreenSuppressionActive = false;
};

SystemTrayController::SystemTrayController(QObject* parent)
    : SystemTrayController(settings::builtInTrayCommandManifest(), nullptr, parent) {}

SystemTrayController::SystemTrayController(const settings::TrayCommandManifest& manifest,
                                           QObject* parent)
    : SystemTrayController(manifest, nullptr, parent) {}

SystemTrayController::SystemTrayController(const settings::TrayCommandManifest& manifest,
                                           std::nullptr_t)
    : SystemTrayController(manifest, static_cast<QObject*>(nullptr)) {}

SystemTrayController::SystemTrayController(const settings::TrayCommandManifest& manifest,
                                           PinnedWindowGroupManager* groupManager, QObject* parent)
    : QObject(parent), m_impl(std::make_unique<Impl>(*this, manifest, groupManager)) {}

SystemTrayController::~SystemTrayController() = default;

adqt::widgets::AdContextMenu* SystemTrayController::createContextMenu() {
    if (m_impl->menu && m_impl->menu->isPopupVisible())
        return m_impl->menu;
    return m_impl->createMenu();
}

void SystemTrayController::setGroupManager(PinnedWindowGroupManager* groupManager) {
    if (groupManager == nullptr) {
        return;
    }
    if (m_impl->groupManager == groupManager) {
        return;
    }
    if (m_impl->groupManager != nullptr) {
        QObject::disconnect(m_impl->groupManager, nullptr, this, nullptr);
    }
    m_impl->ownedGroupManager.reset();
    m_impl->groupManager = groupManager;
    m_impl->connectGroupManagerSignals();
    m_impl->requestGroupMenuRefresh();
}

void SystemTrayController::show() {
    if (!m_impl->enabled) {
        m_impl->trayIcon->hide();
        return;
    }
    m_impl->updateIcon();
    m_impl->trayIcon->show();
}

void SystemTrayController::hide() {
    if (m_impl->menu)
        m_impl->menu->dismissPopup();
    m_impl->trayIcon->hide();
}

void SystemTrayController::showCaptureMessage(const QString& message, bool warning) {
    m_impl->showBalloon(tr("Capture"), message,
                        warning ? QSystemTrayIcon::Warning : QSystemTrayIcon::Critical,
                        BalloonKind::Capture);
}

void SystemTrayController::showWarningMessage(const QString& title, const QString& message) {
    m_impl->showBalloon(title, message, QSystemTrayIcon::Warning, BalloonKind::Warning);
}

void SystemTrayController::showUpdateMessage(const QString& message) {
    m_impl->showBalloon(tr("Update"), message, QSystemTrayIcon::Information, BalloonKind::Update);
}

void SystemTrayController::showRecordingExportMessage(const QString& path) {
    if (path.isEmpty())
        return;
    const QString absolutePath = QFileInfo(path).absoluteFilePath();
    m_impl->showBalloon(tr("Video export completed"), QDir::toNativeSeparators(absolutePath),
                        QSystemTrayIcon::Information, BalloonKind::RecordingExport, absolutePath);
}

void SystemTrayController::setEnabled(bool enabled) {
    if (m_impl->enabled == enabled) {
        return;
    }
    m_impl->enabled = enabled;
    if (enabled) {
        show();
    } else {
        hide();
    }
}

bool SystemTrayController::isEnabled() const {
    return m_impl->enabled;
}

QIcon SystemTrayController::currentIcon() const {
    return m_impl && m_impl->trayIcon ? m_impl->trayIcon->icon() : QIcon();
}

void SystemTrayController::setUseSystemIconColor(bool enabled) {
    if (m_impl->useSystemIconColor == enabled) {
        return;
    }
    m_impl->useSystemIconColor = enabled;
    m_impl->updateIcon();
}

bool SystemTrayController::useSystemIconColor() const {
    return m_impl->useSystemIconColor;
}

void SystemTrayController::setIconSelection(const QString& selection) {
    const QString normalized = normalizedIconSelection(selection);
    if (m_impl->iconSelection == normalized) {
        return;
    }
    m_impl->iconSelection = normalized;
    m_impl->updateIcon();
}

QString SystemTrayController::iconSelection() const {
    return m_impl->iconSelection;
}

void SystemTrayController::setCustomIconPath(const QString& path) {
    if (m_impl->customIconPath == path) {
        return;
    }
    m_impl->customIconPath = path;
    m_impl->updateIcon();
}

QString SystemTrayController::customIconPath() const {
    return m_impl->customIconPath;
}

void SystemTrayController::setDarkIconSelection(const QString& selection) {
    const QString normalized = bundledIconResources().contains(selection)
                                   ? selection
                                   : QString::fromLatin1(DEFAULT_DARK_TRAY_ICON);
    if (m_impl->darkIconSelection == normalized) {
        return;
    }
    m_impl->darkIconSelection = normalized;
    m_impl->updateIcon();
}

QString SystemTrayController::darkIconSelection() const {
    return m_impl->darkIconSelection;
}

void SystemTrayController::setDarkCustomIconPath(const QString& path) {
    if (m_impl->darkCustomIconPath == path) {
        return;
    }
    m_impl->darkCustomIconPath = path;
    m_impl->updateIcon();
}

QString SystemTrayController::darkCustomIconPath() const {
    return m_impl->darkCustomIconPath;
}

void SystemTrayController::setLeftClickAction(const QString& action) {
    m_impl->leftClickAction = normalizedClickAction(action, DEFAULT_LEFT_CLICK_ACTION);
}

QString SystemTrayController::leftClickAction() const {
    return m_impl->leftClickAction;
}

void SystemTrayController::setMiddleClickAction(const QString& action) {
    m_impl->middleClickAction = normalizedClickAction(action, DEFAULT_MIDDLE_CLICK_ACTION);
}

QString SystemTrayController::middleClickAction() const {
    return m_impl->middleClickAction;
}

void SystemTrayController::setScreenshotDelaySeconds(int seconds) {
    const int normalized = std::clamp(seconds, 1, 10);
    if (m_impl->screenshotDelaySeconds == normalized) {
        return;
    }
    m_impl->screenshotDelaySeconds = normalized;
    m_impl->retranslateUi();
}

int SystemTrayController::screenshotDelaySeconds() const {
    return m_impl->screenshotDelaySeconds;
}

void SystemTrayController::setGlobalShortcuts(GlobalShortcutAction action,
                                              const shortcuts::ShortcutBindingList& shortcuts) {
    if (m_impl->shortcutBindings.value(action) == shortcuts) {
        return;
    }
    if (shortcuts.isEmpty()) {
        m_impl->shortcutBindings.remove(action);
    } else {
        m_impl->shortcutBindings.insert(action, shortcuts);
    }
    m_impl->retranslateUi();
}

void SystemTrayController::setMenuOptions(const QStringList& options) {
    m_impl->setMenuOptions(options);
}

QStringList SystemTrayController::menuOptions() const {
    return m_impl->menuOptions;
}

void SystemTrayController::setQuickActionChecked(GlobalShortcutAction action, bool checked) {
    if (action == GlobalShortcutAction::ToggleGlobalShortcuts &&
        m_impl->globalShortcutsDisabled != checked) {
        m_impl->globalShortcutsDisabled = checked;
        m_impl->updateIcon();
    }
    m_impl->checkedQuickActions.insert(action, checked);
    // Pure view update: owners announce changes; the checkmark only mirrors
    // them, so this must not dispatch anything.
    if (QAction* trayAction = m_impl->checkableQuickActions.value(action)) {
        trayAction->setChecked(checked);
    }
}

void SystemTrayController::setFocusedFullscreenSuppressionActive(bool active) {
    if (m_impl->focusedFullscreenSuppressionActive == active) {
        return;
    }
    m_impl->focusedFullscreenSuppressionActive = active;
    m_impl->updateIcon();
}
} // namespace snow_shot::presentation

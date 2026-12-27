#include "snapx/presentation/components/standaloneeverythingsearchwindow.h"

#include "snapx/platform/windows/everythingsearchclient.h"
#include "snapx/presentation/languagemanager.h"
#include "snapx/presentation/styles/thememanager.h"
#include "snapx/shortcuts/mathexpressionevaluator.h"

#include "antd_icons.h"
#include "icon_renderer.h"
#include "widgets/button.h"
#include "widgets/context_menu.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QClipboard>
#include <QCursor>
#include <QDesktopServices>
#include <QDir>
#include <QEvent>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QFontMetrics>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHash>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>
#include <QSet>
#include <QStyledItemDelegate>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>

#ifdef Q_OS_WIN
#include <dwmapi.h>
#include <qt_windows.h>
#include <shlobj.h>
#endif

namespace snow_shot::presentation {
namespace {
namespace outlined_icons = adqt::icons::antd::outlined;

constexpr int kPopupWidth = 680;
constexpr int kShadowMargin = 8;
constexpr int kSearchRowHeight = 54;
constexpr int kSubBarHeight = 36;
constexpr int kCalcCardHeight = 62;
constexpr int kFooterHeight = 34;
constexpr int kResultRowHeight = 52;
constexpr int kMaxResultsHeight = 340;
constexpr int kCornerRadius = 14;

enum class TypeFilter {
    All,
    File,
    Folder,
    Image,
    Doc,
};

constexpr int kRoleDirectory = Qt::UserRole + 1;
constexpr int kRoleFullPath = Qt::UserRole + 2;
constexpr int kRoleSizeText = Qt::UserRole + 3;
constexpr int kRoleTimeText = Qt::UserRole + 4;
constexpr int kRoleQueryText = Qt::UserRole + 5;
constexpr int kRoleIsFolder = Qt::UserRole + 6;

bool isChineseUi() {
    return LanguageManager::instance().currentLocale().language() == QLocale::Chinese;
}

QString uiText(const char* zhCn, const char* enUs) {
    return isChineseUi() ? QString::fromUtf8(zhCn) : QString::fromUtf8(enUs);
}

QString formatFileSize(qint64 bytes) {
    if (bytes < 0) {
        return uiText("文件夹", "Folder");
    }
    if (bytes < 1024) {
        return QStringLiteral("%1 B").arg(bytes);
    }
    if (bytes < 1024 * 1024) {
        return QStringLiteral("%1 KB").arg(static_cast<double>(bytes) / 1024.0, 0, 'f', 1);
    }
    if (bytes < 1024LL * 1024 * 1024) {
        return QStringLiteral("%1 MB").arg(static_cast<double>(bytes) / (1024.0 * 1024.0), 0, 'f', 1);
    }
    return QStringLiteral("%1 GB").arg(static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0), 0, 'f', 2);
}

QString formatModifiedTime(const QDateTime& dt) {
    if (!dt.isValid()) {
        return {};
    }
    return dt.toString(QStringLiteral("MM/dd HH:mm"));
}

bool matchesTypeFilter(const platform::windows::EverythingSearchEntry& entry, TypeFilter filter) {
    if (filter == TypeFilter::All) {
        return true;
    }
    if (filter == TypeFilter::Folder) {
        return entry.isFolder;
    }
    if (filter == TypeFilter::File) {
        return !entry.isFolder;
    }
    if (entry.isFolder) {
        return false;
    }
    const QString ext = QFileInfo(entry.name).suffix().toLower();
    if (filter == TypeFilter::Image) {
        static const QSet<QString> kImages = {
            QStringLiteral("png"),  QStringLiteral("jpg"),  QStringLiteral("jpeg"),
            QStringLiteral("gif"),  QStringLiteral("bmp"),  QStringLiteral("webp"),
            QStringLiteral("svg"),  QStringLiteral("ico"),  QStringLiteral("heic"),
            QStringLiteral("avif"), QStringLiteral("jxl"),  QStringLiteral("tiff"),
        };
        return kImages.contains(ext);
    }
    if (filter == TypeFilter::Doc) {
        static const QSet<QString> kDocs = {
            QStringLiteral("txt"),  QStringLiteral("md"),   QStringLiteral("pdf"),
            QStringLiteral("doc"),  QStringLiteral("docx"), QStringLiteral("xls"),
            QStringLiteral("xlsx"), QStringLiteral("ppt"),  QStringLiteral("pptx"),
            QStringLiteral("csv"),  QStringLiteral("json"), QStringLiteral("xml"),
            QStringLiteral("yaml"), QStringLiteral("yml"),  QStringLiteral("cpp"),
            QStringLiteral("h"),    QStringLiteral("hpp"),  QStringLiteral("c"),
            QStringLiteral("py"),   QStringLiteral("rs"),   QStringLiteral("js"),
            QStringLiteral("ts"),   QStringLiteral("html"), QStringLiteral("css"),
        };
        return kDocs.contains(ext);
    }
    return true;
}

class EverythingResultDelegate final : public QStyledItemDelegate {
  public:
    explicit EverythingResultDelegate(QObject* parent = nullptr) : QStyledItemDelegate(parent) {}

    void setScheme(const styles::ThemeColorScheme& scheme) { m_scheme = scheme; }

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override {
        return QSize(0, kResultRowHeight);
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);

        const bool selected = option.state.testFlag(QStyle::State_Selected);
        const bool hovered = option.state.testFlag(QStyle::State_MouseOver);
        const QColor primary = m_scheme.map.colorPrimary.isValid()
                                   ? m_scheme.map.colorPrimary
                                   : QColor(0x3B, 0x82, 0xF6);
        const QColor textCol = m_scheme.map.colorText.isValid()
                                   ? m_scheme.map.colorText
                                   : QColor(0x1F, 0x23, 0x28);
        const QColor mutedCol = m_scheme.map.colorTextSecondary.isValid()
                                    ? m_scheme.map.colorTextSecondary
                                    : QColor(0x64, 0x74, 0x8B);
        const QColor borderCol = m_scheme.map.colorBorderSecondary.isValid()
                                     ? m_scheme.map.colorBorderSecondary
                                     : QColor(0xE2, 0xE8, 0xF0);

        if (selected) {
            QColor bg = primary;
            bg.setAlpha(32);
            painter->fillRect(option.rect, bg);
        } else if (hovered) {
            QColor bg = m_scheme.map.colorFillTertiary.isValid() ? m_scheme.map.colorFillTertiary
                                                                 : QColor(0, 0, 0, 12);
            painter->fillRect(option.rect, bg);
        }

        QColor sep = borderCol;
        sep.setAlpha(110);
        painter->setPen(QPen(sep, 1.0));
        painter->drawLine(option.rect.left() + 16, option.rect.bottom(), option.rect.right() - 16,
                          option.rect.bottom());

        const QRect content = option.rect.adjusted(16, 6, -16, -6);
        const QIcon icon = index.data(Qt::DecorationRole).value<QIcon>();
        const QRect iconRect(content.left(), content.top() + (content.height() - 24) / 2, 24, 24);
        if (!icon.isNull()) {
            icon.paint(painter, iconRect, Qt::AlignCenter);
        }

        const QString sizeText = index.data(kRoleSizeText).toString();
        const QString timeText = index.data(kRoleTimeText).toString();
        const QString metaStr =
            timeText.isEmpty() ? sizeText : QStringLiteral("%1  ·  %2").arg(sizeText, timeText);

        QFont metaFont = option.font;
        metaFont.setPixelSize(12);
        const QFontMetrics metaFm(metaFont);
        const int openBadgeW = selected ? 44 : 0;
        const int metaW = metaFm.horizontalAdvance(metaStr);
        const int rightReserve = metaW + (openBadgeW > 0 ? openBadgeW + 10 : 0) + 12;

        const int textLeft = iconRect.right() + 12;
        const int textWidth = std::max(80, content.right() - textLeft - rightReserve);

        const QString name = index.data(Qt::DisplayRole).toString();
        const QString dir = index.data(kRoleDirectory).toString();
        const QString query = index.data(kRoleQueryText).toString();

        QFont nameFont = option.font;
        nameFont.setPixelSize(14);
        nameFont.setWeight(QFont::Normal);
        const QFontMetrics nameFm(nameFont);
        const QString elidedName = nameFm.elidedText(name, Qt::ElideRight, textWidth);

        const int nameY = content.top() + 2;
        const QRect nameRect(textLeft, nameY, textWidth, nameFm.height());
        painter->setFont(nameFont);
        if (!query.isEmpty()) {
            const int matchIdx = elidedName.indexOf(query, 0, Qt::CaseInsensitive);
            if (matchIdx >= 0) {
                const QString before = elidedName.left(matchIdx);
                const QString matched = elidedName.mid(matchIdx, query.size());
                const QString after = elidedName.mid(matchIdx + query.size());
                int x = nameRect.left();
                painter->setPen(textCol);
                painter->drawText(x, nameY + nameFm.ascent(), before);
                x += nameFm.horizontalAdvance(before);

                const int mw = nameFm.horizontalAdvance(matched);
                QColor hlBg = primary;
                hlBg.setAlpha(45);
                painter->setPen(Qt::NoPen);
                painter->setBrush(hlBg);
                painter->drawRoundedRect(QRectF(x - 1, nameY + 1, mw + 2, nameFm.height() - 2), 3, 3);

                painter->setPen(primary);
                painter->drawText(x, nameY + nameFm.ascent(), matched);
                x += mw;

                painter->setPen(textCol);
                painter->drawText(x, nameY + nameFm.ascent(), after);
            } else {
                painter->setPen(textCol);
                painter->drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter, elidedName);
            }
        } else {
            painter->setPen(textCol);
            painter->drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter, elidedName);
        }

        QFont dirFont = option.font;
        dirFont.setPixelSize(12);
        const QFontMetrics dirFm(dirFont);
        const QString elidedDir = dirFm.elidedText(dir, Qt::ElideMiddle, textWidth);
        painter->setFont(dirFont);
        painter->setPen(mutedCol);
        painter->drawText(QRect(textLeft, nameY + nameFm.height() + 1, textWidth, dirFm.height()),
                          Qt::AlignLeft | Qt::AlignVCenter, elidedDir);

        // Right metadata + active "打开" pill
        int rightX = content.right();
        if (selected) {
            const QRect pillRect(rightX - 38, content.top() + (content.height() - 22) / 2, 38, 22);
            painter->setPen(Qt::NoPen);
            painter->setBrush(primary);
            painter->drawRoundedRect(pillRect, 5, 5);
            QFont badgeFont = option.font;
            badgeFont.setPixelSize(11);
            badgeFont.setWeight(QFont::DemiBold);
            painter->setFont(badgeFont);
            painter->setPen(Qt::white);
            painter->drawText(pillRect, Qt::AlignCenter, uiText("打开", "Open"));
            rightX = pillRect.left() - 10;
        }

        painter->setFont(metaFont);
        painter->setPen(mutedCol);
        painter->drawText(QRect(rightX - metaW, content.top(), metaW, content.height()),
                          Qt::AlignRight | Qt::AlignVCenter, metaStr);

        painter->restore();
    }

  private:
    styles::ThemeColorScheme m_scheme;
};

class CalcResultCard final : public QFrame {
  public:
    explicit CalcResultCard(QWidget* parent = nullptr) : QFrame(parent) {
        setFixedHeight(kCalcCardHeight);
        setCursor(Qt::PointingHandCursor);

        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(18, 10, 18, 10);
        layout->setSpacing(10);

        m_tagLabel = new QLabel(uiText("计算", "Calc"), this);
        m_exprLabel = new QLabel(this);
        m_valueLabel = new QLabel(this);
        m_copyLabel = new QLabel(uiText("点击复制", "Click to copy"), this);

        QFont exprFont = m_exprLabel->font();
        exprFont.setFamily(QStringLiteral("Consolas"));
        exprFont.setPixelSize(15);
        m_exprLabel->setFont(exprFont);

        QFont valFont = m_valueLabel->font();
        valFont.setFamily(QStringLiteral("Consolas"));
        valFont.setPixelSize(22);
        valFont.setWeight(QFont::Bold);
        m_valueLabel->setFont(valFont);

        layout->addWidget(m_tagLabel);
        layout->addWidget(m_exprLabel);
        layout->addWidget(m_valueLabel);
        layout->addStretch(1);
        layout->addWidget(m_copyLabel);

        m_copiedTimer = new QTimer(this);
        m_copiedTimer->setSingleShot(true);
        m_copiedTimer->setInterval(1400);
        connect(m_copiedTimer, &QTimer::timeout, this, [this] {
            m_copied = false;
            updateCopyBadge();
        });
    }

    void setResult(const QString& expression, const QString& value) {
        m_value = value;
        m_copied = false;
        m_copiedTimer->stop();
        m_exprLabel->setText(QStringLiteral("%1 =").arg(expression));
        m_valueLabel->setText(value);
        updateCopyBadge();
    }

    void retranslate() {
        m_tagLabel->setText(uiText("计算", "Calc"));
        updateCopyBadge();
    }

    void copyValue() {
        if (m_value.isEmpty()) {
            return;
        }
        if (QClipboard* cb = QGuiApplication::clipboard()) {
            cb->setText(m_value);
        }
        m_copied = true;
        updateCopyBadge();
        m_copiedTimer->start();
    }

    void applyTheme(const styles::ThemeColorScheme& scheme) {
        m_scheme = scheme;
        const QColor primary = scheme.map.colorPrimary.isValid() ? scheme.map.colorPrimary
                                                                 : QColor(0x3B, 0x82, 0xF6);
        const QColor textCol = scheme.map.colorText.isValid() ? scheme.map.colorText
                                                              : QColor(0x1F, 0x23, 0x28);
        const QColor mutedCol = scheme.map.colorTextSecondary.isValid()
                                    ? scheme.map.colorTextSecondary
                                    : QColor(0x64, 0x74, 0x8B);
        QColor tint = primary;
        tint.setAlpha(20);
        setStyleSheet(QStringLiteral("CalcResultCard { background: %1; border: none; }")
                          .arg(tint.name(QColor::HexArgb)));

        QColor tagBg = primary;
        tagBg.setAlpha(36);
        m_tagLabel->setStyleSheet(
            QStringLiteral("background: %1; color: %2; border-radius: 6px; padding: 2px 8px; "
                           "font-size: 12px; font-weight: 600;")
                .arg(tagBg.name(QColor::HexArgb), primary.name(QColor::HexArgb)));
        m_exprLabel->setStyleSheet(
            QStringLiteral("color: %1; background: transparent;").arg(mutedCol.name(QColor::HexArgb)));
        m_valueLabel->setStyleSheet(
            QStringLiteral("color: %1; background: transparent;").arg(textCol.name(QColor::HexArgb)));
        updateCopyBadge();
    }

  protected:
    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton) {
            copyValue();
            event->accept();
            return;
        }
        QFrame::mousePressEvent(event);
    }

  private:
    void updateCopyBadge() {
        const QColor borderCol = m_scheme.map.colorBorderSecondary.isValid()
                                     ? m_scheme.map.colorBorderSecondary
                                     : QColor(0xE2, 0xE8, 0xF0);
        const QColor cardBg = m_scheme.map.colorBgContainer.isValid()
                                  ? m_scheme.map.colorBgContainer
                                  : QColor(0xFF, 0xFF, 0xFF);
        const QColor mutedCol = m_scheme.map.colorTextSecondary.isValid()
                                    ? m_scheme.map.colorTextSecondary
                                    : QColor(0x64, 0x74, 0x8B);
        const QColor successCol = m_scheme.map.colorSuccess.isValid()
                                      ? m_scheme.map.colorSuccess
                                      : QColor(0x10, 0xB9, 0x81);
        if (m_copied) {
            QColor bg = successCol;
            bg.setAlpha(30);
            m_copyLabel->setText(uiText("✓ 已复制", "Copied"));
            m_copyLabel->setStyleSheet(
                QStringLiteral("background: %1; color: %2; border: 1px solid %2; "
                               "border-radius: 6px; padding: 4px 10px; font-size: 12px; font-weight: 600;")
                    .arg(bg.name(QColor::HexArgb), successCol.name(QColor::HexArgb)));
        } else {
            m_copyLabel->setText(uiText("点击复制", "Click to copy"));
            m_copyLabel->setStyleSheet(
                QStringLiteral("background: %1; color: %2; border: 1px solid %3; "
                               "border-radius: 6px; padding: 4px 10px; font-size: 12px;")
                    .arg(cardBg.name(QColor::HexArgb), mutedCol.name(QColor::HexArgb),
                         borderCol.name(QColor::HexArgb)));
        }
    }

    QLabel* m_tagLabel = nullptr;
    QLabel* m_exprLabel = nullptr;
    QLabel* m_valueLabel = nullptr;
    QLabel* m_copyLabel = nullptr;
    QTimer* m_copiedTimer = nullptr;
    styles::ThemeColorScheme m_scheme;
    QString m_value;
    bool m_copied = false;
};

} // namespace

class StandaloneEverythingSearchWindow::ShellWidget final : public QWidget {
  public:
    explicit ShellWidget(QWidget* parent = nullptr)
        : QWidget(parent, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool) {
        setAttribute(Qt::WA_TranslucentBackground);
        setFixedWidth(kPopupWidth + 2 * kShadowMargin);

        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(kShadowMargin + 1, kShadowMargin + 1, kShadowMargin + 1,
                                 kShadowMargin + 1);
        root->setSpacing(0);

        // 1. Search bar
        m_searchBar = new QWidget(this);
        m_searchBar->setFixedHeight(kSearchRowHeight);
        auto* searchLayout = new QHBoxLayout(m_searchBar);
        searchLayout->setContentsMargins(16, 8, 14, 8);
        searchLayout->setSpacing(10);

        m_searchIcon = new QLabel(m_searchBar);
        m_searchIcon->setFixedSize(18, 18);
        searchLayout->addWidget(m_searchIcon);

        m_searchEdit = new QLineEdit(m_searchBar);
        m_searchEdit->setFrame(false);
        m_searchEdit->setPlaceholderText(
            uiText("搜索本地文件，或输入算式", "Search local files, or enter expression"));
        QFont editFont = m_searchEdit->font();
        editFont.setPixelSize(16);
        m_searchEdit->setFont(editFont);
        m_searchEdit->installEventFilter(this);
        searchLayout->addWidget(m_searchEdit, 1);

        auto makeFilterBtn = [&](const QString& text, const QString& tip, bool* flag) {
            auto* btn = new adqt::widgets::AdButton(text, m_searchBar);
            btn->setSizeClass(adqt::widgets::AdButton::SizeClass::Small);
            btn->setButtonStyle(adqt::widgets::AdButton::ButtonStyle::Text);
            btn->setFixedHeight(26);
            btn->setToolTip(tip);
            connect(btn, &QAbstractButton::clicked, this, [this, btn, flag] {
                *flag = !(*flag);
                syncFilterButtonStyle(btn, *flag);
                triggerSearchNow();
            });
            searchLayout->addWidget(btn);
            return btn;
        };
        m_caseBtn = makeFilterBtn(QStringLiteral("Aa"), uiText("区分大小写", "Match case"), &m_matchCase);
        m_regexBtn = makeFilterBtn(QStringLiteral(".*"), uiText("正则表达式", "Regular expression"), &m_regex);
        m_pathBtn = makeFilterBtn(uiText("路径", "Path"), uiText("匹配完整路径", "Match full path"), &m_matchPath);
        root->addWidget(m_searchBar);

        // 2. Sub-bar (hidden when empty or calculating)
        m_subBar = new QWidget(this);
        m_subBar->setFixedHeight(kSubBarHeight);
        auto* subLayout = new QHBoxLayout(m_subBar);
        subLayout->setContentsMargins(16, 4, 16, 4);
        subLayout->setSpacing(6);

        auto addTab = [&](const QString& label, TypeFilter filter) {
            auto* btn = new adqt::widgets::AdButton(label, m_subBar);
            btn->setSizeClass(adqt::widgets::AdButton::SizeClass::Small);
            btn->setFixedHeight(24);
            connect(btn, &QAbstractButton::clicked, this, [this, filter] {
                if (m_typeFilter != filter) {
                    m_typeFilter = filter;
                    syncTypeTabs();
                    rebuildResultsList();
                }
            });
            subLayout->addWidget(btn);
            m_typeButtons.push_back({filter, btn});
        };
        addTab(uiText("全部", "All"), TypeFilter::All);
        addTab(uiText("文件", "Files"), TypeFilter::File);
        addTab(uiText("文件夹", "Folders"), TypeFilter::Folder);
        addTab(uiText("图片", "Images"), TypeFilter::Image);
        addTab(uiText("文档", "Docs"), TypeFilter::Doc);
        subLayout->addStretch(1);

        m_connDot = new QLabel(m_subBar);
        m_connDot->setFixedSize(8, 8);
        m_connLabel = new QLabel(m_subBar);
        subLayout->addWidget(m_connDot);
        subLayout->addWidget(m_connLabel);
        root->addWidget(m_subBar);

        // 3. Calculator card (shown only on math expression)
        m_calcCard = new CalcResultCard(this);
        root->addWidget(m_calcCard);

        // 4. Results list
        m_resultsList = new QListWidget(this);
        m_resultsList->setFrameShape(QFrame::NoFrame);
        m_resultsList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_resultsList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        m_resultsList->setMouseTracking(true);
        m_resultsList->setContextMenuPolicy(Qt::CustomContextMenu);
        m_delegate = new EverythingResultDelegate(m_resultsList);
        m_resultsList->setItemDelegate(m_delegate);
        root->addWidget(m_resultsList);

        // 5. Empty / Unavailable notice
        m_emptyLabel = new QLabel(this);
        m_emptyLabel->setAlignment(Qt::AlignCenter);
        m_emptyLabel->setFixedHeight(78);
        root->addWidget(m_emptyLabel);

        // 6. Footer bar
        m_footerBar = new QWidget(this);
        m_footerBar->setFixedHeight(kFooterHeight);
        auto* footerLayout = new QHBoxLayout(m_footerBar);
        footerLayout->setContentsMargins(16, 4, 16, 4);
        footerLayout->setSpacing(12);
        m_statusLabel = new QLabel(m_footerBar);
        m_hintLabel = new QLabel(
            uiText("Enter 打开  ·  Ctrl+Enter 打开目录  ·  Ctrl+C 复制文件  ·  Esc 关闭",
                   "Enter Open  ·  Ctrl+Enter Open folder  ·  Ctrl+C Copy file  ·  Esc Close"),
            m_footerBar);
        footerLayout->addWidget(m_statusLabel);
        footerLayout->addStretch(1);
        footerLayout->addWidget(m_hintLabel);
        root->addWidget(m_footerBar);

        m_searchDebounce = new QTimer(this);
        m_searchDebounce->setSingleShot(true);
        m_searchDebounce->setInterval(80);
        connect(m_searchDebounce, &QTimer::timeout, this, &ShellWidget::executeSearch);

        connect(m_searchEdit, &QLineEdit::textChanged, this, [this] { onQueryChanged(); });
        connect(m_resultsList, &QListWidget::itemActivated, this,
                [this](QListWidgetItem* item) { openItem(item, false); });
        connect(m_resultsList, &QListWidget::itemClicked, this,
                [this](QListWidgetItem* item) { openItem(item, false); });
        connect(m_resultsList, &QWidget::customContextMenuRequested, this,
                [this](const QPoint& pos) { showContextMenu(pos); });

        applyTheme(styles::ThemeManager::instance().themeColorScheme());
        syncTypeTabs();
        updateLayoutForState(false, false);
    }

    void prepareForShow() {
        updateConnectionBadge(platform::windows::EverythingSearchClient::isAvailable());
        const QString query = m_searchEdit->text().trimmed();
        if (query.isEmpty()) {
            updateLayoutForState(false, false);
            return;
        }
        if (m_calcResult.has_value()) {
            updateLayoutForState(true, true);
        } else {
            triggerSearchNow();
        }
    }

    void focusInput() {
        m_searchEdit->setFocus();
        m_searchEdit->selectAll();
    }

    bool hasActiveOverlay() const { return m_overlayActive; }

    void retranslateUi() {
        m_searchEdit->setPlaceholderText(
            uiText("搜索本地文件，或输入算式", "Search local files, or enter expression"));
        m_caseBtn->setToolTip(uiText("区分大小写", "Match case"));
        m_regexBtn->setToolTip(uiText("正则表达式", "Regular expression"));
        m_pathBtn->setText(uiText("路径", "Path"));
        m_pathBtn->setToolTip(uiText("匹配完整路径", "Match full path"));

        for (const auto& pair : m_typeButtons) {
            switch (pair.first) {
            case TypeFilter::All:
                pair.second->setText(uiText("全部", "All"));
                break;
            case TypeFilter::File:
                pair.second->setText(uiText("文件", "Files"));
                break;
            case TypeFilter::Folder:
                pair.second->setText(uiText("文件夹", "Folders"));
                break;
            case TypeFilter::Image:
                pair.second->setText(uiText("图片", "Images"));
                break;
            case TypeFilter::Doc:
                pair.second->setText(uiText("文档", "Docs"));
                break;
            }
        }
        m_hintLabel->setText(
            uiText("Enter 打开  ·  Ctrl+Enter 打开目录  ·  Ctrl+C 复制文件  ·  Esc 关闭",
                   "Enter Open  ·  Ctrl+Enter Open folder  ·  Ctrl+C Copy file  ·  Esc Close"));
        m_calcCard->retranslate();
        updateConnectionBadge(m_everythingAvailable);
        if (m_calcResult.has_value()) {
            m_statusLabel->setText(uiText("按 Enter 或点击卡片复制结果", "Press Enter or click card to copy"));
        } else if (!m_rawEntries.isEmpty() || !m_lastQuery.isEmpty()) {
            rebuildResultsList();
        }
    }

    void applyTheme(const styles::ThemeColorScheme& scheme) {
        m_scheme = scheme;
        if (m_delegate) {
            m_delegate->setScheme(scheme);
        }
        const QColor bg = scheme.map.colorBgElevated.isValid()
                              ? scheme.map.colorBgElevated
                              : (scheme.map.colorBgContainer.isValid() ? scheme.map.colorBgContainer
                                                                       : QColor(0xFF, 0xFF, 0xFF));
        const QColor border = scheme.map.colorBorderSecondary.isValid()
                                  ? scheme.map.colorBorderSecondary
                                  : QColor(0xE2, 0xE8, 0xF0);
        const QColor textCol = scheme.map.colorText.isValid() ? scheme.map.colorText
                                                              : QColor(0x1F, 0x23, 0x28);
        const QColor mutedCol = scheme.map.colorTextSecondary.isValid()
                                    ? scheme.map.colorTextSecondary
                                    : QColor(0x64, 0x74, 0x8B);
        const QColor subBg = scheme.map.colorFillQuaternary.isValid()
                                 ? scheme.map.colorFillQuaternary
                                 : QColor(0xF8, 0xFA, 0xFC);
        const QColor primary = scheme.map.colorPrimary.isValid() ? scheme.map.colorPrimary
                                                                 : QColor(0x3B, 0x82, 0xF6);

        m_searchIcon->setPixmap(adqt::icons::renderIconPixmap(
            outlined_icons::Search(adqt::icons::IconColors::primary(primary)),
            adqt::icons::IconRenderRequest{QSize(18, 18), devicePixelRatioF()}));

        m_searchEdit->setStyleSheet(
            QStringLiteral("QLineEdit { background: transparent; color: %1; }")
                .arg(textCol.name(QColor::HexArgb)));
        m_subBar->setStyleSheet(
            QStringLiteral("background: %1; border-top: 1px solid %2; border-bottom: 1px solid %2;")
                .arg(subBg.name(QColor::HexArgb), border.name(QColor::HexArgb)));
        m_footerBar->setStyleSheet(
            QStringLiteral("background: %1; border-top: 1px solid %2;")
                .arg(subBg.name(QColor::HexArgb), border.name(QColor::HexArgb)));
        QColor thumbCol = mutedCol;
        thumbCol.setAlpha(95);
        QColor thumbHoverCol = mutedCol;
        thumbHoverCol.setAlpha(155);
        m_resultsList->setStyleSheet(
            QStringLiteral(
                "QListWidget { background: %1; border: none; outline: none; }"
                "QScrollBar:vertical { background: transparent; width: 6px; margin: 4px 2px 4px 0px; }"
                "QScrollBar::handle:vertical { background: %2; border-radius: 3px; min-height: 28px; }"
                "QScrollBar::handle:vertical:hover { background: %3; }"
                "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; }"
                "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }")
                .arg(bg.name(QColor::HexArgb), thumbCol.name(QColor::HexArgb),
                     thumbHoverCol.name(QColor::HexArgb)));

        const QString mutedStyle =
            QStringLiteral("color: %1; font-size: 12px; background: transparent; border: none;")
                .arg(mutedCol.name(QColor::HexArgb));
        m_statusLabel->setStyleSheet(mutedStyle);
        m_hintLabel->setStyleSheet(mutedStyle);
        m_connLabel->setStyleSheet(mutedStyle);
        m_emptyLabel->setStyleSheet(
            QStringLiteral("color: %1; font-size: 13px; background: transparent;")
                .arg(mutedCol.name(QColor::HexArgb)));

        m_calcCard->applyTheme(scheme);
        syncFilterButtonStyle(m_caseBtn, m_matchCase);
        syncFilterButtonStyle(m_regexBtn, m_regex);
        syncFilterButtonStyle(m_pathBtn, m_matchPath);
        updateConnectionBadge(m_everythingAvailable);
        update();
    }

    std::function<void()> onCloseRequested;

  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        const QRectF cardRect = QRectF(rect()).adjusted(kShadowMargin + 0.5, kShadowMargin + 0.5,
                                                      -kShadowMargin - 0.5, -kShadowMargin - 0.5);

        // Soft multi-layer window drop shadow
        painter.setPen(Qt::NoPen);
        constexpr int kLayers = 4;
        for (int i = kLayers; i >= 1; --i) {
            const qreal spread = static_cast<qreal>(i) * 1.4;
            const qreal yOffset = static_cast<qreal>(i) * 0.5;
            const int alpha = 16 - i * 3;
            painter.setBrush(QColor(0, 0, 0, std::max(2, alpha)));
            painter.drawRoundedRect(
                cardRect.adjusted(-spread, -spread + yOffset, spread, spread + yOffset),
                kCornerRadius + spread * 0.4, kCornerRadius + spread * 0.4);
        }

        const QColor bg = m_scheme.map.colorBgElevated.isValid()
                              ? m_scheme.map.colorBgElevated
                              : (m_scheme.map.colorBgContainer.isValid()
                                     ? m_scheme.map.colorBgContainer
                                     : QColor(0xFF, 0xFF, 0xFF));
        const QColor border = m_scheme.map.colorBorderSecondary.isValid()
                                  ? m_scheme.map.colorBorderSecondary
                                  : QColor(0xE2, 0xE8, 0xF0);
        painter.setBrush(bg);
        painter.setPen(QPen(border, 1.0));
        painter.drawRoundedRect(cardRect, kCornerRadius, kCornerRadius);
    }

    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched == m_searchEdit && event->type() == QEvent::KeyPress) {
            auto* ke = static_cast<QKeyEvent*>(event);
            if (ke->key() == Qt::Key_Escape) {
                if (onCloseRequested) {
                    onCloseRequested();
                }
                return true;
            }
            if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
                if (m_calcResult.has_value()) {
                    m_calcCard->copyValue();
                    return true;
                }
                if (QListWidgetItem* item = m_resultsList->currentItem()) {
                    openItem(item, ke->modifiers().testFlag(Qt::ControlModifier));
                    return true;
                }
            }
            if (ke->key() == Qt::Key_Down && m_resultsList->count() > 0) {
                const int next = std::min(m_resultsList->count() - 1,
                                          std::max(0, m_resultsList->currentRow() + 1));
                m_resultsList->setCurrentRow(next);
                m_searchEdit->end(false);
                return true;
            }
            if (ke->key() == Qt::Key_Up && m_resultsList->count() > 0) {
                const int prev = std::max(0, m_resultsList->currentRow() - 1);
                m_resultsList->setCurrentRow(prev);
                m_searchEdit->end(false);
                return true;
            }
            if (ke->modifiers().testFlag(Qt::ControlModifier) && ke->key() == Qt::Key_C &&
                m_searchEdit->selectedText().isEmpty()) {
                if (m_calcResult.has_value()) {
                    m_calcCard->copyValue();
                    return true;
                }
                if (QListWidgetItem* item = m_resultsList->currentItem()) {
                    copyFileToClipboard(item->data(kRoleFullPath).toString());
                    return true;
                }
            }
        }
        return QWidget::eventFilter(watched, event);
    }

  private:
    void syncFilterButtonStyle(adqt::widgets::AdButton* btn, bool active) {
        btn->setButtonStyle(active ? adqt::widgets::AdButton::ButtonStyle::Solid
                                   : adqt::widgets::AdButton::ButtonStyle::Text);
        btn->setAccentRole(active ? adqt::widgets::AdButton::AccentRole::Primary
                                  : adqt::widgets::AdButton::AccentRole::Neutral);
    }

    void syncTypeTabs() {
        for (const auto& pair : m_typeButtons) {
            const bool active = (pair.first == m_typeFilter);
            pair.second->setButtonStyle(active ? adqt::widgets::AdButton::ButtonStyle::Solid
                                               : adqt::widgets::AdButton::ButtonStyle::Text);
            pair.second->setAccentRole(active ? adqt::widgets::AdButton::AccentRole::Primary
                                              : adqt::widgets::AdButton::AccentRole::Neutral);
        }
    }

    void updateConnectionBadge(bool available) {
        m_everythingAvailable = available;
        const QColor dotCol = available
                                  ? (m_scheme.map.colorSuccess.isValid()
                                         ? m_scheme.map.colorSuccess
                                         : QColor(0x10, 0xB9, 0x81))
                                  : (m_scheme.map.colorWarning.isValid()
                                         ? m_scheme.map.colorWarning
                                         : QColor(0xF5, 0x9E, 0x0B));
        m_connDot->setStyleSheet(
            QStringLiteral("background: %1; border-radius: 4px;").arg(dotCol.name(QColor::HexArgb)));
        m_connLabel->setText(available ? uiText("Everything 已连接", "Everything connected")
                                       : uiText("未检测到 Everything", "Everything not running"));
    }

    void onQueryChanged() {
        const QString query = m_searchEdit->text().trimmed();
        if (query.isEmpty()) {
            ++m_queryGeneration;
            m_searchDebounce->stop();
            m_calcResult.reset();
            m_rawEntries.clear();
            m_resultsList->clear();
            updateLayoutForState(false, false);
            return;
        }

        m_calcResult = shortcuts::evaluateMathExpression(query);
        if (m_calcResult.has_value()) {
            ++m_queryGeneration;
            m_searchDebounce->stop();
            m_calcCard->setResult(m_calcResult->expression, m_calcResult->formattedValue);
            m_statusLabel->setText(uiText("按 Enter 或点击卡片复制结果", "Press Enter or click card to copy"));
            updateLayoutForState(true, true);
            return;
        }

        m_searchDebounce->start();
    }

    void triggerSearchNow() {
        if (!m_searchEdit->text().trimmed().isEmpty() && !m_calcResult.has_value()) {
            m_searchDebounce->stop();
            executeSearch();
        }
    }

    void executeSearch() {
        const QString query = m_searchEdit->text().trimmed();
        if (query.isEmpty() || m_calcResult.has_value()) {
            return;
        }
        const quint64 gen = ++m_queryGeneration;
        platform::windows::EverythingSearchOptions opts;
        opts.matchCase = m_matchCase;
        opts.matchPath = m_matchPath;
        opts.regex = m_regex;
        opts.maxResults = 80;

        QPointer<ShellWidget> guard(this);
        QThreadPool::globalInstance()->start([guard, gen, query, opts] {
            auto result = platform::windows::EverythingSearchClient::search(query, opts);
            if (!guard) {
                return;
            }
            QMetaObject::invokeMethod(
                guard,
                [guard, gen, query, res = std::move(result)]() mutable {
                    if (!guard || gen != guard->m_queryGeneration) {
                        return;
                    }
                    guard->applySearchResult(query, std::move(res));
                },
                Qt::QueuedConnection);
        });
    }

    void applySearchResult(const QString& query, platform::windows::EverythingSearchResult result) {
        m_lastQuery = query;
        m_lastElapsedMs = result.elapsedMs;
        m_lastTotalItems = result.totalItems;
        updateConnectionBadge(result.available);
        if (!result.available) {
            m_rawEntries.clear();
            m_resultsList->clear();
            m_emptyLabel->setText(
                uiText("未检测到 Everything 运行，请先启动 Everything",
                       "Everything is not running. Please start Everything to search files."));
            m_statusLabel->setText(uiText("Everything 未连接", "Everything unavailable"));
            updateLayoutForState(true, false);
            return;
        }
        m_rawEntries = std::move(result.entries);
        rebuildResultsList();
    }

    QIcon iconForEntry(const platform::windows::EverythingSearchEntry& entry) {
        const QString key =
            entry.isFolder ? QStringLiteral("<folder>") : QFileInfo(entry.name).suffix().toLower();
        if (const auto it = m_iconCache.constFind(key); it != m_iconCache.cend()) {
            return it.value();
        }
        QIcon icon = entry.isFolder ? m_iconProvider.icon(QFileIconProvider::Folder)
                                    : m_iconProvider.icon(QFileInfo(entry.fullPath));
        m_iconCache.insert(key, icon);
        return icon;
    }

    void rebuildResultsList() {
        m_resultsList->clear();
        int shown = 0;
        for (const auto& entry : m_rawEntries) {
            if (!matchesTypeFilter(entry, m_typeFilter)) {
                continue;
            }
            auto* item = new QListWidgetItem(iconForEntry(entry), entry.name, m_resultsList);
            item->setData(kRoleDirectory, entry.directory);
            item->setData(kRoleFullPath, entry.fullPath);
            item->setData(kRoleSizeText, formatFileSize(entry.sizeBytes));
            item->setData(kRoleTimeText, formatModifiedTime(entry.modifiedLocal));
            item->setData(kRoleQueryText, m_lastQuery);
            item->setData(kRoleIsFolder, entry.isFolder);
            ++shown;
        }
        if (shown > 0) {
            m_resultsList->setCurrentRow(0);
            m_statusLabel->setText(
                uiText("找到 %1 项（显示 %2 项） · %3 ms", "Found %1 items (showing %2) · %3 ms")
                    .arg(m_lastTotalItems)
                    .arg(shown)
                    .arg(m_lastElapsedMs));
        } else {
            m_emptyLabel->setText(
                uiText("未找到匹配「%1」的本地文件", "No matching files found for \"%1\"")
                    .arg(m_lastQuery));
            m_statusLabel->setText(uiText("0 项 · %1 ms", "0 items · %1 ms").arg(m_lastElapsedMs));
        }
        updateLayoutForState(true, false);
    }

    void updateLayoutForState(bool hasQuery, bool isCalc) {
        const int shadowPad = 2 * kShadowMargin + 2;
        if (!hasQuery) {
            m_subBar->hide();
            m_calcCard->hide();
            m_resultsList->hide();
            m_emptyLabel->hide();
            m_footerBar->hide();
            setFixedHeight(kSearchRowHeight + shadowPad);
            return;
        }

        if (isCalc) {
            m_subBar->show();
            m_calcCard->show();
            m_resultsList->hide();
            m_emptyLabel->hide();
            m_footerBar->show();
            setFixedHeight(kSearchRowHeight + kSubBarHeight + kCalcCardHeight + kFooterHeight +
                           shadowPad);
            return;
        }

        m_subBar->show();
        m_calcCard->hide();
        m_footerBar->show();
        const int count = m_resultsList->count();
        if (count > 0) {
            const int listH = std::min(kMaxResultsHeight, count * kResultRowHeight);
            m_resultsList->setFixedHeight(listH);
            m_resultsList->show();
            m_emptyLabel->hide();
            setFixedHeight(kSearchRowHeight + kSubBarHeight + listH + kFooterHeight + shadowPad);
        } else {
            m_resultsList->hide();
            m_emptyLabel->show();
            setFixedHeight(kSearchRowHeight + kSubBarHeight + m_emptyLabel->height() +
                           kFooterHeight + shadowPad);
        }
    }

    void openItem(QListWidgetItem* item, bool revealFolder) {
        if (!item) {
            return;
        }
        openPath(item->data(kRoleFullPath).toString(), revealFolder);
    }

    void openPath(const QString& fullPath, bool revealFolder) {
        if (fullPath.isEmpty()) {
            return;
        }
        if (revealFolder) {
#ifdef Q_OS_WIN
            const QString nativePath = QDir::toNativeSeparators(fullPath);
            PIDLIST_ABSOLUTE pidl = ILCreateFromPathW(reinterpret_cast<LPCWSTR>(nativePath.utf16()));
            if (pidl != nullptr) {
                SHOpenFolderAndSelectItems(pidl, 0, nullptr, 0);
                ILFree(pidl);
            } else {
                QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(fullPath).absolutePath()));
            }
#else
            QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(fullPath).absolutePath()));
#endif
        } else {
            QDesktopServices::openUrl(QUrl::fromLocalFile(fullPath));
        }
        if (onCloseRequested) {
            onCloseRequested();
        }
    }

    void copyFileToClipboard(const QString& fullPath) {
        if (fullPath.isEmpty()) {
            return;
        }
        if (QClipboard* cb = QGuiApplication::clipboard()) {
            auto* mime = new QMimeData();
            mime->setUrls({QUrl::fromLocalFile(fullPath)});
            cb->setMimeData(mime);
        }
        m_statusLabel->setText(uiText("已复制文件到剪贴板", "File copied to clipboard"));
    }

    void copyPath(const QString& text) {
        if (text.isEmpty()) {
            return;
        }
        if (QClipboard* cb = QGuiApplication::clipboard()) {
            cb->setText(text);
        }
        m_statusLabel->setText(uiText("已复制到剪贴板", "Copied to clipboard"));
    }

    void showContextMenu(const QPoint& pos) {
        QListWidgetItem* item = m_resultsList->itemAt(pos);
        if (!item) {
            return;
        }
        auto* menu = new adqt::widgets::AdContextMenu(this);
        menu->setObjectName(QStringLiteral("everythingSearchContextMenu"));
        menu->setNativeMenuEnabled(false);
        menu->setDeleteOnHide();
        menu->setActiveAction(nullptr);
        m_overlayActive = true;
        connect(menu, &QMenu::aboutToHide, this, [this] { m_overlayActive = false; });

        const QString fullPath = item->data(kRoleFullPath).toString();
        const QString fileName = item->text();

        auto* openAct = menu->addItem(uiText("打开", "Open"), outlined_icons::Export());
        connect(openAct, &QAction::triggered, this,
                [this, fullPath] { openPath(fullPath, false); });

        auto* folderAct = menu->addItem(uiText("打开所在文件夹", "Open containing folder"),
                                        outlined_icons::FolderOpen());
        connect(folderAct, &QAction::triggered, this,
                [this, fullPath] { openPath(fullPath, true); });

        menu->addSeparator();

        auto* copyFileAct = menu->addItem(uiText("复制文件", "Copy file"), outlined_icons::Copy());
        connect(copyFileAct, &QAction::triggered, this,
                [this, fullPath] { copyFileToClipboard(fullPath); });

        auto* copyPathAct = menu->addItem(uiText("复制完整路径", "Copy full path"),
                                          outlined_icons::Link());
        connect(copyPathAct, &QAction::triggered, this, [this, fullPath] { copyPath(fullPath); });

        auto* copyNameAct = menu->addItem(uiText("复制文件名", "Copy file name"),
                                          outlined_icons::FileText());
        connect(copyNameAct, &QAction::triggered, this, [this, fileName] { copyPath(fileName); });

        menu->popupAt(m_resultsList->viewport()->mapToGlobal(pos));
    }

    QWidget* m_searchBar = nullptr;
    QLabel* m_searchIcon = nullptr;
    QLineEdit* m_searchEdit = nullptr;
    adqt::widgets::AdButton* m_caseBtn = nullptr;
    adqt::widgets::AdButton* m_regexBtn = nullptr;
    adqt::widgets::AdButton* m_pathBtn = nullptr;

    QWidget* m_subBar = nullptr;
    QVector<QPair<TypeFilter, adqt::widgets::AdButton*>> m_typeButtons;
    QLabel* m_connDot = nullptr;
    QLabel* m_connLabel = nullptr;

    CalcResultCard* m_calcCard = nullptr;
    QListWidget* m_resultsList = nullptr;
    EverythingResultDelegate* m_delegate = nullptr;
    QLabel* m_emptyLabel = nullptr;

    QWidget* m_footerBar = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_hintLabel = nullptr;

    QTimer* m_searchDebounce = nullptr;
    styles::ThemeColorScheme m_scheme;
    QFileIconProvider m_iconProvider;
    QHash<QString, QIcon> m_iconCache;

    bool m_matchCase = false;
    bool m_regex = false;
    bool m_matchPath = false;
    bool m_everythingAvailable = false;
    bool m_overlayActive = false;
    TypeFilter m_typeFilter = TypeFilter::All;

    quint64 m_queryGeneration = 0;
    QString m_lastQuery;
    quint32 m_lastTotalItems = 0;
    qint64 m_lastElapsedMs = 0;
    std::optional<shortcuts::MathEvaluationResult> m_calcResult;
    QVector<platform::windows::EverythingSearchEntry> m_rawEntries;
};

StandaloneEverythingSearchWindow::StandaloneEverythingSearchWindow(QObject* parent)
    : QObject(parent), m_blurHideTimer(new QTimer(this)) {
    m_blurHideTimer->setSingleShot(true);
    m_blurHideTimer->setInterval(120);
    connect(m_blurHideTimer, &QTimer::timeout, this, [this] {
        if (!m_shell || !m_shell->isVisible() || m_shell->hasActiveOverlay() ||
            m_shell->isActiveWindow()) {
            return;
        }
        close();
    });
    connect(&styles::ThemeManager::instance(), &styles::ThemeManager::themeChanged, this,
            [this](const styles::ThemeColorScheme& scheme) {
                if (m_shell) {
                    m_shell->applyTheme(scheme);
                }
            });
    connect(&LanguageManager::instance(), &LanguageManager::languageChanged, this,
            [this](const QString&, const QLocale&) {
                if (m_shell) {
                    m_shell->retranslateUi();
                }
            });
}

StandaloneEverythingSearchWindow::~StandaloneEverythingSearchWindow() {
    close();
    if (m_shell) {
        m_shell->onCloseRequested = {};
        m_shell->deleteLater();
    }
}

void StandaloneEverythingSearchWindow::setWindowIcon(const QIcon& icon) {
    m_windowIcon = icon;
    if (m_shell) {
        m_shell->setWindowIcon(icon);
    }
}

void StandaloneEverythingSearchWindow::toggle(QScreen* screen) {
    if (isVisible()) {
        close();
    } else {
        show(screen);
    }
}

void StandaloneEverythingSearchWindow::ensureWindow() {
    if (m_shell) {
        return;
    }
    auto* shell = new ShellWidget();
    shell->setObjectName(QStringLiteral("standalone-everything-search-popup"));
    if (!m_windowIcon.isNull()) {
        shell->setWindowIcon(m_windowIcon);
    }
    shell->onCloseRequested = [this] { close(); };
    shell->installEventFilter(this);
#ifdef Q_OS_WIN
    if (const HWND hwnd = reinterpret_cast<HWND>(shell->winId())) {
        const BOOL disableTransitions = TRUE;
        DwmSetWindowAttribute(hwnd, DWMWA_TRANSITIONS_FORCEDISABLED, &disableTransitions,
                              sizeof(disableTransitions));
    }
#endif
    m_shell = shell;
}

void StandaloneEverythingSearchWindow::positionCentered(QScreen* screen) {
    if (!m_shell) {
        return;
    }
    if (!screen) {
        screen = QGuiApplication::screenAt(QCursor::pos());
    }
    if (!screen) {
        screen = QGuiApplication::primaryScreen();
    }
    if (!screen) {
        return;
    }
    const QRect avail = screen->availableGeometry();
    const int x = avail.left() + std::max(0, (avail.width() - m_shell->width()) / 2);
    const int y = avail.top() + std::max(8, avail.height() / 5 - kShadowMargin);
    m_shell->move(x, y);
}

void StandaloneEverythingSearchWindow::show(QScreen* screen) {
    ensureWindow();
    m_shell->prepareForShow();
    positionCentered(screen);
    if (auto* layout = m_shell->layout()) {
        layout->activate();
    }
    m_shell->show();
    m_shell->raise();
    m_shell->activateWindow();
    m_shell->focusInput();
}

void StandaloneEverythingSearchWindow::close() {
    m_blurHideTimer->stop();
    if (m_shell && m_shell->isVisible()) {
        m_shell->hide();
    }
}

bool StandaloneEverythingSearchWindow::isVisible() const {
    return m_shell != nullptr && m_shell->isVisible();
}

void StandaloneEverythingSearchWindow::scheduleAutoHide() {
    if (m_shell && !m_shell->hasActiveOverlay()) {
        m_blurHideTimer->start();
    }
}

bool StandaloneEverythingSearchWindow::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_shell) {
        if (event->type() == QEvent::WindowDeactivate) {
            scheduleAutoHide();
        } else if (event->type() == QEvent::WindowActivate) {
            m_blurHideTimer->stop();
        }
    }
    return QObject::eventFilter(watched, event);
}

} // namespace snow_shot::presentation

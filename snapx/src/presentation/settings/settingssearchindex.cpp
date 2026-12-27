#include "snapx/presentation/settings/settingssearchindex.h"

#include "snapx/presentation/languagemanager.h"

#include <QCoreApplication>
#include <QRegularExpression>

#include <algorithm>
#include <numeric>

namespace snow_shot::presentation::settings {
namespace {
constexpr const char* PAGES_SOURCE = QT_TRANSLATE_NOOP("SettingsCatalog", "Pages");

QString normalized(QString value) {
    value = value.normalized(QString::NormalizationForm_KC).toCaseFolded().trimmed();
    value.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral(" "));
    return value;
}

QStringList tokens(const QString& query) {
    return normalized(query).split(u' ', Qt::SkipEmptyParts);
}

int fieldScore(const QString& token, const QString& field, int exact, int prefix, int contains) {
    if (field.isEmpty()) {
        return 0;
    }
    if (field == token) {
        return exact;
    }
    if (field.startsWith(token)) {
        return prefix;
    }
    return field.contains(token) ? contains : 0;
}

int entryScore(const SettingsSearchIndex::NormalizedFields& fields, const QStringList& queryTokens,
               const QString& normalizedQuery) {
    if (queryTokens.isEmpty()) {
        return 0;
    }

    int total = fields.title == normalizedQuery ? 2000 : 0;
    for (const QString& token : queryTokens) {
        int score = fieldScore(token, fields.title, 1000, 800, 600);
        for (const QString& alias : fields.aliases) {
            score = std::max(score, fieldScore(token, alias, 550, 500, 450));
        }
        for (const QString& optionLabel : fields.optionLabels) {
            score = std::max(score, fieldScore(token, optionLabel, 500, 450, 400));
        }
        score = std::max(score, fieldScore(token, fields.path, 400, 350, 300));
        score = std::max(score, fieldScore(token, fields.description, 150, 125, 100));
        if (score == 0) {
            return -1;
        }
        total += score;
    }
    return total;
}

QStringList normalizedList(const QStringList& values) {
    QStringList result;
    result.reserve(values.size());
    for (const QString& value : values) {
        result.push_back(normalized(value));
    }
    return result;
}

void addPosting(QHash<QString, QVector<int>>* postings, const QString& token, int index) {
    if (postings == nullptr || token.isEmpty()) {
        return;
    }
    auto& values = (*postings)[token];
    if (values.isEmpty() || values.constLast() != index) {
        values.push_back(index);
    }
}

QVector<int> sortedUnion(const QVector<int>& first, const QVector<int>& second) {
    QVector<int> result;
    result.reserve(first.size() + second.size());
    std::set_union(first.cbegin(), first.cend(), second.cbegin(), second.cend(),
                   std::back_inserter(result));
    return result;
}

void indexField(QHash<QString, QVector<int>>* postings,
                QHash<QString, QVector<int>>* trigramPostings, const QString& field, int index) {
    const QStringList words = field.split(u' ', Qt::SkipEmptyParts);
    for (const QString& word : words) {
        if (word.isEmpty()) {
            continue;
        }
        // Complete words and short prefixes cover the common exact/prefix
        // path without the quadratic memory cost of indexing every substring.
        addPosting(postings, word, index);
        const int prefixLength = std::min(4, static_cast<int>(word.size()));
        for (int length = 1; length <= prefixLength; ++length) {
            addPosting(postings, word.left(length), index);
        }
    }
    if (trigramPostings != nullptr && field.size() >= 3) {
        // Index the complete normalized field, rather than each whitespace
        // separated word. This makes trigram candidates complete for
        // QString::contains(), including matches that cross punctuation.
        for (int offset = 0; offset + 3 <= field.size(); ++offset) {
            addPosting(trigramPostings, field.sliced(offset, 3), index);
        }
    }
}

QStringList translatedAliases(const QVector<TranslatableText>& aliases) {
    QStringList result;
    result.reserve(aliases.size());
    for (const TranslatableText& alias : aliases) {
        if (alias.isValid()) {
            result.push_back(alias.translated());
        }
    }
    return result;
}

QStringList selectOptionLabels(const SettingsSelectDefinition& select) {
    QStringList result;
    result.reserve(select.options.size());
    for (const SettingsOptionDefinition& option : select.options) {
        result.push_back(option.label.translated());
    }
    if (select.source == SettingsSelectSource::LanguageCatalog) {
        for (const LanguageCatalog& catalog : LanguageManager::instance().availableLanguages()) {
            result.push_back(catalog.nativeName);
        }
    }
    return result;
}

QStringList radioOptionLabels(const SettingsRadioDefinition& radio) {
    QStringList result;
    result.reserve(radio.options.size());
    for (const SettingsRadioOptionDefinition& option : radio.options) {
        result.push_back(option.label.translated());
    }
    return result;
}

QStringList multiSelectOptionLabels(const SettingsMultiSelectDefinition& multiSelect) {
    QStringList result;
    result.reserve(multiSelect.options.size() + 1);
    for (const SettingsOptionDefinition& option : multiSelect.options) {
        result.push_back(option.label.translated());
    }
    if (multiSelect.placeholder.isValid()) {
        result.push_back(multiSelect.placeholder.translated());
    }
    return result;
}

QStringList customRendererKeywords(SettingsCustomRenderer renderer) {
    switch (renderer) {
    case SettingsCustomRenderer::CustomAiModels:
        return {QStringLiteral("AI"),
                QStringLiteral("OpenAI"),
                QStringLiteral("API Key"),
                QStringLiteral("Base URL"),
                QStringLiteral("Model"),
                QStringLiteral("Temperature"),
                QStringLiteral("Max Tokens"),
                QStringLiteral("System Prompt"),
                QStringLiteral("Vision"),
                QStringLiteral("自定义 AI 模型"),
                QStringLiteral("模型名称"),
                QStringLiteral("接口地址"),
                QStringLiteral("密钥"),
                QStringLiteral("温度"),
                QStringLiteral("视觉模型")};
    case SettingsCustomRenderer::TextTranslationConfigurations:
        return {QStringLiteral("DeepL"),
                QStringLiteral("Baidu"),
                QStringLiteral("Youdao"),
                QStringLiteral("Tencent"),
                QStringLiteral("Google"),
                QStringLiteral("Bing"),
                QStringLiteral("OpenAI"),
                QStringLiteral("API Key"),
                QStringLiteral("App ID"),
                QStringLiteral("Secret Key"),
                QStringLiteral("Endpoint"),
                QStringLiteral("翻译服务"),
                QStringLiteral("百度翻译"),
                QStringLiteral("有道翻译"),
                QStringLiteral("腾讯翻译"),
                QStringLiteral("谷歌翻译")};
    case SettingsCustomRenderer::StorageStatus:
        return {QStringLiteral("Storage"),
                QStringLiteral("Directory"),
                QStringLiteral("Cache"),
                QStringLiteral("Disk"),
                QStringLiteral("存储路径"),
                QStringLiteral("存储目录"),
                QStringLiteral("配置文件"),
                QStringLiteral("磁盘用量"),
                QStringLiteral("缓存大小"),
                QStringLiteral("剪贴板历史"),
                QStringLiteral("贴图历史"),
                QStringLiteral("录屏临时文件")};
    case SettingsCustomRenderer::CloudUploadConfigurations:
        return {QStringLiteral("Cloud"),
                QStringLiteral("S3"),
                QStringLiteral("OSS"),
                QStringLiteral("WebDAV"),
                QStringLiteral("Bucket"),
                QStringLiteral("Endpoint"),
                QStringLiteral("Access Key"),
                QStringLiteral("云端上传")};
    case SettingsCustomRenderer::DrawingToolbarEditor:
    case SettingsCustomRenderer::ScreenshotToolbarEditor:
    case SettingsCustomRenderer::RecordingToolbarEditor:
    case SettingsCustomRenderer::PinnedToolbarEditor:
    case SettingsCustomRenderer::FloatingToolbarEditor:
        return {QStringLiteral("Toolbar"),
                QStringLiteral("工具栏"),
                QStringLiteral("按钮排序"),
                QStringLiteral("显示按钮"),
                QStringLiteral("隐藏按钮"),
                QStringLiteral("重置工具栏")};
    case SettingsCustomRenderer::TrayMenuOptions:
        return {QStringLiteral("Tray"),
                QStringLiteral("托盘菜单"),
                QStringLiteral("显示主窗口"),
                QStringLiteral("重启"),
                QStringLiteral("退出"),
                QStringLiteral("窗口分组")};
    default:
        return {};
    }
}

QStringList itemParameterLabels(const SettingsItemDefinition& item) {
    QStringList result;
    if (const auto* select = std::get_if<SettingsSelectDefinition>(&item.payload)) {
        result = selectOptionLabels(*select);
        if (select->source == SettingsSelectSource::TranslationServices) {
            result << QStringLiteral("DeepL") << QStringLiteral("Youdao")
                   << QStringLiteral("有道") << QStringLiteral("Baidu")
                   << QStringLiteral("百度") << QStringLiteral("Google")
                   << QStringLiteral("Bing") << QStringLiteral("OpenAI");
        }
    } else if (const auto* radio = std::get_if<SettingsRadioDefinition>(&item.payload)) {
        result = radioOptionLabels(*radio);
    } else if (const auto* multiSelect =
                   std::get_if<SettingsMultiSelectDefinition>(&item.payload)) {
        result = multiSelectOptionLabels(*multiSelect);
    } else if (const auto* integer = std::get_if<SettingsIntegerDefinition>(&item.payload)) {
        if (integer->suffix.isValid()) {
            result.push_back(integer->suffix.translated());
        }
    } else if (const auto* slider = std::get_if<SettingsSliderDefinition>(&item.payload)) {
        if (slider->suffix.isValid()) {
            result.push_back(slider->suffix.translated());
        }
    } else if (const auto* action = std::get_if<SettingsActionDefinition>(&item.payload)) {
        if (action->buttonText.isValid()) {
            result.push_back(action->buttonText.translated());
        }
    } else if (const auto* filePath = std::get_if<SettingsFilePathDefinition>(&item.payload)) {
        if (filePath->buttonText.isValid()) {
            result.push_back(filePath->buttonText.translated());
        }
        if (filePath->dialogTitle.isValid()) {
            result.push_back(filePath->dialogTitle.translated());
        }
    } else if (const auto* dirPath = std::get_if<SettingsDirectoryPathDefinition>(&item.payload)) {
        if (dirPath->buttonText.isValid()) {
            result.push_back(dirPath->buttonText.translated());
        }
        if (dirPath->dialogTitle.isValid()) {
            result.push_back(dirPath->dialogTitle.translated());
        }
    } else if (const auto* palette = std::get_if<SettingsColorPaletteDefinition>(&item.payload)) {
        if (palette->buttonLabel.isValid()) {
            result.push_back(palette->buttonLabel.translated());
        }
    } else if (const auto* shortcut =
                   std::get_if<SettingsShortcutActionDefinition>(&item.payload)) {
        if (shortcut->trayLabel.isValid()) {
            result.push_back(shortcut->trayLabel.translated());
        }
    } else if (const auto* custom = std::get_if<SettingsCustomDefinition>(&item.payload)) {
        result = customRendererKeywords(custom->renderer);
    }
    if (!item.configurationKey.isEmpty()) {
        QString keyText = item.configurationKey;
        keyText.replace(u'/', u' ');
        keyText.replace(u'_', u' ');
        result.push_back(keyText);
        result.push_back(item.configurationKey);
    }
    return result;
}

QString itemTitle(const SettingsItemDefinition& item,
                  const SettingsSearchRuntimeValues& runtimeValues) {
    QString title = item.title.translated();
    const auto* shortcut = std::get_if<SettingsShortcutActionDefinition>(&item.payload);
    if (shortcut != nullptr &&
        shortcut->adjustment == SettingsShortcutAdjustment::ScreenshotDelaySeconds) {
        title = title.arg(runtimeValues.screenshotDelaySeconds);
    }
    return title;
}
} // namespace

SettingsSearchIndex::SettingsSearchIndex(const SettingsRegistry& registry,
                                         SettingsSearchRuntimeValues runtimeValues)
    : m_registry(registry), m_runtimeValues(runtimeValues) {
    rebuild();
}

void SettingsSearchIndex::rebuild() {
    m_entries.clear();
    m_normalizedEntries.clear();
    m_postings.clear();
    m_trigramPostings.clear();
    int order = 0;
    const QString pages = QCoreApplication::translate("SettingsCatalog", PAGES_SOURCE);
    for (const SettingsPageDefinition& page : m_registry.pages()) {
        m_entries.push_back({
            QStringLiteral("page:%1").arg(page.id),
            SettingsSearchNodeKind::Page,
            {page.id, {}, {}},
            page.title.translated(),
            page.description.translated(),
            pages,
            translatedAliases(page.aliases),
            {},
            order++,
        });

        for (const SettingsSectionDefinition& section : page.sections) {
            m_entries.push_back({
                QStringLiteral("section:%1/%2").arg(page.id, section.id),
                SettingsSearchNodeKind::Section,
                {page.id, section.id, {}},
                section.title.translated(),
                section.searchDescription.translated(),
                page.title.translated(),
                {},
                {},
                order++,
            });

            const QString itemPath =
                QStringLiteral("%1 / %2").arg(page.title.translated(), section.title.translated());
            for (const SettingsItemDefinition& item : section.items) {
                const QStringList optionLabels = itemParameterLabels(item);
                m_entries.push_back({
                    QStringLiteral("item:%1").arg(item.id),
                    SettingsSearchNodeKind::Item,
                    {page.id, section.id, item.id},
                    itemTitle(item, m_runtimeValues),
                    item.description.translated(),
                    itemPath,
                    translatedAliases(item.aliases),
                    optionLabels,
                    order++,
                });
            }
        }
    }
    m_normalizedEntries.reserve(m_entries.size());
    for (int index = 0; index < m_entries.size(); ++index) {
        const SettingsSearchEntry& entry = m_entries.at(index);
        m_normalizedEntries.push_back({
            normalized(entry.title),
            normalized(entry.description),
            normalized(entry.path),
            normalizedList(entry.aliases),
            normalizedList(entry.optionLabels),
        });
        const NormalizedFields& fields = m_normalizedEntries.constLast();
        indexField(&m_postings, &m_trigramPostings, fields.title, index);
        indexField(&m_postings, &m_trigramPostings, fields.description, index);
        indexField(&m_postings, &m_trigramPostings, fields.path, index);
        for (const QString& alias : fields.aliases) {
            indexField(&m_postings, &m_trigramPostings, alias, index);
        }
        for (const QString& option : fields.optionLabels) {
            indexField(&m_postings, &m_trigramPostings, option, index);
        }
    }
}

void SettingsSearchIndex::setRuntimeValues(SettingsSearchRuntimeValues runtimeValues) {
    if (m_runtimeValues.screenshotDelaySeconds == runtimeValues.screenshotDelaySeconds) {
        return;
    }
    m_runtimeValues = runtimeValues;
    rebuild();
}

const QVector<SettingsSearchEntry>& SettingsSearchIndex::entries() const {
    return m_entries;
}

QVector<SettingsSearchEntry> SettingsSearchIndex::search(const QString& query) const {
    const QString normalizedQuery = normalized(query);
    const QStringList queryTokens = tokens(query);
    if (queryTokens.isEmpty()) {
        return m_entries;
    }

    struct RankedEntry {
        SettingsSearchEntry entry;
        int score = 0;
    };
    QVector<int> candidates;
    bool initialized = false;
    for (const QString& token : queryTokens) {
        QVector<int> tokenCandidates;
        if (token.size() <= 2) {
            // Tiny contains queries are too broad to index profitably.
            tokenCandidates.resize(m_entries.size());
            std::iota(tokenCandidates.begin(), tokenCandidates.end(), 0);
        } else {
            // Exact words and short prefixes are the common path and are
            // already indexed directly. This avoids touching trigram buckets
            // for the majority of settings searches.
            const auto posting = m_postings.constFind(token);
            if (posting != m_postings.cend()) {
                tokenCandidates = posting.value();
            }
            if (token.size() >= 3) {
                // Use trigrams for longer contains queries, or to recover a
                // candidate set when the exact/prefix index has no entry.
                QVector<int> trigramCandidates;
                bool hasTrigramCandidates = false;
                for (int offset = 0; offset + 3 <= token.size(); ++offset) {
                    const auto trigramFound = m_trigramPostings.constFind(token.sliced(offset, 3));
                    if (trigramFound == m_trigramPostings.cend()) {
                        hasTrigramCandidates = false;
                        break;
                    }
                    if (!hasTrigramCandidates) {
                        trigramCandidates = trigramFound.value();
                        hasTrigramCandidates = true;
                    } else {
                        QVector<int> intersection;
                        intersection.reserve(
                            std::min(trigramCandidates.size(), trigramFound.value().size()));
                        std::set_intersection(trigramCandidates.cbegin(), trigramCandidates.cend(),
                                              trigramFound.value().cbegin(),
                                              trigramFound.value().cend(),
                                              std::back_inserter(intersection));
                        trigramCandidates = std::move(intersection);
                    }
                    if (hasTrigramCandidates && trigramCandidates.isEmpty()) {
                        break;
                    }
                }
                if (hasTrigramCandidates) {
                    // Full-field trigrams are a complete superset for
                    // contains(token). Union short-word postings so fields
                    // shorter than three characters remain searchable.
                    tokenCandidates = sortedUnion(tokenCandidates, trigramCandidates);
                }
            }
            // A missing posting is not a definitive miss: a token may be a
            // rare contains match or include punctuation. Fall back to the
            // weighted scan in that case.
            if (tokenCandidates.isEmpty()) {
                tokenCandidates.resize(m_entries.size());
                std::iota(tokenCandidates.begin(), tokenCandidates.end(), 0);
            }
        }
        if (!initialized) {
            candidates = std::move(tokenCandidates);
            initialized = true;
            continue;
        }
        QVector<int> intersection;
        intersection.reserve(std::min(candidates.size(), tokenCandidates.size()));
        std::set_intersection(candidates.cbegin(), candidates.cend(), tokenCandidates.cbegin(),
                              tokenCandidates.cend(), std::back_inserter(intersection));
        candidates = std::move(intersection);
        if (candidates.isEmpty()) {
            return {};
        }
    }
    QVector<RankedEntry> ranked;
    for (const int index : candidates) {
        const SettingsSearchEntry& entry = m_entries.at(index);
        const int score = entryScore(m_normalizedEntries.at(index), queryTokens, normalizedQuery);
        if (score >= 0) {
            ranked.push_back({entry, score});
        }
    }
    // Fallback for unspaced multi-concept queries (e.g. CJK phrases spanning title + path/options).
    if (ranked.isEmpty() && queryTokens.size() == 1 && normalizedQuery.size() >= 2) {
        for (int index = 0; index < m_entries.size(); ++index) {
            const NormalizedFields& fields = m_normalizedEntries.at(index);
            const QString combined = fields.title + QLatin1Char(' ') + fields.path +
                                     QLatin1Char(' ') + fields.optionLabels.join(QLatin1Char(' ')) +
                                     QLatin1Char(' ') + fields.aliases.join(QLatin1Char(' ')) +
                                     QLatin1Char(' ') + fields.description;
            bool allCharsMatch = true;
            for (const QChar ch : normalizedQuery) {
                if (!ch.isSpace() && !combined.contains(ch)) {
                    allCharsMatch = false;
                    break;
                }
            }
            if (allCharsMatch) {
                ranked.push_back({m_entries.at(index), 50});
            }
        }
    }
    std::sort(ranked.begin(), ranked.end(),
              [](const RankedEntry& first, const RankedEntry& second) {
                  if (first.score != second.score) {
                      return first.score > second.score;
                  }
                  // When a category and one of its controls match equally well,
                  // take the user directly to the more specific destination.
                  if (first.entry.kind != second.entry.kind) {
                      return first.entry.kind == SettingsSearchNodeKind::Item ||
                             (first.entry.kind == SettingsSearchNodeKind::Section &&
                              second.entry.kind == SettingsSearchNodeKind::Page);
                  }
                  if (first.entry.catalogOrder != second.entry.catalogOrder) {
                      return first.entry.catalogOrder < second.entry.catalogOrder;
                  }
                  return first.entry.id < second.entry.id;
              });

    QVector<SettingsSearchEntry> result;
    result.reserve(ranked.size());
    for (const RankedEntry& entry : ranked) {
        result.push_back(entry.entry);
    }
    return result;
}

} // namespace snow_shot::presentation::settings

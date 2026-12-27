#include "snapx/platform/windows/everythingsearchclient.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstring>
#include <vector>
#endif

namespace snow_shot::platform::windows {
namespace {
#ifdef Q_OS_WIN
constexpr const wchar_t* kEverythingWindowClass = L"EVERYTHING_TASKBAR_NOTIFICATION";
constexpr ULONG_PTR kEverythingCopyDataQueryW = 2;
constexpr DWORD kEverythingReplyMessageId = 1;

constexpr DWORD kFlagMatchCase = 0x00000001U;
constexpr DWORD kFlagMatchWholeWord = 0x00000002U;
constexpr DWORD kFlagMatchPath = 0x00000004U;
constexpr DWORD kFlagRegex = 0x00000008U;
constexpr DWORD kItemFlagFolder = 0x00000001U;

#pragma pack(push, 1)
struct EverythingIpcQueryW {
    DWORD replyHwnd;
    DWORD replyCopyDataMessage;
    DWORD searchFlags;
    DWORD offset;
    DWORD maxResults;
    wchar_t searchString[1];
};

struct EverythingIpcItemW {
    DWORD flags;
    DWORD filenameOffset;
    DWORD pathOffset;
};

struct EverythingIpcListW {
    DWORD totfolders;
    DWORD totfiles;
    DWORD totitems;
    DWORD numfolders;
    DWORD numfiles;
    DWORD numitems;
    DWORD offset;
    EverythingIpcItemW items[1];
};
#pragma pack(pop)

struct QueryReplyState {
    HWND expectedSender = nullptr;
    bool received = false;
    quint32 totalItems = 0;
    QVector<EverythingSearchEntry> entries;
};

LRESULT CALLBACK everythingReplyWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_COPYDATA) {
        auto* state = reinterpret_cast<QueryReplyState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        const auto* cds = reinterpret_cast<const COPYDATASTRUCT*>(lParam);
        const HWND senderHwnd = reinterpret_cast<HWND>(wParam);
        if (state != nullptr && state->expectedSender != nullptr &&
            senderHwnd == state->expectedSender && cds != nullptr &&
            cds->dwData == kEverythingReplyMessageId &&
            cds->lpData != nullptr &&
            cds->cbData >= sizeof(EverythingIpcListW) - sizeof(EverythingIpcItemW)) {
            const auto* base = static_cast<const unsigned char*>(cds->lpData);
            const auto* list = reinterpret_cast<const EverythingIpcListW*>(base);
            state->received = true;
            state->totalItems = list->totitems;

            const DWORD maxSafeItems = static_cast<DWORD>(
                (cds->cbData - offsetof(EverythingIpcListW, items)) / sizeof(EverythingIpcItemW));
            const DWORD count = std::min(list->numitems, maxSafeItems);
            state->entries.reserve(static_cast<int>(count));

            auto readWideAt = [base, size = cds->cbData](DWORD offset) -> QString {
                if (offset >= size) {
                    return {};
                }
                const auto* ptr = reinterpret_cast<const wchar_t*>(base + offset);
                const size_t maxChars = (size - offset) / sizeof(wchar_t);
                size_t len = 0;
                while (len < maxChars && ptr[len] != L'\0') {
                    ++len;
                }
                return QString::fromWCharArray(ptr, static_cast<int>(len));
            };

            for (DWORD i = 0; i < count; ++i) {
                const auto& item = list->items[i];
                EverythingSearchEntry entry;
                entry.name = readWideAt(item.filenameOffset);
                entry.directory = QDir::toNativeSeparators(readWideAt(item.pathOffset));
                entry.isFolder = (item.flags & kItemFlagFolder) != 0;
                entry.fullPath = entry.directory.isEmpty()
                                     ? entry.name
                                     : QDir::toNativeSeparators(entry.directory + QLatin1Char('\\') +
                                                                entry.name);
                if (!entry.fullPath.isEmpty() &&
                    !entry.fullPath.startsWith(QStringLiteral("\\\\")) &&
                    !entry.fullPath.startsWith(QStringLiteral("//"))) {
                    const QFileInfo fi(entry.fullPath);
                    entry.sizeBytes = entry.isFolder ? -1 : fi.size();
                    entry.modifiedLocal = fi.lastModified();
                }
                state->entries.push_back(std::move(entry));
            }
            return TRUE;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

HWND findEverythingIpcWindow() {
    if (HWND hwnd = FindWindowW(kEverythingWindowClass, nullptr)) {
        return hwnd;
    }
    return FindWindowW(L"EVERYTHING_TASKBAR_NOTIFICATION_(1.5a)", nullptr);
}

ATOM ensureReplyWindowClass() {
    static const ATOM atom = []() -> ATOM {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = everythingReplyWndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"SnapXEverythingReplyWindow";
        return RegisterClassExW(&wc);
    }();
    return atom;
}
#endif
} // namespace

bool EverythingSearchClient::isAvailable() {
#ifdef Q_OS_WIN
    return findEverythingIpcWindow() != nullptr;
#else
    return false;
#endif
}

EverythingSearchResult EverythingSearchClient::search(const QString& query,
                                                    const EverythingSearchOptions& options) {
    EverythingSearchResult result;
#ifdef Q_OS_WIN
    QElapsedTimer timer;
    timer.start();

    const HWND everythingHwnd = findEverythingIpcWindow();
    if (everythingHwnd == nullptr) {
        result.available = false;
        return result;
    }
    result.available = true;

    const QString trimmed = query.trimmed();
    if (trimmed.isEmpty()) {
        result.succeeded = true;
        return result;
    }

    const ATOM clsAtom = ensureReplyWindowClass();
    if (clsAtom == 0) {
        return result;
    }

    QueryReplyState state;
    state.expectedSender = everythingHwnd;
    const HWND replyHwnd = CreateWindowExW(
        0, MAKEINTATOM(clsAtom), L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr,
        GetModuleHandleW(nullptr), nullptr);
    if (replyHwnd == nullptr) {
        return result;
    }
    ChangeWindowMessageFilterEx(replyHwnd, WM_COPYDATA, MSGFLT_ALLOW, nullptr);
    SetWindowLongPtrW(replyHwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&state));

    const std::wstring wQuery = trimmed.toStdWString();
    const size_t queryChars = wQuery.size() + 1;
    const size_t bufferBytes =
        offsetof(EverythingIpcQueryW, searchString) + queryChars * sizeof(wchar_t);
    std::vector<unsigned char> buffer(bufferBytes, 0);
    auto* ipcQuery = reinterpret_cast<EverythingIpcQueryW*>(buffer.data());
    ipcQuery->replyHwnd = static_cast<DWORD>(reinterpret_cast<quintptr>(replyHwnd));
    ipcQuery->replyCopyDataMessage = kEverythingReplyMessageId;
    ipcQuery->searchFlags = (options.matchCase ? kFlagMatchCase : 0) |
                            (options.matchWholeWord ? kFlagMatchWholeWord : 0) |
                            (options.matchPath ? kFlagMatchPath : 0) |
                            (options.regex ? kFlagRegex : 0);
    ipcQuery->offset = 0;
    ipcQuery->maxResults = options.maxResults;
    std::memcpy(ipcQuery->searchString, wQuery.c_str(), queryChars * sizeof(wchar_t));

    COPYDATASTRUCT cds{};
    cds.dwData = kEverythingCopyDataQueryW;
    cds.cbData = static_cast<DWORD>(bufferBytes);
    cds.lpData = buffer.data();

    DWORD_PTR sendResult = 0;
    const LRESULT ok = SendMessageTimeoutW(
        everythingHwnd, WM_COPYDATA, reinterpret_cast<WPARAM>(replyHwnd),
        reinterpret_cast<LPARAM>(&cds), SMTO_ABORTIFHUNG, 1500, &sendResult);
    if (ok != 0 && !state.received) {
        const ULONGLONG deadline = GetTickCount64() + 1500;
        while (!state.received) {
            MSG msg{};
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            if (state.received) {
                break;
            }
            const ULONGLONG now = GetTickCount64();
            if (now >= deadline) {
                break;
            }
            MsgWaitForMultipleObjects(0, nullptr, FALSE,
                                      static_cast<DWORD>(std::min<ULONGLONG>(deadline - now, 50)),
                                      QS_ALLINPUT);
        }
    }
    DestroyWindow(replyHwnd);

    result.elapsedMs = timer.elapsed();
    if (ok != 0 && state.received) {
        result.succeeded = true;
        result.totalItems = state.totalItems;
        result.entries = std::move(state.entries);
    }
#else
    Q_UNUSED(query);
    Q_UNUSED(options);
#endif
    return result;
}

} // namespace snow_shot::platform::windows

// SPDX-License-Identifier: GPL-3.0-or-later
#include "media/web.h"

#include <winhttp.h>

#include <atomic>
#include <list>
#include <map>
#include <utility>

#include "common/message_window.h"

namespace media::web {
namespace {

constexpr UINT kEnded = WM_APP;              // wParam: number of the download, lParam: whether it succeeded
constexpr size_t kMaxActive = 6, kMaxKept = 64'000'000;
constexpr int kStepLimit = 10'000;           // for the name, the connection and each part, in milliseconds
constexpr ULONGLONG kLimit = 30'000, kInUse = 60'000;

// One download. WinHTTP calls OnStatus from its own threads, but never twice at the same time.
struct Download {
    int number = 0;
    HINTERNET connection = nullptr, request = nullptr;
    ULONGLONG started = 0;
    std::shared_ptr<std::string> data = std::make_shared<std::string>();
    size_t length = 0;                       // as the server says, or 0. WinHTTP does not report a connection that ends early.
    bool ended = false;
    char buffer[65536];
};
struct Entry {
    File file;
    ULONGLONG used = 0;
};

HINSTANCE g_instance = nullptr;
LRESULT CALLBACK WindowProc(HWND h, UINT msg, WPARAM w, LPARAM l);
common::message_window::MessageWindow g_window(L"NppInlineMarkdownWeb", WindowProc);  // for messages from OnStatus
void (*g_changed)() = nullptr;
HINTERNET g_session = nullptr;
std::atomic<int> g_open = 0;                 // requests that WinHTTP can still call back for
int g_number = 0;
std::map<std::wstring, Entry> g_files;
std::list<std::wstring> g_waiting;
std::map<int, std::pair<std::wstring, Download*>> g_active;

// Tells the window that the download is over. Only the first call counts.
void End(Download& d, bool ok) {
    if (std::exchange(d.ended, true)) return;
    PostMessageW(g_window.Handle(), kEnded, static_cast<WPARAM>(d.number), ok);
}

// Asks for the next part.
void Read(Download& d) {
    if (!WinHttpReadData(d.request, d.buffer, sizeof d.buffer, nullptr)) End(d, false);
}

// Called by WinHTTP after each step of a download
void CALLBACK OnStatus(HINTERNET handle, DWORD_PTR context, DWORD status, void*, DWORD length) {
    if (!context) return;
    Download& d = *reinterpret_cast<Download*>(context);
    if (handle != d.request) return;
    switch (status) {
    case WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE:
        if (!WinHttpReceiveResponse(handle, nullptr)) End(d, false);
        break;
    case WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE: {
        DWORD code = 0, size = sizeof code;
        WinHttpQueryHeaders(handle, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &size, nullptr);
        DWORD content = 0;
        size = sizeof content;
        if (WinHttpQueryHeaders(handle, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &content, &size, nullptr)) d.length = content;
        if (code == HTTP_STATUS_OK && d.length <= kMaxSize) Read(d);
        else End(d, false);
        break;
    }
    case WINHTTP_CALLBACK_STATUS_READ_COMPLETE:
        if (!length) {
            End(d, !d.data->empty() && d.data->size() >= d.length);
        } else if (d.data->size() + length > kMaxSize || GetTickCount64() - d.started > kLimit) {
            End(d, false);
        } else {
            d.data->append(d.buffer, length);
            Read(d);
        }
        break;
    case WINHTTP_CALLBACK_STATUS_REQUEST_ERROR:
        End(d, false);
        break;
    case WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING:  // the last call
        delete &d;
        --g_open;
        break;
    }
}

// Characters outside ASCII are sent as UTF-8.
std::wstring Encode(const std::wstring& s) {
    std::wstring out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] < 0x80) {
            out += s[i];
            continue;
        }
        const int units = IS_HIGH_SURROGATE(s[i]) && i + 1 < s.size() ? 2 : 1;
        char bytes[8] = {};
        const int count = WideCharToMultiByte(CP_UTF8, 0, s.data() + i, units, bytes, sizeof bytes, nullptr, nullptr);
        for (int k = 0; k < count; ++k) {
            wchar_t code[4] = {};
            swprintf_s(code, L"%%%02X", static_cast<unsigned char>(bytes[k]));
            out += code;
        }
        i += static_cast<size_t>(units) - 1;
    }
    return out;
}

void SetOption(HINTERNET handle, DWORD option, DWORD value) { WinHttpSetOption(handle, option, &value, sizeof value); }

// Starts a download with this number. Returns false if that is not possible.
bool Start(const std::wstring& address, int number) {
    if (!g_session) {
        g_session = WinHttpOpen(L"NppInlineMarkdown", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS,
                                WINHTTP_FLAG_ASYNC);
        if (!g_session) return false;
        WinHttpSetTimeouts(g_session, kStepLimit, kStepLimit, kStepLimit, kStepLimit);
        SetOption(g_session, WINHTTP_OPTION_REDIRECT_POLICY, WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP);
        SetOption(g_session, WINHTTP_OPTION_DECOMPRESSION, WINHTTP_DECOMPRESSION_FLAG_ALL);
        WinHttpSetStatusCallback(g_session, OnStatus, WINHTTP_CALLBACK_FLAG_ALL_COMPLETIONS | WINHTTP_CALLBACK_FLAG_HANDLES, 0);
    }
    const std::wstring sent = address.substr(0, address.find(L'#'));
    URL_COMPONENTS parts{.dwStructSize = sizeof parts};
    parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(sent.c_str(), 0, 0, &parts)) return false;
    const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    std::wstring path = Encode(std::wstring(parts.lpszUrlPath, parts.dwUrlPathLength) + std::wstring(parts.lpszExtraInfo, parts.dwExtraInfoLength));
    if (!path.starts_with(L'/')) path.insert(0, L"/");
    const HINTERNET connection = WinHttpConnect(g_session, host.c_str(), parts.nPort, 0);
    const wchar_t* types[] = {L"image/*", nullptr};
    const HINTERNET request = connection ? WinHttpOpenRequest(connection, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, types,
                                                              parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : nullptr;
    if (!request) {
        if (connection) WinHttpCloseHandle(connection);
        return false;
    }
    SetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION);
    auto* const d = new Download;
    d->number = number;
    d->connection = connection;
    d->request = request;
    d->started = GetTickCount64();
    DWORD_PTR context = reinterpret_cast<DWORD_PTR>(d);
    WinHttpSetOption(request, WINHTTP_OPTION_CONTEXT_VALUE, &context, sizeof context);
    ++g_open;
    g_active[number] = {address, d};
    if (!WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, context)) End(*d, false);
    return true;
}

// The download is deleted in OnStatus.
void Stop(const Download* d) {
    const HINTERNET request = d->request, connection = d->connection;
    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connection);
}

// Forgets the files used longest ago if there are too many, but none that may still be in use.
void RemoveOld() {
    const ULONGLONG now = GetTickCount64();
    size_t size = 0;
    for (const auto& [address, entry] : g_files)
        if (entry.file.data) size += entry.file.data->size();
    while (size > kMaxKept) {
        auto oldest = g_files.end();
        for (auto it = g_files.begin(); it != g_files.end(); ++it)
            if (it->second.file.data && (oldest == g_files.end() || it->second.used < oldest->second.used)) oldest = it;
        if (oldest == g_files.end() || now - oldest->second.used < kInUse) return;
        size -= oldest->second.file.data->size();
        g_files.erase(oldest);
    }
}

// Starts waiting downloads as long as there are not too many at once.
void StartNext() {
    while (!g_waiting.empty() && g_active.size() < kMaxActive) {
        const std::wstring address = std::move(g_waiting.front());
        g_waiting.pop_front();
        Entry& entry = g_files[address];
        entry.file.number = ++g_number;
        if (!Start(address, g_number)) entry.file.state = State::Failed;
    }
}

LRESULT CALLBACK WindowProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg != kEnded) return DefWindowProcW(h, msg, w, l);
    const auto found = g_active.find(static_cast<int>(w));
    if (found == g_active.end()) return 0;  // stopped meanwhile
    const auto [address, download] = found->second;
    g_active.erase(found);
    Entry& entry = g_files[address];
    entry.file.state = l ? State::Ready : State::Failed;
    if (l) entry.file.data = download->data;
    Stop(download);
    RemoveOld();
    StartNext();
    if (g_changed) g_changed();
    return 0;
}

}  // namespace

void Init(HINSTANCE instance, void (*changed)()) {
    g_instance = instance;
    g_changed = changed;
}

File Find(const std::wstring& address, bool load) {
    auto it = g_files.find(address);
    if (it == g_files.end()) {
        if (!load) return {};
        g_window.Open(g_instance);
        it = g_files.emplace(address, Entry{}).first;
        g_waiting.push_back(address);
        StartNext();
    }
    it->second.used = GetTickCount64();
    return it->second.file;
}

void Clear() {
    g_waiting.clear();
    for (const auto& [number, active] : std::exchange(g_active, {})) Stop(active.second);
    g_files.clear();
}

void Close() {
    g_changed = nullptr;
    Clear();
    if (g_session) WinHttpCloseHandle(g_session);
    g_session = nullptr;
    // WinHTTP must not call into the DLL any more.
    for (int i = 0; g_open && i < 500; ++i) Sleep(10);
    g_window.Close();
}

}  // namespace media::web

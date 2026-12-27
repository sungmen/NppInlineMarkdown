// SPDX-License-Identifier: GPL-3.0-or-later
// Draws in a hidden browser (Microsoft Edge WebView2). It starts with the first picture and ends when none has been drawn for a while.
// It gets only the page, Mermaid and MathJax, all from the DLL, and cannot load anything else.
#include "media/browser.h"

#include <shlwapi.h>
#include <wincrypt.h>
#include <wrl.h>
#include <WebView2.h>
#include <WebView2EnvironmentOptions.h>

#include <cwchar>
#include <list>
#include <utility>

#include "media/browser_ids.h"

namespace media::browser {
namespace {

using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;
using picture::Drawing;

constexpr wchar_t kHostClass[] = L"NppInlineMarkdownBrowser", kPage[] = L"https://page.invalid/";
constexpr UINT_PTR kLimitTimer = 1, kIdleTimer = 2;
constexpr UINT kStartLimit = 30'000, kDrawLimit = 15'000, kIdle = 60'000;
constexpr UINT kEnded = WM_APP;             // the browser has ended by itself
constexpr RECT kDefaultBounds{0, 0, 1200, 800};

HINSTANCE g_instance = nullptr;
std::wstring g_folder;
HWND g_host = nullptr;                      // never shown
ComPtr<ICoreWebView2Environment> g_environment;
ComPtr<ICoreWebView2Controller> g_controller;
ComPtr<ICoreWebView2> g_web;
unsigned g_session = 0;                     // answers for an earlier browser are ignored
bool g_ready = false;
int g_attempts = 0;                         // how often the browser ended during the same drawing
struct Job {
    std::wstring message;                   // as browser.html understands it
    std::function<void(const Drawing&)> done;
};
std::list<Job> g_jobs;                      // the first one is being drawn

void Start();
void Begin();

// Closes the browser. The drawings that are waiting stay in the list.
void Stop() {
    ++g_session;
    g_ready = false;
    if (g_controller) g_controller->Close();
    g_web.Reset();
    g_controller.Reset();
    g_environment.Reset();
    if (!g_host) return;
    KillTimer(g_host, kLimitTimer);
    KillTimer(g_host, kIdleTimer);
}

// Hands over the first drawing and goes on with the next.
void Finish(const Drawing& drawing) {
    if (g_jobs.empty()) return;
    const auto done = std::move(g_jobs.front().done);
    g_jobs.pop_front();
    g_attempts = 0;
    KillTimer(g_host, kLimitTimer);
    SetTimer(g_host, kIdleTimer, kIdle, nullptr);
    if (!g_jobs.empty()) Begin();
    done(drawing);
}

// Gives up on all drawings, because the browser cannot be started.
void Unavailable() {
    Stop();
    g_attempts = 0;
    const auto jobs = std::exchange(g_jobs, {});
    for (const Job& job : jobs) job.done({.unavailable = true});
}

// The browser does not answer or has ended. Tries once more, because the picture may not be the reason.
void Restart() {
    const bool starting = !g_ready;
    Stop();
    if (g_jobs.empty()) return;
    if (++g_attempts < 2) Start();
    else if (starting) Unavailable();
    else Finish({});
}

LRESULT CALLBACK HostProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == kEnded && w == g_session) Restart();
    if (msg == WM_TIMER && w == kLimitTimer) Restart();
    if (msg == WM_TIMER && w == kIdleTimer && g_jobs.empty()) Stop();
    return DefWindowProcW(h, msg, w, l);
}

// A file built into the DLL
ComPtr<IStream> Resource(int id) {
    const HRSRC found = FindResourceW(g_instance, MAKEINTRESOURCEW(id), RT_RCDATA);
    const HGLOBAL loaded = found ? LoadResource(g_instance, found) : nullptr;
    ComPtr<IStream> stream;
    if (loaded) stream.Attach(SHCreateMemStream(static_cast<const BYTE*>(LockResource(loaded)), SizeofResource(g_instance, found)));
    return stream;
}

// Copies a text that WebView2 has allocated, and frees it.
std::wstring Take(LPWSTR text) {
    const std::wstring copy = text ? text : L"";
    CoTaskMemFree(text);
    return copy;
}

// Sends the first drawing to the page.
void Post() {
    KillTimer(g_host, kIdleTimer);
    SetTimer(g_host, kLimitTimer, kDrawLimit, nullptr);
    g_web->PostWebMessageAsString(g_jobs.front().message.c_str());
}

// The size of the page may still be the old one, so check it.
void Capture(int width, int height, int natural, int tries) {
    ComPtr<IStream> file;
    file.Attach(SHCreateMemStream(nullptr, 0));
    const unsigned session = g_session;
    g_web->CapturePreview(COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_PNG, file.Get(),
        Callback<ICoreWebView2CapturePreviewCompletedHandler>([=](HRESULT result) {
            if (session != g_session) return S_OK;
            file->Seek({}, STREAM_SEEK_SET, nullptr);
            const auto picture = SUCCEEDED(result) ? picture::Decode(file.Get(), {.width = width}).picture : nullptr;
            if (picture && picture->width == width && picture->height == height) Finish({picture, natural});
            else if (tries > 1) Capture(width, height, natural, tries - 1);
            else Finish({});
            return S_OK;
        }).Get());
}

// The page says that it is ready, or that a picture is drawn and how large it is.
void OnMessage(const std::wstring& message) {
    if (message == L"ready") {
        g_ready = true;
        if (!g_jobs.empty()) Post();
        return;
    }
    if (g_jobs.empty()) return;
    int width = 0, height = 0, natural = 0;
    if (swscanf_s(message.c_str(), L"drawn %d %d %d", &width, &height, &natural) != 3 || width <= 0 || height <= 0) {
        Finish({});
        return;
    }
    g_controller->put_Bounds({0, 0, width, height});
    Capture(width, height, natural, 5);
}

// Answers what the page loads with the files in the DLL, and refuses everything else.
HRESULT OnRequest(ICoreWebView2WebResourceRequestedEventArgs* args) {
    ComPtr<ICoreWebView2WebResourceRequest> request;
    args->get_Request(&request);
    LPWSTR uri = nullptr;
    request->get_Uri(&uri);
    const std::wstring address = Take(uri);
    const int id = address == kPage                                  ? IDR_BROWSER_PAGE
                   : address == std::wstring(kPage) + L"mermaid.js" ? IDR_MERMAID_SCRIPT
                   : address == std::wstring(kPage) + L"mathjax.js" ? IDR_MATHJAX_SCRIPT
                                                                    : 0;
    ComPtr<ICoreWebView2WebResourceResponse> response;
    g_environment->CreateWebResourceResponse(id ? Resource(id).Get() : nullptr, id ? 200 : 403, id ? L"OK" : L"Forbidden",
        id == IDR_BROWSER_PAGE ? L"Content-Type: text/html; charset=utf-8" : L"Content-Type: text/javascript; charset=utf-8", &response);
    return args->put_Response(response.Get());
}

// Sets up a new browser so that it can only show the page in the DLL, and loads that page.
void Prepare(unsigned session) {
    g_controller->get_CoreWebView2(&g_web);
    ComPtr<ICoreWebView2Controller3> scale;
    if (SUCCEEDED(g_controller.As(&scale))) {  // the page makes the size itself
        scale->put_ShouldDetectMonitorScaleChanges(FALSE);
        scale->put_RasterizationScale(1);
    }
    ComPtr<ICoreWebView2Settings> settings;
    g_web->get_Settings(&settings);
    settings->put_AreDevToolsEnabled(FALSE);
    settings->put_AreDefaultScriptDialogsEnabled(FALSE);
    settings->put_AreHostObjectsAllowed(FALSE);
    // The only page comes from the DLL, so do not ask Microsoft (SmartScreen) about it.
    ComPtr<ICoreWebView2Settings8> reputation;
    if (SUCCEEDED(settings.As(&reputation))) reputation->put_IsReputationCheckingRequired(FALSE);
    g_web->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>(
        [session](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) {
            LPWSTR text = nullptr;
            if (session == g_session && SUCCEEDED(args->TryGetWebMessageAsString(&text))) OnMessage(Take(text));
            return S_OK;
        }).Get(), nullptr);
    g_web->AddWebResourceRequestedFilter(L"*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
    g_web->add_WebResourceRequested(Callback<ICoreWebView2WebResourceRequestedEventHandler>(
        [session](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) {
            return session == g_session ? OnRequest(args) : S_OK;
        }).Get(), nullptr);
    g_web->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>(
        [](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) {
            LPWSTR uri = nullptr;
            args->get_Uri(&uri);
            return Take(uri) == kPage ? S_OK : args->put_Cancel(TRUE);
        }).Get(), nullptr);
    g_web->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>(
        [](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) { return args->put_Handled(TRUE); }).Get(), nullptr);
    g_web->add_ProcessFailed(Callback<ICoreWebView2ProcessFailedEventHandler>(
        [session](ICoreWebView2*, ICoreWebView2ProcessFailedEventArgs*) {
            PostMessageW(g_host, kEnded, session, 0);  // the browser must not be closed while it is calling
            return S_OK;
        }).Get(), nullptr);
    g_controller->put_Bounds(kDefaultBounds);
    g_controller->put_IsVisible(TRUE);  // otherwise nothing is painted, although its window is hidden
    g_web->Navigate(kPage);
}

// Starts the browser. This goes on in the background.
void Start() {
    if (!g_host) {
        WNDCLASSW wc{};
        wc.lpfnWndProc = HostProc;
        wc.hInstance = g_instance;
        wc.lpszClassName = kHostClass;
        RegisterClassW(&wc);
        g_host = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kHostClass, L"", WS_POPUP, 0, 0, kDefaultBounds.right,
                                 kDefaultBounds.bottom, nullptr, nullptr, g_instance, nullptr);
    }
    SetTimer(g_host, kLimitTimer, kStartLimit, nullptr);
    const unsigned session = g_session;
    const auto options = Microsoft::WRL::Make<CoreWebView2EnvironmentOptions>();
    // As in overlay.cpp, do not wait for a GPU that another program keeps busy.
    options->put_AdditionalBrowserArguments(L"--disable-gpu --disable-background-networking --disable-component-update");
    options->put_IsCustomCrashReportingEnabled(TRUE);  // nothing is sent if it crashes
    const HRESULT result = g_folder.empty() ? E_FAIL : CreateCoreWebView2EnvironmentWithOptions(nullptr, g_folder.c_str(), options.Get(),
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>([session](HRESULT error, ICoreWebView2Environment* environment) {
            if (session != g_session) return S_OK;
            if (FAILED(error) || !environment) return Unavailable(), S_OK;
            g_environment = environment;
            environment->CreateCoreWebView2Controller(g_host,
                Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>([session](HRESULT failed, ICoreWebView2Controller* controller) {
                    if (session != g_session) {
                        if (controller) controller->Close();
                        return S_OK;
                    }
                    if (FAILED(failed) || !controller) return Unavailable(), S_OK;
                    g_controller = controller;
                    Prepare(session);
                    return S_OK;
                }).Get());
            return S_OK;
        }).Get());
    if (FAILED(result)) PostMessageW(g_host, kEnded, session, 0);  // such as when WebView2 is not installed
}

// Draws the first drawing, now or as soon as the browser is ready.
void Begin() {
    if (g_ready) Post();
    else if (!g_environment) Start();
}

// Puts a drawing at the end of the list. type: what browser.html should do with source
void Add(const wchar_t* type, const std::wstring& source, const picture::Look& look, std::function<void(const Drawing&)> done) {
    const auto name = [](COLORREF color) {
        wchar_t text[8] = {};
        swprintf_s(text, L"#%02x%02x%02x", GetRValue(color), GetGValue(color), GetBValue(color));
        return std::wstring(text);
    };
    g_jobs.push_back({std::wstring(type) + L' ' + name(look.back) + L' ' + name(look.fore) + L' ' + std::to_wstring(look.percent) + L' ' +
                          std::to_wstring(look.width) + L'\n' + source,
                      std::move(done)});
    if (g_jobs.size() == 1) Begin();
}

void DrawDiagram(const std::wstring& source, const picture::Look& look, std::function<void(const Drawing&)> done) {
    Add(look.dark ? L"dark" : L"default", source, look, std::move(done));
}

void DrawFormula(const std::wstring& source, const picture::Look& look, std::function<void(const Drawing&)> done) {
    Add(L"math", source, look, std::move(done));
}

}  // namespace

picture::Store g_diagrams(DrawDiagram), g_formulas(DrawFormula);

// The bytes are passed on as they are, because the file itself says how its text is encoded.
void DrawSvg(const std::string& svg, const picture::Look& look, std::function<void(const Drawing&)> done) {
    constexpr DWORD kFormat = CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF;
    const auto* const bytes = reinterpret_cast<const BYTE*>(svg.data());
    DWORD length = 0;
    CryptBinaryToStringW(bytes, static_cast<DWORD>(svg.size()), kFormat, nullptr, &length);
    std::wstring text(length, L'\0');
    if (!length || !CryptBinaryToStringW(bytes, static_cast<DWORD>(svg.size()), kFormat, text.data(), &length)) text.clear();
    text.resize(text.empty() ? 0 : length);
    Add(L"svg", text, look, std::move(done));
}

void Init(HINSTANCE instance, const std::wstring& folder) {
    g_instance = instance;
    g_folder = folder;
}

void Close() {
    g_diagrams.Close();
    g_formulas.Close();
    g_jobs.clear();
    Stop();
    if (g_host) DestroyWindow(g_host);
    g_host = nullptr;
    UnregisterClassW(kHostClass, g_instance);
}

}  // namespace media::browser

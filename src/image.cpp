// SPDX-License-Identifier: GPL-3.0-or-later
#include "image.h"

#include <shlwapi.h>
#include <wrl/client.h>

#include <memory>
#include <string_view>
#include <utility>

#include "browser.h"
#include "web.h"

namespace image {
namespace {

using picture::Drawing;

constexpr wchar_t kWindowClass[] = L"NppInlineMarkdownImage";
constexpr UINT kReady = WM_APP;
constexpr wchar_t kWeb = L'w';  // starts the source of an image from the web

HINSTANCE g_instance = nullptr;
HWND g_window = nullptr;     // only for messages from the thread
HANDLE g_thread = nullptr;   // one at a time
// Used by the thread until it has posted kReady
std::wstring g_path;
std::shared_ptr<const std::string> g_data;  // of an image from the web, instead of the path
picture::Look g_look;
Drawing g_drawing;
std::string g_svg;           // what was read if it is SVG, which Windows cannot decode
std::function<void(const Drawing&)> g_done;

void Wait() {
    if (!g_thread) return;
    WaitForSingleObject(g_thread, INFINITE);
    CloseHandle(g_thread);
    g_thread = nullptr;
}

LRESULT CALLBACK WindowProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg != kReady) return DefWindowProcW(h, msg, w, l);
    Wait();
    g_data.reset();
    const auto done = std::exchange(g_done, nullptr);
    if (!done) return 0;
    const std::string svg = std::exchange(g_svg, {});
    if (svg.empty()) done(std::exchange(g_drawing, {}));
    // Other images can still be shown without the browser.
    else browser::DrawSvg(svg, g_look, [done](const Drawing& drawing) { done({drawing.picture, drawing.natural}); });
    return 0;
}

// The whole file if it seems to be SVG
std::string ReadSvg(IStream* file) {
    STATSTG info{};
    if (FAILED(file->Stat(&info, STATFLAG_NONAME)) || !info.cbSize.QuadPart || info.cbSize.QuadPart > web::kMaxSize) return {};
    std::string text(static_cast<size_t>(info.cbSize.QuadPart), '\0');
    ULONG read = 0;
    if (FAILED(file->Seek({}, STREAM_SEEK_SET, nullptr)) || FAILED(file->Read(text.data(), static_cast<ULONG>(text.size()), &read))) return {};
    text.resize(read);
    return text.find('\0') == std::string::npos && text.find("<svg") != std::string::npos ? text : std::string();
}

DWORD WINAPI Read(void*) {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    {
        Microsoft::WRL::ComPtr<IStream> file;
        if (g_data) file.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(g_data->data()), static_cast<UINT>(g_data->size())));
        else SHCreateStreamOnFileEx(g_path.c_str(), STGM_READ | STGM_SHARE_DENY_NONE, 0, FALSE, nullptr, &file);
        if (file) g_drawing = picture::Decode(file.Get(), g_look);
        if (file && !g_drawing.picture) g_svg = ReadSvg(file.Get());
    }
    if (SUCCEEDED(com)) CoUninitialize();
    PostMessageW(g_window, kReady, 0, 0);
    return 0;
}

void Make(const std::wstring& source, const picture::Look& look, std::function<void(const Drawing&)> done) {
    if (!g_window) {
        WNDCLASSW wc{};
        wc.lpfnWndProc = WindowProc;
        wc.hInstance = g_instance;
        wc.lpszClassName = kWindowClass;
        RegisterClassW(&wc);
        g_window = CreateWindowExW(0, kWindowClass, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, g_instance, nullptr);
    }
    g_path = source.substr(source.find(L'\n') + 1);
    g_look = look;
    g_drawing = {};
    g_svg.clear();
    g_done = std::move(done);
    if (source[0] == kWeb && !(g_data = web::Find(g_path, false).data)) {
        PostMessageW(g_window, kReady, 0, 0);  // removed meanwhile
        return;
    }
    g_thread = CreateThread(nullptr, 0, Read, nullptr, 0, nullptr);
    if (!g_thread) PostMessageW(g_window, kReady, 0, 0);
}

picture::Store g_images(Make);

// Name of this version of the file, or an empty string if there is no such file
std::wstring Source(const std::wstring& path) {
    WIN32_FILE_ATTRIBUTE_DATA file{};
    if (path.empty() || !GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &file) || (file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return {};
    // A changed file is another picture.
    return std::to_wstring(static_cast<unsigned long long>(file.ftLastWriteTime.dwHighDateTime) << 32 | file.ftLastWriteTime.dwLowDateTime) + L' ' +
           std::to_wstring(static_cast<unsigned long long>(file.nFileSizeHigh) << 32 | file.nFileSizeLow) + L'\n' + path;
}

}  // namespace

void Init(HINSTANCE instance, void (*changed)()) {
    g_instance = instance;
    g_images.Open(changed);
    web::Init(instance, changed);
}

picture::Result Find(const std::wstring& place, bool fromWeb, const picture::Look& look, bool make) {
    std::wstring source;
    if (fromWeb) {
        const web::File file = web::Find(place, make);
        if (file.state == web::State::Unknown) return {};
        if (file.state == web::State::Ready) source = kWeb + std::to_wstring(file.number) + L'\n' + place;
    } else {
        source = Source(place);
    }
    return source.empty() ? picture::Result{picture::State::Failed, nullptr} : g_images.Find(source, look, make);
}

void Close() {
    web::Close();
    g_images.Close();
    Wait();
    g_done = nullptr;
    if (g_window) DestroyWindow(g_window);
    g_window = nullptr;
    UnregisterClassW(kWindowClass, g_instance);
}

}  // namespace image

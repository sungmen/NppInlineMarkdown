// SPDX-License-Identifier: GPL-3.0-or-later
#include "image.h"

#include <shlwapi.h>
#include <wrl/client.h>

#include <utility>

namespace image {
namespace {

using picture::Drawing;

constexpr wchar_t kWindowClass[] = L"NppInlineMarkdownImage";
constexpr UINT kReady = WM_APP;

HINSTANCE g_instance = nullptr;
HWND g_window = nullptr;     // only for messages from the thread
HANDLE g_thread = nullptr;   // one at a time
// Used by the thread until it has posted kReady
std::wstring g_path;
picture::Look g_look;
Drawing g_drawing;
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
    const auto done = std::exchange(g_done, nullptr);
    if (done) done(std::exchange(g_drawing, {}));
    return 0;
}

DWORD WINAPI Read(void*) {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    {
        Microsoft::WRL::ComPtr<IStream> file;
        if (SUCCEEDED(SHCreateStreamOnFileEx(g_path.c_str(), STGM_READ | STGM_SHARE_DENY_NONE, 0, FALSE, nullptr, &file)))
            g_drawing = picture::Decode(file.Get(), g_look);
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
    g_done = std::move(done);
    g_thread = CreateThread(nullptr, 0, Read, nullptr, 0, nullptr);
    if (!g_thread) PostMessageW(g_window, kReady, 0, 0);
}

}  // namespace

picture::Store g_images(Make);

void Init(HINSTANCE instance) { g_instance = instance; }

std::wstring Source(const std::wstring& path) {
    WIN32_FILE_ATTRIBUTE_DATA file{};
    if (path.empty() || !GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &file) || (file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return {};
    // A changed file is another picture.
    return std::to_wstring(static_cast<unsigned long long>(file.ftLastWriteTime.dwHighDateTime) << 32 | file.ftLastWriteTime.dwLowDateTime) + L' ' +
           std::to_wstring(static_cast<unsigned long long>(file.nFileSizeHigh) << 32 | file.nFileSizeLow) + L'\n' + path;
}

void Close() {
    g_images.Close();
    Wait();
    g_done = nullptr;
    if (g_window) DestroyWindow(g_window);
    g_window = nullptr;
    UnregisterClassW(kWindowClass, g_instance);
}

}  // namespace image

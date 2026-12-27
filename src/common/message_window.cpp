// SPDX-License-Identifier: GPL-3.0-or-later
#include "common/message_window.h"

namespace common::message_window {

void MessageWindow::Open(HINSTANCE instance) {
    if (window_) return;
    instance_ = instance;
    WNDCLASSW wc{};
    wc.lpfnWndProc = procedure_;
    wc.hInstance = instance;
    wc.lpszClassName = name_;
    RegisterClassW(&wc);
    window_ = CreateWindowExW(0, name_, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, instance, nullptr);
}

void MessageWindow::Close() {
    if (!window_) return;
    DestroyWindow(window_);
    window_ = nullptr;
    UnregisterClassW(name_, instance_);
}

}  // namespace common::message_window

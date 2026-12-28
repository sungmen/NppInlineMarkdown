// SPDX-License-Identifier: GPL-3.0-or-later
// A window that is never shown and only receives messages, such as those that other threads post
#pragma once
#include <windows.h>

namespace common::message_window {

class MessageWindow {
public:
    // name: of the window class. It must be different for each window.
    MessageWindow(const wchar_t* name, WNDPROC procedure) : name_(name), procedure_(procedure) {}
    // Creates the window if it is not there yet.
    void Open(HINSTANCE instance);
    // Must be called before the DLL is unloaded.
    void Close();
    // The window, or null while it is not open
    HWND Handle() const { return window_; }

private:
    const wchar_t* name_;
    WNDPROC procedure_;
    HINSTANCE instance_ = nullptr;
    HWND window_ = nullptr;
};

}  // namespace common::message_window

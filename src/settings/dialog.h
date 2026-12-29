// SPDX-License-Identifier: GPL-3.0-or-later
// The window for choosing the colors and symbol of each element. Every choice is saved at once and shown in the editor.
#pragma once
#include <windows.h>

#include <functional>
#include <string>
#include <vector>

#include "settings/theme.h"

namespace settings::dialog {

// What the window needs from the plugin
struct Host {
    HWND npp = nullptr;
    HINSTANCE instance = nullptr;
    const theme::Theme* theme = nullptr;  // must hold the new values after save succeeds
    COLORREF fg = 0, bg = 0xFFFFFF;       // default colors of the editor
    bool dark = false;
    std::wstring font;                    // name of the editor font
    // Empty changes remove the element's custom settings. On failure, shows a message and returns false.
    std::function<bool(HWND owner, const std::string& element, const std::vector<theme::Change>& changes)> save;
};

bool Korean();  // whether the window is in Korean, which it is when Notepad++ is. Otherwise it is in English

// The element name if "Edit in JSON" was pressed, otherwise an empty string
std::string Show(const Host& host);

}  // namespace settings::dialog

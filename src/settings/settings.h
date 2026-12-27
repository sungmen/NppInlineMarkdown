// SPDX-License-Identifier: GPL-3.0-or-later
// Reads and writes the rendercustom.json next to the DLL
#pragma once
#include <windows.h>

#include <string>
#include <vector>

#include "settings/theme.h"

namespace settings {

// Call first. instance: the DLL, whose folder has the file
void Init(HINSTANCE instance);
// Path of the file, whether it is there or not
std::wstring Path();
// Applies the file, if there is one, over the built-in defaults. On a syntax error, uses only the defaults and returns false.
bool Load(theme::Theme& theme);
// Changes and saves the "custom" section. On failure, shows a message over owner and returns false.
bool SaveCustom(HWND owner, const std::string& element, const std::vector<theme::Change>& changes);

}  // namespace settings

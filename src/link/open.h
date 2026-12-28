// SPDX-License-Identifier: GPL-3.0-or-later
// Opens web addresses, files and headings
#pragma once
#include <windows.h>

#include <string>

#include "link/address.h"
#include "view/view.h"

namespace link::open {

// The file or folder that a target of the kind File means
std::wstring PathOf(const std::wstring& folder, const address::Target& target);
// Opens the address of a link in the document shown in views[which]. Says so on the status bar if it cannot be opened.
void Open(HWND npp, const view::View (&views)[2], int which, const std::string& address);
// Moves the caret there, for footnotes.
void GoTo(const view::View& v, int line, int column);

}  // namespace link::open

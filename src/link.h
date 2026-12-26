// SPDX-License-Identifier: GPL-3.0-or-later
// Where the address of a link leads, and opening it
#pragma once
#include <windows.h>

#include <string>
#include <vector>

namespace view {
struct View;
}

namespace link {

enum class Kind {
    None,     // not opened, such as an unknown scheme or a network path
    Web,      // opened by the program Windows uses for it (http, https, mailto)
    File,     // relative to the folder of the document
    Heading   // in the document itself
};
struct Target {
    Kind kind = Kind::None;
    std::wstring address;  // web address or file path
    std::wstring heading;  // what follows the '#', for a file or the document itself
};

// --- link.cpp: does not depend on Notepad++, so it can be tested on its own ---
Target Parse(const std::wstring& address);
// Whether an image with this address can be loaded: only a web address with https
bool IsSecure(const Target& target);
// Whether a file is shown by the program Windows uses for it instead of Notepad++. Only pictures and PDF, which cannot run anything.
bool IsPicture(const std::wstring& path);
// Index of the heading that GitHub gives this name, or -1. A repeated heading gets -1, -2 and so on at the end.
int FindHeading(const std::vector<std::wstring>& headings, const std::wstring& name);

// --- link_open.cpp ---
std::wstring Wide(const std::string& s, UINT codepage);
// Folder of the document in this view, or an empty string if it is not saved yet
std::wstring Folder(HWND npp, int which);
// The file or folder that a target of the kind File means
std::wstring PathOf(const std::wstring& folder, const Target& target);
// Opens the address of a link in the document shown in views[which]. Says so on the status bar if it cannot be opened.
void Open(HWND npp, const view::View (&views)[2], int which, const std::string& address);
// Moves the caret there, for footnotes.
void GoTo(const view::View& v, int line, int column);

}  // namespace link

// SPDX-License-Identifier: GPL-3.0-or-later
// What Notepad++ knows about the documents that it shows. Views are 0 and 1.
#pragma once
#include <windows.h>

#include <string>

namespace notepad::document {

// The view used last
int CurrentView(HWND npp);
// ID of the document shown in this view, or 0
UINT_PTR Buffer(HWND npp, int view);
// Path of a document. One that is not saved yet has only a name.
std::wstring Path(HWND npp, UINT_PTR buffer);
// Folder of the document shown in this view, or an empty string if it is not saved yet
std::wstring Folder(HWND npp, int view);

}  // namespace notepad::document

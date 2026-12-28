// SPDX-License-Identifier: GPL-3.0-or-later
#include "notepad/document.h"

#include <tchar.h>

#include <filesystem>

#include "PluginInterface.h"

namespace notepad::document {

int CurrentView(HWND npp) {
    int view = 0;
    SendMessage(npp, NPPM_GETCURRENTSCINTILLA, 0, reinterpret_cast<LPARAM>(&view));
    return view == 1;
}

UINT_PTR Buffer(HWND npp, int view) {
    const auto index = SendMessage(npp, NPPM_GETCURRENTDOCINDEX, 0, view);
    return index < 0 ? 0 : static_cast<UINT_PTR>(SendMessage(npp, NPPM_GETBUFFERIDFROMPOS, static_cast<WPARAM>(index), view));
}

std::wstring Path(HWND npp, UINT_PTR buffer) {
    const auto length = SendMessage(npp, NPPM_GETFULLPATHFROMBUFFERID, buffer, 0);
    if (length <= 0) return {};
    std::wstring path(static_cast<size_t>(length) + 1, L'\0');
    SendMessage(npp, NPPM_GETFULLPATHFROMBUFFERID, buffer, reinterpret_cast<LPARAM>(path.data()));
    path.resize(static_cast<size_t>(length));
    return path;
}

std::wstring Folder(HWND npp, int view) { return std::filesystem::path(Path(npp, Buffer(npp, view))).parent_path(); }

}  // namespace notepad::document

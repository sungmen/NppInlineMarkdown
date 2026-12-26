// SPDX-License-Identifier: GPL-3.0-or-later
#include "language.h"

#include <tchar.h>

#include <map>
#include <string>

#include "PluginInterface.h"

namespace language {

namespace menu {

// Command numbers assigned to user-defined languages in Notepad++'s menuCmdID.h
constexpr UINT kUserFirst = 46181, kUserLast = 46210;

// The command of the user-defined language used by the current document, or 0
UINT CheckedUserLanguage(HWND npp) {
    const auto main = reinterpret_cast<HMENU>(SendMessage(npp, NPPM_GETMENUHANDLE, NPPMAINMENU, 0));
    for (UINT id = kUserFirst; id <= kUserLast; ++id) {
        const UINT state = GetMenuState(main, id, MF_BYCOMMAND);
        if (state != static_cast<UINT>(-1) && (state & MF_CHECKED)) return id;
    }
    return 0;
}

// User-defined languages whose name starts with "Markdown". The one for dark mode is "Markdown (preinstalled dark mode)".
bool IsMarkdownItem(HWND npp, UINT id) {
    wchar_t name[64] = {};
    GetMenuStringW(reinterpret_cast<HMENU>(SendMessage(npp, NPPM_GETMENUHANDLE, NPPMAINMENU, 0)), id, name, 64, MF_BYCOMMAND);
    std::wstring text;
    for (const wchar_t c : name)
        if (c != L'&') text += c;
    return _wcsnicmp(text.c_str(), L"markdown", 8) == 0;
}

}  // namespace menu

// The Language menu only tells the language of the current document, so remember it for the document in the other view.
static std::map<UINT_PTR, bool> g_known;

void Forget(UINT_PTR buffer) { g_known.erase(buffer); }

// Extensions that Notepad++ opens as Markdown by default
static bool HasMarkdownExtension(HWND npp, UINT_PTR buffer) {
    const auto length = SendMessage(npp, NPPM_GETFULLPATHFROMBUFFERID, buffer, 0);
    if (length <= 0) return false;
    std::wstring path(static_cast<size_t>(length) + 1, L'\0');
    SendMessage(npp, NPPM_GETFULLPATHFROMBUFFERID, buffer, reinterpret_cast<LPARAM>(path.data()));
    path.resize(static_cast<size_t>(length));
    const auto dot = path.find_last_of(L'.');
    return dot != std::wstring::npos &&
           (_wcsicmp(path.c_str() + dot, L".md") == 0 || _wcsicmp(path.c_str() + dot, L".markdown") == 0);
}

UINT_PTR Buffer(HWND npp, int view) {
    const auto index = SendMessage(npp, NPPM_GETCURRENTDOCINDEX, 0, view);
    return index < 0 ? 0 : static_cast<UINT_PTR>(SendMessage(npp, NPPM_GETBUFFERIDFROMPOS, static_cast<WPARAM>(index), view));
}

bool IsMarkdown(HWND npp, int view) {
    const auto buffer = Buffer(npp, view);
    if (!buffer) return false;
    if (SendMessage(npp, NPPM_GETBUFFERLANGTYPE, buffer, 0) != L_USER) {
        g_known.erase(buffer);
        return false;
    }
    if (buffer == static_cast<UINT_PTR>(SendMessage(npp, NPPM_GETCURRENTBUFFERID, 0, 0))) {
        const UINT id = menu::CheckedUserLanguage(npp);
        return g_known[buffer] = id && menu::IsMarkdownItem(npp, id);
    }
    // Guess from the extension for a document that has never been active.
    const auto known = g_known.find(buffer);
    return known != g_known.end() ? known->second : HasMarkdownExtension(npp, buffer);
}

// Notepad++ has no message that only reapplies highlighting, so set the same language once more.
static void Reapply(HWND npp) {
    const auto buffer = static_cast<WPARAM>(SendMessage(npp, NPPM_GETCURRENTBUFFERID, 0, 0));
    const auto lang = static_cast<int>(SendMessage(npp, NPPM_GETBUFFERLANGTYPE, buffer, 0));
    if (lang == L_USER) {
        // A user-defined language cannot be set with a message, so use the Language menu.
        if (const UINT id = menu::CheckedUserLanguage(npp)) SendMessage(npp, WM_COMMAND, id, 0);
        else SendMessage(npp, NPPM_SETBUFFERLANGTYPE, buffer, L_TEXT);
        return;
    }
    // Setting the language already in use is ignored, so go through another one.
    if (SendMessage(npp, NPPM_SETBUFFERLANGTYPE, buffer, lang == L_TEXT ? L_INI : L_TEXT))
        SendMessage(npp, NPPM_SETBUFFERLANGTYPE, buffer, lang);
}

void Restore(HWND npp, int view) {
    int current = 0;
    SendMessage(npp, NPPM_GETCURRENTSCINTILLA, 0, reinterpret_cast<LPARAM>(&current));
    if (current == view) {
        Reapply(npp);
        return;
    }
    // The Language menu applies only to the current view, so switch to the view for a moment and come back.
    const auto from = SendMessage(npp, NPPM_GETCURRENTDOCINDEX, 0, current);
    const auto to = SendMessage(npp, NPPM_GETCURRENTDOCINDEX, 0, view);
    if (to < 0) return;
    SendMessage(npp, NPPM_ACTIVATEDOC, view, to);
    Reapply(npp);
    SendMessage(npp, NPPM_ACTIVATEDOC, current, from);
}

}  // namespace language

// SPDX-License-Identifier: GPL-3.0-or-later
// One of the two Scintilla editors of Notepad++, called directly instead of with window messages
#pragma once
#include <windows.h>

#include <string>

#include "Scintilla.h"

namespace editor {

struct Editor {
    HWND hwnd = nullptr;
    SciFnDirect fn = nullptr;
    sptr_t ptr = 0;

    // Sends a message to Scintilla.
    sptr_t operator()(unsigned msg, uptr_t w = 0, sptr_t l = 0) const { return fn(ptr, msg, w, l); }
    // One line including its line ending
    std::string LineText(Sci_Position line) const;
    // What the plugin knows about a line that is already styled. See markdown::State.
    int LineState(Sci_Position line) const { return static_cast<int>((*this)(SCI_GETLINESTATE, static_cast<uptr_t>(line))); }
    // Code page of the document text
    UINT CodePage() const;
};

// The editor in this window
Editor FromWindow(HWND hwnd);

}  // namespace editor

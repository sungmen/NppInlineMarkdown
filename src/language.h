// SPDX-License-Identifier: GPL-3.0-or-later
// Checks the language Notepad++ gave a document, and restores that language's highlighting
#pragma once
#include <windows.h>

namespace language {

// ID of the document shown in this view, or 0
UINT_PTR Buffer(HWND npp, int view);
// Whether the language of the document shown in the view is Markdown. In Notepad++, Markdown is a user-defined language.
bool IsMarkdown(HWND npp, int view);
// Call when a document is closed.
void Forget(UINT_PTR buffer);

// Reapplies the highlighting that the plugin detached to the document shown in the view. The document text does not change.
void Restore(HWND npp, int view);

}  // namespace language

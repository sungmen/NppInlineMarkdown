// SPDX-License-Identifier: GPL-3.0-or-later
#include "editor/editor.h"

namespace editor {

std::string Editor::LineText(Sci_Position line) const {
    std::string text(static_cast<size_t>((*this)(SCI_LINELENGTH, static_cast<uptr_t>(line))), '\0');
    if (!text.empty()) (*this)(SCI_GETLINE, static_cast<uptr_t>(line), reinterpret_cast<sptr_t>(text.data()));
    return text;
}

UINT Editor::CodePage() const {
    const auto codepage = static_cast<UINT>((*this)(SCI_GETCODEPAGE));
    return codepage ? codepage : GetACP();
}

Editor FromWindow(HWND hwnd) {
    return {hwnd, reinterpret_cast<SciFnDirect>(SendMessage(hwnd, SCI_GETDIRECTFUNCTION, 0, 0)), SendMessage(hwnd, SCI_GETDIRECTPOINTER, 0, 0)};
}

}  // namespace editor

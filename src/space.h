// SPDX-License-Identifier: GPL-3.0-or-later
// Empty rows below a line, for large headings, diagrams and images. They are annotations, so the document does not change.
#pragma once
#include <windows.h>

#include <string>

#include "editor.h"

namespace space {

// The text by which the plugin knows its own annotations: a space and one line break for each further row
inline std::string Text(int rows) { return rows > 0 ? " " + std::string(static_cast<size_t>(rows - 1), '\n') : std::string(); }

// Rows below a line, or -1 if it has an annotation of another plugin
inline int Rows(const editor::Editor& e, Sci_Position line) {
    const auto length = e(SCI_ANNOTATIONGETTEXT, static_cast<uptr_t>(line), 0);
    if (length <= 0) return 0;
    std::string text(static_cast<size_t>(length) + 1, '\0');
    e(SCI_ANNOTATIONGETTEXT, static_cast<uptr_t>(line), reinterpret_cast<sptr_t>(text.data()));
    text.pop_back();
    return text == Text(static_cast<int>(length)) ? static_cast<int>(length) : -1;
}

}  // namespace space

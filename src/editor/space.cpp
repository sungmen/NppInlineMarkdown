// SPDX-License-Identifier: GPL-3.0-or-later
#include "editor/space.h"

namespace editor::space {

std::string Text(int rows) { return rows > 0 ? " " + std::string(static_cast<size_t>(rows - 1), '\n') : std::string(); }

int Rows(const Editor& e, Sci_Position line) {
    const auto length = e(SCI_ANNOTATIONGETTEXT, static_cast<uptr_t>(line), 0);
    if (length <= 0) return 0;
    std::string text(static_cast<size_t>(length) + 1, '\0');
    e(SCI_ANNOTATIONGETTEXT, static_cast<uptr_t>(line), reinterpret_cast<sptr_t>(text.data()));
    text.pop_back();
    return text == Text(static_cast<int>(length)) ? static_cast<int>(length) : -1;
}

}  // namespace editor::space

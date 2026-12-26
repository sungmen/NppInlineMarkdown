// SPDX-License-Identifier: GPL-3.0-or-later
// Caret and selection state of the editor
#include <algorithm>

#include "view.h"

namespace view {

Options g_options;

static Sci_Position CaretLine(const View& v) {
    return v(SCI_LINEFROMPOSITION, v(SCI_GETCURRENTPOS));
}

void ReadSelection(View& v) {
    v.caretLine = CaretLine(v);
    v.selFirst = 0;
    v.selLast = -1;
    if (v(SCI_GETSELECTIONEMPTY)) return;
    Sci_Position begin = v(SCI_GETSELECTIONNSTART, 0), end = v(SCI_GETSELECTIONNEND, 0);
    for (sptr_t i = 1, n = v(SCI_GETSELECTIONS); i < n; ++i) {
        begin = std::min<Sci_Position>(begin, v(SCI_GETSELECTIONNSTART, i));
        end = std::max<Sci_Position>(end, v(SCI_GETSELECTIONNEND, i));
    }
    v.selFirst = v(SCI_LINEFROMPOSITION, begin);
    v.selLast = v(SCI_LINEFROMPOSITION, end);
}

bool IsRaw(const View& v, Sci_Position line) {
    // Scintilla cannot delete a selection containing hidden characters, so always show selected lines as source.
    return (g_options.revealCaret && line == v.caretLine) || (line >= v.selFirst && line <= v.selLast);
}

std::pair<Sci_Position, Sci_Position> CompactLines(const View& v) {
    if (v.selLast < v.selFirst) return {v.caretLine, v.caretLine};
    return {std::min(v.caretLine, v.selFirst), std::max(v.caretLine, v.selLast)};
}

}  // namespace view

// SPDX-License-Identifier: GPL-3.0-or-later
// Space for large headings. The code that draws headings is in overlay_heading.cpp.
#include <algorithm>

#include "markdown.h"
#include "overlay.h"
#include "view.h"

namespace view {

// Which row of the screen the line with the caret is on
static sptr_t CaretRow(const View& v) {
    const auto y = v(SCI_POINTYFROMPOSITION, 0, v(SCI_GETCURRENTPOS));
    return y < 0 ? -1 : y / std::max<sptr_t>(v(SCI_TEXTHEIGHT, 0), 1);
}

// Makes an empty row below a large heading with an annotation. The document text does not change.
// A heading with the caret or selected text shows its source at normal size, so let it take only one line.
void UpdateHeadings(const View& v, Sci_Position first, Sci_Position last) {
    const auto top = v(SCI_GETFIRSTVISIBLELINE);
    const auto topLine = v(SCI_DOCLINEFROMVISIBLE, top);
    const auto offset = top - v(SCI_VISIBLEFROMDOCLINE, topLine);
    const auto rows = v(SCI_LINESONSCREEN);
    const auto caretRow = CaretRow(v);
    const auto [compactFirst, compactLast] = CompactLines(v);
    bool changed = false;
    for (Sci_Position line = first; line <= last; ++line) {
        const int level = markdown::HeadingLevel(static_cast<int>(v(SCI_GETLINESTATE, line)));
        const bool want = v.active && level && (line < compactFirst || line > compactLast) && v.headingSpace[static_cast<size_t>(level - 1)];
        const bool any = v(SCI_ANNOTATIONGETTEXT, line) > 0;
        // Do not touch annotations made by other plugins.
        if (want == any || (any && !overlay::Overlay::HasHeadingSpace(v.fn, v.ptr, line))) continue;
        v(SCI_ANNOTATIONSETTEXT, line, want ? reinterpret_cast<sptr_t>(overlay::Overlay::kHeadingSpace) : 0);
        if (want) v(SCI_ANNOTATIONSETSTYLE, line, markdown::Text);
        changed = true;
    }
    // Keep the same place in view even if rows are added or removed above it.
    if (!changed) return;
    const auto topRows = v(SCI_WRAPCOUNT, topLine) + v(SCI_ANNOTATIONGETLINES, topLine);
    v(SCI_SETFIRSTVISIBLELINE, v(SCI_VISIBLEFROMDOCLINE, topLine) + std::min<sptr_t>(offset, topRows - 1));
    // Do not let added rows push a visible caret off the bottom of the screen.
    if (caretRow >= 0 && caretRow < rows)
        if (const auto row = CaretRow(v); row >= rows) v(SCI_LINESCROLL, 0, row - rows + 1);
}

void UpdateVisibleHeadings(View& v) {
    // Update headings that the caret or the selection has entered or left, even if they are off screen.
    const auto [from, to] = CompactLines(v);
    if (from != v.compactFirst || to != v.compactLast) {
        const auto lastLine = v(SCI_GETLINECOUNT) - 1;
        UpdateHeadings(v, std::max<Sci_Position>(v.compactFirst, 0), std::min<Sci_Position>(v.compactLast, lastLine));
        UpdateHeadings(v, std::max<Sci_Position>(from, 0), std::min<Sci_Position>(to, lastLine));
        v.compactFirst = from;
        v.compactLast = to;
    }
    const auto first = v(SCI_GETFIRSTVISIBLELINE);
    UpdateHeadings(v, v(SCI_DOCLINEFROMVISIBLE, first),
                   std::min<sptr_t>(v(SCI_GETLINECOUNT) - 1,
                                    v(SCI_DOCLINEFROMVISIBLE, first + v(SCI_LINESONSCREEN) + 1)));
}

}  // namespace view

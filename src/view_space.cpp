// SPDX-License-Identifier: GPL-3.0-or-later
// Space below large headings, diagrams, formulas and images. They are drawn in overlay_heading.cpp and overlay_picture.cpp.
#include <algorithm>

#include "markdown.h"
#include "space.h"
#include "view.h"

namespace view {

// Which row of the screen the line with the caret is on
static sptr_t CaretRow(const View& v) {
    const auto y = v(SCI_POINTYFROMPOSITION, 0, v(SCI_GETCURRENTPOS));
    return y < 0 ? -1 : y / std::max<sptr_t>(v(SCI_TEXTHEIGHT, 0), 1);
}

// Makes the empty rows with annotations. The document text does not change.
// Headings in a selection of several lines are shown as source, so let them take no more space than that.
void UpdateSpace(const View& v, Sci_Position first, Sci_Position last) {
    const auto top = v(SCI_GETFIRSTVISIBLELINE);
    const auto topLine = v(SCI_DOCLINEFROMVISIBLE, top);
    const auto offset = top - v(SCI_VISIBLEFROMDOCLINE, topLine);
    const auto rows = v(SCI_LINESONSCREEN);
    const auto caretRow = CaretRow(v);
    const auto [compactFirst, compactLast] = CompactLines(v);
    const bool raw = v.several || v.selFirst < v.selLast;
    bool changed = false;
    for (Sci_Position line = first; line <= last; ++line) {
        const int level = markdown::HeadingLevel(static_cast<int>(v(SCI_GETLINESTATE, line)));
        int want = 0;
        if (v.active && level) want = !(raw && line >= compactFirst && line <= compactLast) && v.headingSpace[static_cast<size_t>(level - 1)];
        else if (v.active && v.pictureSpace) want = v.pictureSpace(line, compactFirst, compactLast);
        const int now = space::Rows(v.fn, v.ptr, line);
        // Do not touch annotations made by other plugins, nor the space of a picture whose size is not known yet.
        if (want == now || want < 0 || now < 0) continue;
        v(SCI_ANNOTATIONSETTEXT, line, want ? reinterpret_cast<sptr_t>(space::Text(want).c_str()) : 0);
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

void UpdateVisibleSpace(View& v) {
    // Update headings, formulas and images that the caret or the selection has entered or left, even if they are off screen.
    const auto [from, to] = CompactLines(v);
    if (from != v.compactFirst || to != v.compactLast) {
        const auto lastLine = v(SCI_GETLINECOUNT) - 1;
        for (const auto& [first, last] : {std::pair(v.compactFirst, v.compactLast), std::pair(from, to)}) {
            const auto end = std::min<Sci_Position>(last, lastLine);
            if (end >= 0) UpdateSpace(v, std::max<Sci_Position>(first, 0), v.pictureEnd ? std::max(end, v.pictureEnd(end)) : end);
        }
        v.compactFirst = from;
        v.compactLast = to;
        // Show the whole heading that the caret has entered at the bottom.
        const auto rows = v(SCI_LINESONSCREEN), row = CaretRow(v);
        if (markdown::HeadingLevel(static_cast<int>(v(SCI_GETLINESTATE, v.caretLine))) && space::Rows(v.fn, v.ptr, v.caretLine) == 1 && row == rows - 1) v(SCI_LINESCROLL, 0, 1);
    }
    const auto first = v(SCI_GETFIRSTVISIBLELINE), end = v(SCI_GETLINECOUNT) - 1;
    auto last = std::min<sptr_t>(end, v(SCI_DOCLINEFROMVISIBLE, first + v(SCI_LINESONSCREEN) + 1));
    // The space of a diagram is below its last line, which can be off screen.
    while (last < end && markdown::InCode(static_cast<int>(v(SCI_GETLINESTATE, last)))) ++last;
    if (v.pictureEnd) last = std::max<sptr_t>(last, v.pictureEnd(last));
    UpdateSpace(v, v(SCI_DOCLINEFROMVISIBLE, first), last);
}

}  // namespace view

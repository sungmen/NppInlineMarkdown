// SPDX-License-Identifier: GPL-3.0-or-later
// Caret and selection state of the editor
#include "view/view.h"

#include <algorithm>
#include <tuple>

#include "markdown/fence.h"
#include "markdown/heading.h"
#include "view/text.h"

namespace view {

Options g_options;

void ReadSelection(View& v) {
    const auto caret = v(SCI_GETCURRENTPOS);
    v.caretLine = v(SCI_LINEFROMPOSITION, static_cast<uptr_t>(caret));
    v.from = v.to = static_cast<size_t>(caret - v(SCI_POSITIONFROMLINE, static_cast<uptr_t>(v.caretLine)));
    v.several = v(SCI_GETSELECTIONS) > 1;
    v.selFirst = 0;
    v.selLast = -1;
    v.codeFirst = v.codeLast = v.underline = v.tableHeader = -1;
    const bool empty = v(SCI_GETSELECTIONEMPTY) != 0;
    if (g_options.revealCaret || !empty) {
        const markdown::Source source = text::SourceOf(v);
        std::tie(v.codeFirst, v.codeLast) = markdown::fence::CodeBlockLines(source, static_cast<int>(v.caretLine));
        v.underline = markdown::heading::UnderlineBelow(source, static_cast<int>(v.caretLine));
    }
    // The header and the delimiter row of a table are shown together.
    const auto readTable = [&](Sci_Position first, Sci_Position last) {
        const auto isHeader = [&](Sci_Position line) {
            const int state = line < 0 ? 0 : v.LineState(line);
            return markdown::IsTable(state) && (state & markdown::TableHeader);
        };
        v.tableHeader = isHeader(last) ? last : isHeader(first - 1) ? first - 1 : -1;
    };
    if (empty) {
        if (g_options.revealCaret) readTable(v.caretLine, v.caretLine);
        return;
    }
    Sci_Position begin = v(SCI_GETSELECTIONNSTART, 0), end = v(SCI_GETSELECTIONNEND, 0);
    for (sptr_t i = 1, n = v(SCI_GETSELECTIONS); i < n; ++i) {
        begin = std::min<Sci_Position>(begin, v(SCI_GETSELECTIONNSTART, i));
        end = std::max<Sci_Position>(end, v(SCI_GETSELECTIONNEND, i));
    }
    v.selFirst = v(SCI_LINEFROMPOSITION, begin);
    v.selLast = v(SCI_LINEFROMPOSITION, end);
    readTable(v.selFirst, v.selLast);
    if (v.selFirst != v.selLast) return;
    const auto start = v(SCI_POSITIONFROMLINE, static_cast<uptr_t>(v.selFirst));
    v.from = static_cast<size_t>(begin - start);
    v.to = static_cast<size_t>(end - start);
}

bool IsRaw(const View& v, Sci_Position line) {
    return RevealOf(v, line) != markdown::Reveal();
}

markdown::Reveal RevealOf(const View& v, Sci_Position line) {
    // Scintilla cannot delete a selection containing hidden characters, so always show the marks in it.
    const bool selected = line >= v.selFirst && line <= v.selLast;
    if (selected && v.selFirst != v.selLast) return true;
    markdown::Reveal reveal;
    if (selected || (g_options.revealCaret && line == v.caretLine)) reveal = {v.from, v.to};
    reveal.block = line == v.codeFirst || line == v.codeLast || line == v.underline ||
                   (v.tableHeader >= 0 && (line == v.tableHeader || line == v.tableHeader + 1));
    return reveal;
}

std::pair<Sci_Position, Sci_Position> CompactLines(const View& v) {
    if (v.selLast < v.selFirst) return {v.caretLine, v.caretLine};
    return {std::min(v.caretLine, v.selFirst), std::max(v.caretLine, v.selLast)};
}

}  // namespace view

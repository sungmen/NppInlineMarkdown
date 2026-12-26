// SPDX-License-Identifier: GPL-3.0-or-later
// Folding by heading. Only fold levels are set here; Notepad++ handles the margin and the menu commands.
#include <algorithm>

#include "markdown.h"
#include "view.h"

namespace view {

static int Section(const View& v, Sci_Position line) {
    return markdown::SectionLevel(static_cast<int>(v(SCI_GETLINESTATE, line)));
}

// A heading of level n has fold level n - 1, and the lines below it have n.
void UpdateFolds(const View& v, Sci_Position first, Sci_Position last) {
    const auto count = v(SCI_GETLINECOUNT);
    if (first > 0) --first;  // whether the line above has something to fold depends on the first line
    int depth = 0;           // level of the section the line above is in
    if (first > 0) {
        depth = Section(v, first - 1);
        if (!depth) depth = std::max(0, static_cast<int>(v(SCI_GETFOLDLEVEL, first - 1) & SC_FOLDLEVELNUMBERMASK) - SC_FOLDLEVELBASE);
    }
    int level = Section(v, first);
    for (auto line = first; line <= last; ++line) {
        const auto old = v(SCI_GETFOLDLEVEL, line);
        const int below = line + 1 < count ? Section(v, line + 1) : 0;
        sptr_t now = SC_FOLDLEVELBASE + (level ? level - 1 : depth);
        if (level) {
            depth = level;
            // The line after the last one may not be up to date yet. It is checked again when it is styled.
            const bool same = line == last && (old & SC_FOLDLEVELNUMBERMASK) == now;
            if (same ? (old & SC_FOLDLEVELHEADERFLAG) != 0 : line + 1 < count && (!below || below > level)) now |= SC_FOLDLEVELHEADERFLAG;
        }
        if (now != old) v(SCI_SETFOLDLEVEL, line, now);
        level = below;
    }
}

void ClearFolds(const View& v) {
    v(SCI_FOLDALL, SC_FOLDACTION_EXPAND);
    for (sptr_t line = 0, count = v(SCI_GETLINECOUNT); line < count; ++line)
        if (v(SCI_GETFOLDLEVEL, line) != SC_FOLDLEVELBASE) v(SCI_SETFOLDLEVEL, line, SC_FOLDLEVELBASE);
}

Folds ReadFolds(const View& v) {
    Folds folds;
    if (v(SCI_GETALLLINESVISIBLE)) return folds;
    for (auto line = v(SCI_CONTRACTEDFOLDNEXT, 0); line >= 0; line = v(SCI_CONTRACTEDFOLDNEXT, line + 1)) folds.lines.push_back(line);
    folds.top = v(SCI_GETFIRSTVISIBLELINE);
    return folds;
}

void RestoreFolds(const View& v, const Folds& folds) {
    if (folds.lines.empty()) return;
    const auto last = std::min<sptr_t>(folds.lines.back() + 1, v(SCI_GETLINECOUNT) - 1);
    if (const auto end = v(SCI_GETLINEENDPOSITION, last); v(SCI_GETENDSTYLED) < end) v(SCI_COLOURISE, v(SCI_GETENDSTYLED), end);
    for (const auto line : folds.lines)
        if (v(SCI_GETFOLDLEVEL, line) & SC_FOLDLEVELHEADERFLAG) v(SCI_FOLDLINE, line, SC_FOLDACTION_CONTRACT);
    v(SCI_SETFIRSTVISIBLELINE, folds.top);
}

}  // namespace view

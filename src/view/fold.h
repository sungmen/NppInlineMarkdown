// SPDX-License-Identifier: GPL-3.0-or-later
// Folding by heading. Only fold levels are set here; Notepad++ handles the margin and the menu commands.
#pragma once
#include <vector>

#include "view/view.h"

namespace view::fold {

// Folded headings of a document and the first row on screen, to put them back
struct Folds {
    std::vector<Sci_Position> lines;
    sptr_t top = 0;
};

// Sets which of these lines can be folded and which lines belong to them.
void UpdateFolds(const View& v, Sci_Position first, Sci_Position last);
// Unfolds everything and removes the fold levels, when rendering is turned off.
void ClearFolds(const View& v);
// What is folded now
Folds ReadFolds(const View& v);
// Folds the same headings again and scrolls back.
void RestoreFolds(const View& v, const Folds& folds);

}  // namespace view::fold

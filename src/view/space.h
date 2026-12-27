// SPDX-License-Identifier: GPL-3.0-or-later
// Space below large headings, diagrams, formulas and images, in which the overlay draws them
#pragma once
#include "view/view.h"

namespace view::space {

// Makes or removes the rows below these lines.
void UpdateSpace(const View& v, Sci_Position first, Sci_Position last);
// The same for the lines on the screen, and for those that the caret or the selection has entered or left
void UpdateVisibleSpace(View& v);

}  // namespace view::space

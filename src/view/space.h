// SPDX-License-Identifier: GPL-3.0-or-later
// Space below large headings, diagrams, formulas and images, in which the overlay draws them
#pragma once
#include "view/view.h"

namespace view::space {

void UpdateSpace(const View& v, Sci_Position first, Sci_Position last);
void UpdateVisibleSpace(View& v);

}  // namespace view::space

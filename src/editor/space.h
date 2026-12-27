// SPDX-License-Identifier: GPL-3.0-or-later
// Empty rows below a line, for large headings, diagrams and images. They are annotations, so the document does not change.
#pragma once
#include <string>

#include "editor/editor.h"

namespace editor::space {

// The text by which the plugin knows its own annotations: a space and one line break for each further row
std::string Text(int rows);

// Rows below a line, or -1 if it has an annotation of another plugin
int Rows(const Editor& e, Sci_Position line);

}  // namespace editor::space

// SPDX-License-Identifier: GPL-3.0-or-later
// Marks that start another block. They are needed for lines and for tables, which end where another block starts.
#pragma once
#include <cstddef>
#include <string_view>

namespace markdown::marks {

// How far the text of the line is indented, in columns
size_t Indent(std::string_view line);
// Length of the mark of a list item at the start of the text, or 0
size_t ListItem(std::string_view s);
// Length of the mark of a footnote ([^label]:) at the start of the text, or 0
size_t Footnote(std::string_view s);
// Whether the text is three or more of the same -, * or _, ignoring spaces
bool IsHorizontalRule(std::string_view s);

}  // namespace markdown::marks

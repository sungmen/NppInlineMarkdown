// SPDX-License-Identifier: GPL-3.0-or-later
// Analyzes only the line structure of Markdown tables. Does not depend on Scintilla, so it can be tested on its own.
#pragma once
#include <cstddef>
#include <string_view>
#include <vector>

namespace table {

enum class Align { Left, Center, Right };

// Byte ranges within a line. raw is everything between the '|', and text is the content without surrounding spaces.
struct Cell {
    size_t rawBegin = 0, rawEnd = 0;
    size_t begin = 0, end = 0;
};

// Whether a table can go on with this line. As in GFM, that is any line that is not blank and does not start another block;
// it does not need a '|'. Indentation is not checked.
bool IsRow(std::string_view line);
// The same for a table inside a list whose text starts at the column content, or 0 outside a list.
// A line indented less has left the list, and one indented 4 or more columns further is a code block.
bool IsRowAt(std::string_view line, size_t content);
size_t Indent(std::string_view line);  // in columns
bool IsBlank(std::string_view line);
// Column where the text of a list item starts, or npos if the line is not a list item
size_t ListContent(std::string_view line);
std::vector<Cell> Split(std::string_view line);
// If the line has the form |:---|:---:|---:|, fills in the column alignments and returns true
bool ParseDelimiter(std::string_view line, std::vector<Align>& aligns);
// Position of the closing '|' at the end of the line, or npos
size_t ClosingBar(std::string_view line);

}  // namespace table

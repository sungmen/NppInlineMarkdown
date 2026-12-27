// SPDX-License-Identifier: GPL-3.0-or-later
// Styles lines, with those of a paragraph together, so that emphasis and links can span several lines
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "markdown/markdown.h"

namespace markdown::paragraph {

// Styles the lines from first to last and passes them to write in order: line number, a style for each byte, state.
// Lines before and after them are included if they are part of the same paragraph.
void StyleLines(const Source& source, int first, int last, const std::function<Reveal(int)>& reveal, const References& references,
                const std::function<void(int, const std::string&, int)>& write);

// Where a link leads
struct LinkTarget {
    std::string address;   // empty if there is no link
    int line = -1;         // for a footnote, its place in the document instead: the text, or from there the first reference
    int column = 0;
};
// The link, image or footnote at this byte of a line. The lines above must already be styled.
LinkTarget LinkAt(const Source& source, int line, size_t column, const References& references);

// A paragraph of formulas between $$
struct MathLines {
    int first = -1, last = -1;  // -1 if there is none
    std::vector<int> columns;   // where the text of each line starts, in bytes
    std::vector<std::string> formulas;  // without the $$ and the marks of the quote or list they are in
};
// The one with this line. The lines above and in it must already be styled.
MathLines FindMath(const Source& source, int line, const References& references);

}  // namespace markdown::paragraph

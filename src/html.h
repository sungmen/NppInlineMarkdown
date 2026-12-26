// SPDX-License-Identifier: GPL-3.0-or-later
// HTML tags and the lines that start an HTML block, as defined in CommonMark. Does not depend on anything else.
#pragma once
#include <cstddef>
#include <string_view>

namespace html {

// Kinds of HTML block. Element and Tag end at a blank line, and the others at their own closing mark.
enum Block { None, Script, Comment, Instruction, Declaration, CData, Element, Tag, Preformatted };

// Kind of the HTML block that starts with this line, or None. Spaces before the '<' must be removed.
Block BlockStart(std::string_view line);
// Whether the block ends with this line. A blank line is not checked here.
bool BlockEnds(Block kind, std::string_view line);
// What closes a comment, <?...?>, <!...> or <![CDATA[...]]> that starts here, or an empty string if none does
std::string_view Closer(std::string_view s);
// End of the complete tag at p, or npos
size_t TagEnd(std::string_view s, size_t p);

}  // namespace html

// SPDX-License-Identifier: GPL-3.0-or-later
// HTML tags and HTML blocks, as defined in CommonMark. The Markdown marks in a block are left as they are, and only tags and comments are dimmed.
#pragma once
#include <cstddef>
#include <string_view>

#include "markdown/text.h"

namespace markdown::html {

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

constexpr int HtmlKindMask = 0xF, HtmlOpenShift = 4;
// Styles a line of an HTML block and returns the HtmlMask bits of the state after it, or 0 if the block has ended.
// above: these bits of the line above, or 0 if the block starts here. Also returns 0, without styling, if none does.
int StyleHtml(text::Line& line, std::string_view s, Pos b, Pos e, int above);

}  // namespace markdown::html

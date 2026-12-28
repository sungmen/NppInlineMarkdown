// SPDX-License-Identifier: GPL-3.0-or-later
// Line-level syntax: front matter, code blocks, quotes, callouts, horizontal rules, lists. It calls the files for headings, tables and HTML.
#pragma once
#include <string>
#include <string_view>

#include "markdown/link.h"
#include "markdown/markdown.h"

namespace markdown::block {

// The part of a line that has inline syntax
struct Body {
    Pos begin = 0, end = 0;
    bool text = false;   // whether it is a line of a paragraph. Its inline syntax is styled later, with the whole paragraph.
    bool plain = false;  // not inside a quote and not on the line of a list mark
    int underline = 0;   // level of the heading that this line makes of the paragraph above it
};
// Styles one line, except the text of paragraphs, and returns the state after it.
// next: the line below, which can make this line the header of a table.
// canUnderline: false if the paragraph above has only reference definitions, so that it cannot become a heading.
int StyleBlock(std::string_view line, int lineNumber, int prevState, Reveal reveal, std::string& styles, std::string_view next,
               const References& references, Body& body, bool canUnderline = true, link::Links* links = nullptr);

}  // namespace markdown::block

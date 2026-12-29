// SPDX-License-Identifier: GPL-3.0-or-later
// Headings with # or an underline
#pragma once
#include <string>
#include <string_view>
#include <vector>

#include "markdown/markdown.h"
#include "markdown/text.h"

namespace markdown::heading {

// Styles the line and returns the level if it is a heading with '#', otherwise returns 0.
int StyleHeading(text::Line& line, std::string_view full, Pos b, Pos e);
// Level of the heading that this line makes of the paragraph above it (===, ---), or 0
int SetextLevel(std::string_view line);
// The line that underlines the heading with this line in its text, or -1 if there is none. The lines up to it must already be styled.
int UnderlineBelow(const Source& source, int line);

// A heading as links to it see it, wherever it is. The text has no marks and no HTML tags.
struct HeadingText {
    int line = 0;
    std::string text;
};
// All headings of the document that links can lead to, in order
std::vector<HeadingText> FindHeadings(const Source& source, const References& references);

}  // namespace markdown::heading

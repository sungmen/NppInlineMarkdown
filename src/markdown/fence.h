// SPDX-License-Identifier: GPL-3.0-or-later
// Fenced code blocks as a whole
#pragma once
#include <string>
#include <utility>

#include "markdown/markdown.h"

namespace markdown::fence {

// A fenced code block. Lines are counted from 0.
struct CodeBlock {
    int first = -1, last = -1;  // with the lines of its marks; -1 if there is none
    bool closed = false;        // whether it has a closing mark
    int column = 0;             // byte of the first line where its mark starts
    std::string language;       // in small letters
    std::string text;           // without the marks of the quote or list it is in
};
// The code block with this line. The lines above and in it must already be styled. Blocks of more than 2000 lines are not found.
CodeBlock FindCodeBlock(const Source& source, int line);
// The first and last line of the fenced code block with this line, or -1 if there is none. Blocks can have any length.
std::pair<int, int> CodeBlockLines(const Source& source, int line);

}  // namespace markdown::fence

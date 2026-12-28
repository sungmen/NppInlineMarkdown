// SPDX-License-Identifier: GPL-3.0-or-later
// Styles lines of Markdown without an editor, for the unit tests
#pragma once
#include <string>
#include <vector>

#include "markdown/markdown.h"

namespace markdown_tools {

// A style for each byte of a line, and the state after it
struct Styled {
    std::string styles;
    int state = 0;
};

// Styles lines whose first line has the given number and follows a line with the state prev.
std::vector<Styled> StyleAll(const std::vector<std::string>& lines, int prev = 0, int number = 5, bool raw = false,
                             const markdown::References& references = {});
// The line without hidden characters. Styles replaced by another symbol are shown as a single '@'.
std::string Visible(const std::string& line, const std::string& styles, bool raw = false);
// Styles one line and returns what is visible of it. next receives the state after it.
std::string Render(const std::string& line, int prev = 0, int number = 5, bool raw = false, int* next = nullptr,
                   const std::string& below = "");
// The state after one line
int StateAfter(const std::string& line, int prev = 0, int number = 5);
// Renders several lines together, with the reference definitions among them.
std::string RenderAll(const std::vector<std::string>& lines);
// Whether the last of these lines is shown as code
bool LastIsCode(const std::vector<std::string>& lines);
// Level of the enlarged heading that this line is, or 0
int Level(const std::string& line, int prev = 0);

}  // namespace markdown_tools

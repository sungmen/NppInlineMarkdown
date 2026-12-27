// SPDX-License-Identifier: GPL-3.0-or-later
// Unit tests for sections that can be folded. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include <gtest/gtest.h>

#include <iterator>
#include <string>
#include <vector>

#include "markdown_tools.h"
#include "markdown/markdown.h"

using namespace markdown;
using namespace markdown_tools;

namespace {

// The level of the section each line starts, or '.' if it starts none
std::string Sections(const std::vector<std::string>& lines) {
    std::string out;
    for (const Styled& s : StyleAll(lines, 0, 0)) out += SectionLevel(s.state) ? static_cast<char>('0' + SectionLevel(s.state)) : '.';
    return out;
}

}  // namespace

TEST(Fold, F01_HeadingsStartSections) {
    EXPECT_EQ(Sections({"# a", "b", "## c", "### d", "", "###### e", "#f", "####### g"}), "1.23.6..");
}

TEST(Fold, F03_UnderlinedHeadingStartsAtItsFirstLine) {
    EXPECT_EQ(Sections({"a", "b", "===", "c", "---", "d"}), "1..2..");
}

TEST(Fold, F04_WhatIsNotASection) {
    EXPECT_EQ(Sections({"---", "# a", "---", "```", "# b", "```", "> # c", "- # d", "", "  # in the item", "", "    # code", "", "# e"}),
              ".............1");
    EXPECT_EQ(Sections({"# a", "##", "# #", "- b", "", "# after a list"}), "121..1") << "headings without content";
    EXPECT_EQ(Sections({"- a", "", "  b", "  ===", "", "c", "==="}), ".....1.") << "underlined heading in a list item";
    EXPECT_EQ(HeadingLevel(StyleAll({"##", "a"})[0].state), 0) << "not enlarged";
}

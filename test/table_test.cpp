// SPDX-License-Identifier: GPL-3.0-or-later
// Unit tests for table structure. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include "table.h"

#include <gtest/gtest.h>

#include <string>

using namespace table;

namespace {

// Joins the cell contents with '/'.
std::string Cells(std::string_view line) {
    std::string out;
    for (const Cell& c : Split(line)) out += std::string(line.substr(c.begin, c.end - c.begin)) + "/";
    return out;
}

}  // namespace

TEST(Table, G01_SplitCells) {
    EXPECT_EQ(Cells("| 이름 | 언어 | 점수 |\r\n"), "이름/언어/점수/");
    EXPECT_EQ(Cells("a | b"), "a/b/");
    EXPECT_EQ(Cells("| a | |  |"), "a///");
    EXPECT_EQ(Cells("| a\\|b | `x\\|y` |"), "a\\|b/`x\\|y`/");
    EXPECT_EQ(Cells("| `x|y` |"), "`x/y`/");
    EXPECT_EQ(Cells("| x \\\\| y |"), "x \\\\| y/");
    EXPECT_EQ(Cells("| a ` | b |"), "a `/b/");
    EXPECT_EQ(Cells(""), "");
    EXPECT_EQ(Cells("|"), "");
}

TEST(Table, G02_Alignment) {
    std::vector<Align> a;
    ASSERT_TRUE(ParseDelimiter("|:---|:---:|---:|\n", a));
    EXPECT_EQ(a, (std::vector{Align::Left, Align::Center, Align::Right}));
    ASSERT_TRUE(ParseDelimiter("--- | -", a));
    EXPECT_EQ(a.size(), 2u);
    for (const char* one : {":---", ":-:", "---|", "|---|"}) {
        EXPECT_TRUE(ParseDelimiter(one, a)) << one;
        EXPECT_EQ(a.size(), 1u) << one;
    }
    for (const char* bad : {"---", "| a |", "|::|", "| |", "|", ""}) EXPECT_FALSE(ParseDelimiter(bad, a)) << bad;
}

TEST(Table, G06_ClosingBar) {
    EXPECT_EQ(ClosingBar("| x | 1 |  \r\n"), 8u);
    for (const char* none : {"| x | 1", "| x \\|", "|", ""}) EXPECT_EQ(ClosingBar(none), std::string_view::npos) << none;
}

TEST(Table, G08_OuterBarsAreOptional) {
    for (const char* line : {"| a | b |", "| a | b", "a | b |", "a | b", "  | a | b  \r\n"}) EXPECT_EQ(Cells(line), "a/b/") << line;
    EXPECT_EQ(Cells("|cc dd"), "cc dd/");
    EXPECT_EQ(Cells("cc dd"), "cc dd/");
    EXPECT_EQ(Cells("||"), "/");
}

TEST(Table, G09_WhereATableEnds) {
    for (const char* row : {"| a |", "a | b", "text", "|cc dd", "||", "===", "#tag", "####### x", "1.h", "1234567890. x", "-x", "a \\| b",
                            "```a`b", "<b>x</b>", "<https://a.b>", "[x]: /u", "|---|---|", "**x**"})
        EXPECT_TRUE(IsRow(row)) << row;
    for (const char* end : {"", "  \r\n", "|", "| \n", "# h | i", "#", "> h | i", ">", "- h | i", "-", "* h", "+ h", "1. h", "2) h", "- [ ] h",
                            "-\tx", "```", "```cpp", "~~~ a|b", "---", "***", "_ _ _", "- - -", "<div>", "</div>", "<p>x", "<TABLE border=1>",
                            "<!-- x -->", "<!DOCTYPE x>", "<?x", "<script>", "<a>", "<a href=\"x>y\">", "<divx>"})
        EXPECT_FALSE(IsRow(end)) << end;
}

TEST(Table, G09_Indentation) {
    EXPECT_TRUE(IsRowAt("   | a |", 0));
    EXPECT_FALSE(IsRowAt("    | a |", 0));
    EXPECT_FALSE(IsRowAt("\t| a |", 0));
    EXPECT_TRUE(IsRowAt("    | a |", 2));
    EXPECT_FALSE(IsRowAt("| a |", 2));
    EXPECT_FALSE(IsRowAt("      | a |", 2));
    EXPECT_EQ(ListContent("- a"), 2u);
    EXPECT_EQ(ListContent("  10. a"), 6u);
    EXPECT_EQ(ListContent("-      code"), 2u);
    for (const char* none : {"a", "- - -", "-a", ""}) EXPECT_EQ(ListContent(none), std::string_view::npos) << none;
}

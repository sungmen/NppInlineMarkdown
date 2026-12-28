// SPDX-License-Identifier: GPL-3.0-or-later
// Unit tests for the source lines of tables. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include <gtest/gtest.h>

#include <iterator>
#include <string>
#include <vector>

#include "markdown_tools.h"
#include "markdown/markdown.h"
#include "markdown/table.h"

using namespace markdown;
using namespace markdown_tools;

TEST(Table, G10_InQuotesAndLists) {
    EXPECT_EQ(RenderAll({"> | a |", "> |---|", "> | *b* |", "| c |"}), "@ @ a @\n@ @@@@@\n@ @ *b* @\n| c |\n");
    EXPECT_EQ(RenderAll({"- | a |", "  |---|", "  | b |", "", "  c"}), "@ @ a @\n  @@@@@\n  @ b @\n\n  c\n");
    EXPECT_EQ(RenderAll({"1. > a | b", "   > --|--", "   > c", "   d"}), "1. @ a @ b\n   @ @@@@@\n   @ c\n   d\n");
    EXPECT_EQ(RenderAll({"> - | a |", ">   |---|", ">   | b |", "> | c |"}), "@ @ @ a @\n@   @@@@@\n@   @ b @\n@ | c |\n") << "after the list item";
    EXPECT_EQ(RenderAll({">> | a |", "> > |---|", ">>c", "> d"}), "@ @ a @\n@ @ @@@@@\n@c\n@ d\n");
    EXPECT_EQ(RenderAll({"- | a |", "  |---|", "- | b |", "  |---|"}), "@ @ a @\n  @@@@@\n@ @ b @\n  @@@@@\n") << "one after another";
    EXPECT_EQ(RenderAll({"- x", "> | a |", "> |---|"}), "@ x\n@ @ a @\n@ @@@@@\n") << "a new quote after the list";
    EXPECT_EQ(RenderAll({"> - x", ">   | a |", ">   |---|"}), "@ @ x\n@   @ a @\n@   @@@@@\n");
    for (const std::vector<std::string>& none : std::vector<std::vector<std::string>>{
             {"> | a |", "|---|"}, {"- | a |", "|---|"}, {"> | a |", ">> |---|"}, {"> | a |", ">      |---|"}, {"- [ ] | a |", "  |---|"},
             {"> x", "| a |", "> |---|"}, {"- x", "| a |", "|---|"}, {"> - x", "> | a |", "> |---|"}, {"> - x", ">   y", "> | a |", "> |---|"}, {"1. x", "  | a |", "  |---|"}, {"> | a | b |", "> |---|"}})
        for (const Styled& s : StyleAll(none)) EXPECT_FALSE(IsTable(s.state)) << none[0] << " " << none[1];
}

TEST(Table, G10_WhereTheCellsStart) {
    const std::vector<std::vector<std::string>> tables{{"| a |", "|---|"}, {"  a | b", "--|--"}, {"> | a |", "> |---|", ">- b"}, {"- > | a |", "  > |---|"},
                                                       {" - 1. | a |", "      |---|"}, {"> * > a |", ">   > --|"}};
    const std::vector<std::vector<size_t>> begins{{0, 0}, {2, 0}, {2, 2}, {4, 4}, {6, 6}, {6, 6}};
    for (size_t i = 0; i < tables.size(); ++i) {
        const auto styled = StyleAll(tables[i]);
        for (size_t l = 0; l < 2; ++l) {
            ASSERT_TRUE(IsTable(styled[l].state)) << tables[i][l];
            EXPECT_EQ((styled[l].state & TableHeader) != 0, l == 0);
            EXPECT_EQ(table::TableBegin(tables[i][l], styled[l].state), begins[i][l]) << tables[i][l];
        }
        if (tables[i].size() > 2) EXPECT_FALSE(IsTable(styled[2].state));
    }
}

TEST(Table, G09_RowsAfterTheHeader) {
    EXPECT_EQ(RenderAll({"| a |", "|---|", "| b |", "*c*", "", "| *d* |"}), "@ a @\n@@@@@\n@ b @\n*c*\n\n| d |\n");
}

TEST(Table, G01_SourceRowKeepsWidth) {
    EXPECT_EQ(Render("| a | `x\\|y` |", InTable), "@ a @ `x\\|y` @");
    EXPECT_EQ(Render("| `x|y` |", InTable), "@ `x@y` @");
    EXPECT_EQ(Render("|---|:-:|", InTable), "@@@@@@@@@");
}

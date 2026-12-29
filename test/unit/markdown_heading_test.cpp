// SPDX-License-Identifier: GPL-3.0-or-later
// Unit tests for headings. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include <gtest/gtest.h>

#include <iterator>
#include <string>
#include <vector>

#include "markdown_tools.h"
#include "markdown/heading.h"
#include "markdown/markdown.h"
#include "markdown/paragraph.h"

using namespace markdown;
using namespace markdown_tools;

TEST(Heading, H01_LevelsOneToSix) {
    for (int i = 1; i <= 6; ++i) EXPECT_EQ(Level(std::string(static_cast<size_t>(i), '#') + " a\n"), i);
    EXPECT_EQ(Level("###### a"), 6) << "without a line break";
    EXPECT_EQ(Level("   # a"), 1);
    EXPECT_EQ(Render("# a ##  "), "@a  ") << "closing marks";
    EXPECT_EQ(Render("#  \ta"), "@a") << "all spaces after the marks";
    EXPECT_EQ(Render("# a#"), "@a#");
    EXPECT_EQ(Render("## 제목 **강조**\r\n"), "@제목 강조\r\n");
}

TEST(Heading, H01_NotLargeHeading) {
    for (const char* line : {"a", "##", "## ", "> # a", "- # a", "    # a", "#태그", "####### x"}) EXPECT_EQ(Level(line), 0) << line;
    EXPECT_EQ(Render("#태그"), "#태그");
    EXPECT_EQ(Render("####### x"), "####### x");
}

TEST(Heading, H01_LevelDoesNotReachNextLine) {
    const int fence = StateAfter("```", StateAfter("## a"));
    EXPECT_EQ(fence & ModeMask, InFence);
    EXPECT_EQ(HeadingLevel(fence), 0);
    EXPECT_EQ(Level("# a", fence), 0) << "heading mark in a code block";
    EXPECT_EQ(Level("a", StateAfter("## a")), 0);
}

TEST(Heading, H14_UnderlinedHeadings) {
    int state = 0;
    EXPECT_EQ(Render("a *b*", 0, 5, false, &state, "===\n"), "a b");
    EXPECT_EQ(HeadingLevel(state), 1);
    EXPECT_EQ(Render("===", state, 6, false, &state), "");
    EXPECT_EQ(state, None);
    Render("a", 0, 5, false, &state, "  ---  ");
    EXPECT_EQ(HeadingLevel(state), 2);
    Render("---", state, 6, false, &state);
    EXPECT_EQ(state, None) << "not a horizontal rule";
    for (const char* below : {"", "= =", "==a", "    ===", "-- -"}) {
        Render("a", 0, 5, false, &state, below);
        EXPECT_EQ(HeadingLevel(state), 0) << below;
    }
    EXPECT_EQ(Render("==="), "===") << "nothing above it";
    const auto list = StyleAll({"- a", "---"});
    EXPECT_EQ(HeadingLevel(list[0].state), 0);
    EXPECT_EQ(list[1].state & IsRule, IsRule) << "a rule after a list item";
}

TEST(Heading, H14_EveryLineOfTheParagraph) {
    const auto all = StyleAll({"a *b", "c* d", "---", "e"});
    EXPECT_EQ(HeadingLevel(all[0].state), 2);
    EXPECT_EQ(HeadingLevel(all[1].state), 2);
    EXPECT_EQ(HeadingLevel(all[2].state), 0);
    EXPECT_EQ(HeadingLevel(all[3].state), 0);
    EXPECT_EQ(RenderAll({"a *b", "c* d", "---", "e"}), "a b\nc d\n\ne\n");
    EXPECT_EQ(RenderAll({"> a", "> ==="}), "@ a\n@ \n");
    EXPECT_EQ(RenderAll({"> a", "==="}), "@ a\n===\n") << "text of the quote";
    EXPECT_EQ(HeadingLevel(StyleAll({"> a", "> ==="})[0].state), 0) << "not enlarged";
}

TEST(Heading, H17_UnderlineOfTheHeading) {
    const auto underlines = [](const std::vector<std::string>& lines) {
        std::vector<int> states;
        for (const auto& line : StyleAll(lines)) states.push_back(line.state);
        const Source source{static_cast<int>(lines.size()), [&](int l) { return lines[static_cast<size_t>(l)]; }, [&](int l) { return states[static_cast<size_t>(l)]; }};
        std::string out;
        for (int l = 0; l < source.count; ++l) {
            const int line = heading::UnderlineBelow(source, l);
            out += line < 0 ? "-" : std::to_string(line);
        }
        return out;
    };
    EXPECT_EQ(underlines({"a", "===", "b", "c", "---", "d"}), "1-44--");
    EXPECT_EQ(underlines({"> a", "> ===", "", "> b", "==="}), "1----") << "only in the same quote";
    EXPECT_EQ(underlines({"# a", "---", "b", "", "---", "- c", "---"}), "-------") << "horizontal rules";
    EXPECT_EQ(underlines({"[a]: b", "===", "c"}), "---") << "only a reference definition";
    EXPECT_EQ(underlines({"a", "b"}), "--");
}

TEST(Heading, H17_UnderlineIsShown) {
    Reveal inside;
    inside.block = true;
    for (const std::string underline : {"===", " ---"}) {
        const auto above = StyleAll({"a"});
        std::string styles;
        const Source source{2, [&](int l) { return l ? underline : "a"; }, [&](int) { return above[0].state; }};
        paragraph::StyleLines(source, 1, 1, [&](int l) { return l == 1 ? inside : Reveal(); }, {}, [&](int l, const std::string& s, int) { if (l == 1) styles = s; });
        EXPECT_EQ(styles.substr(underline.size() - 3), std::string(3, static_cast<char>(Dim))) << underline;
    }
}

TEST(Text, T16_TextOfHeadings) {
    const auto texts = [](std::vector<std::string> lines) {
        const References references;
        std::string out;
        const Source source{static_cast<int>(lines.size()), [&](int l) { return lines[static_cast<size_t>(l)] + "\r\n"; }, [](int) { return 0; }};
        for (const heading::HeadingText& h : heading::FindHeadings(source, references)) out += std::to_string(h.line) + ":" + h.text + "|";
        return out;
    };
    EXPECT_EQ(texts({"# a **b** `c<d>` ##", "x", "## [e](u) f"}), "0:a b c<d>|2:e f|");
    EXPECT_EQ(texts({"# a", "# b", "```", "# c", "```", "> # d", "- ## e"}), "0:a|1:b|5:d|6:e|");
    EXPECT_EQ(texts({"a", "b", "===", "c", "---", "#"}), "0:a b|3:c|5:|") << "underlined headings";
    EXPECT_EQ(texts({"# <a name=\"x\"></a>a &amp; b"}), "0:a & b|") << "tags and character references";
}

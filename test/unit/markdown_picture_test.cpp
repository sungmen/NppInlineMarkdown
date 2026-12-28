// SPDX-License-Identifier: GPL-3.0-or-later
// Unit tests for finding diagrams, formulas and images. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include <gtest/gtest.h>

#include <iterator>
#include <string>
#include <vector>

#include "markdown_tools.h"
#include "markdown/fence.h"
#include "markdown/image.h"
#include "markdown/markdown.h"
#include "markdown/paragraph.h"
#include "markdown/references.h"

using namespace markdown;
using namespace markdown_tools;

namespace {

// "first-last" of the lines, and the column, address and text of each image. '_' is space before it and '/' a line break.
std::string Images(const std::vector<std::string>& lines, int line = 0) {
    std::string document;
    for (const std::string& l : lines) document += l + "\r\n";
    const References references = references::FindReferences(document);
    const auto styled = StyleAll(lines);
    const Source source{static_cast<int>(lines.size()), [&](int l) { return lines[static_cast<size_t>(l)] + "\r\n"; },
                        [&](int l) { return styled[static_cast<size_t>(l)].state; }};
    const image::ImageLines found = image::FindImages(source, line, references);
    if (found.first < 0) return "";
    std::string out = std::to_string(found.first) + "-" + std::to_string(found.last);
    for (const image::Image& i : found.images)
        out += std::string(i.newRow ? "/" : i.space ? "_" : " ") + std::to_string(i.line) + ":" + std::to_string(i.column) + "=" + i.address + "(" + i.text + ")";
    return out;
}

// The lines of the formulas with this line, where their text starts, and the formulas
std::string Formulas(const std::vector<std::string>& lines, int line) {
    const auto styled = StyleAll(lines);
    const Source source{static_cast<int>(lines.size()), [&](int l) { return lines[static_cast<size_t>(l)] + "\r\n"; },
                        [&](int l) { return styled[static_cast<size_t>(l)].state; }};
    const paragraph::MathLines math = paragraph::FindMath(source, line, {});
    std::string out = std::to_string(math.first) + "-" + std::to_string(math.last);
    for (const int column : math.columns) out += "_" + std::to_string(column);
    for (size_t i = 0; i < math.formulas.size(); ++i) out += (i ? "|" : ":") + math.formulas[i];
    return math.first < 0 ? "" : out;
}

}  // namespace

TEST(Block, D01_FindingDiagrams) {
    const auto find = [](const std::vector<std::string>& lines, int line) {
        const auto styled = StyleAll(lines);
        const Source source{static_cast<int>(lines.size()), [&](int l) { return lines[static_cast<size_t>(l)] + "\n"; },
                            [&](int l) { return styled[static_cast<size_t>(l)].state; }};
        const fence::CodeBlock b = fence::FindCodeBlock(source, line);
        return std::to_string(b.first) + "-" + std::to_string(b.last) + (b.closed ? " " : " open ") + b.language + ":" + b.text;
    };
    const std::vector<std::string> simple = {"a", "```mermaid", "graph LR", "  A-->B", "```", "b"};
    for (const int line : {1, 2, 3, 4}) EXPECT_EQ(find(simple, line), "1-4 mermaid:graph LR\n  A-->B\n") << line;
    for (const int line : {0, 5}) EXPECT_EQ(find(simple, line), "-1--1 open :") << line;
    EXPECT_EQ(find({"~~~ Mermaid x", "a", "```", "~~~"}, 1), "0-3 mermaid:a\n```\n");
    EXPECT_EQ(find({"```mermaid,x", "```"}, 1), "0-1 mermaid:");
    EXPECT_EQ(find({"```{mermaid}", "a", "```"}, 1), "0-2 {mermaid}:a\n");
    EXPECT_EQ(find({"```", "a", "```"}, 0), "0-2 :a\n");
    EXPECT_EQ(find({"```mermaid", "a"}, 0), "0-1 open mermaid:a\n");
    EXPECT_EQ(find({"```x", "a", "```", "```mermaid", "b", "```"}, 3), "3-5 mermaid:b\n") << "right below another block";
    EXPECT_EQ(find({"> ```mermaid", "> a", ">   b", ">", "> ```", "c"}, 2), "0-4 mermaid:a\n  b\n\n") << "in a quote";
    EXPECT_EQ(find({"- x", "  - ```mermaid", "    a", "      b", "    ```"}, 3), "1-4 mermaid:a\n  b\n") << "in a list";
    EXPECT_EQ(find({"- ```mermaid", "  a", "```mermaid", "b", "```"}, 1), "0-1 open mermaid:a\n") << "ended by the end of the item";
    EXPECT_EQ(find({"- ```mermaid", "  a", "```mermaid", "b", "```"}, 3), "2-4 mermaid:b\n");
}

TEST(Text, M01_FindingFormulas) {
    EXPECT_EQ(Formulas({"$$a *b*$$"}, 0), "0-0_0:a *b*");
    EXPECT_EQ(Formulas({"  $$a$$  "}, 0), "0-0_2:a");
    const std::vector<std::string> lines = {"x", "", "$$", "a \\\\", "  b", "$$", "", "y"};
    for (const int line : {2, 3, 4, 5}) EXPECT_EQ(Formulas(lines, line), "2-5_0_0_2_0:\na \\\\\nb\n") << line;
    for (const int line : {0, 1, 6, 7}) EXPECT_EQ(Formulas(lines, line), "") << line;
    for (const int line : {0, 1}) EXPECT_EQ(Formulas({"> $$a", "> b$$"}, line), "0-1_2_2:a\nb") << line;
    EXPECT_EQ(Formulas({"- x", "", "$$a$$"}, 2), "2-2_0:a");
    // In a list
    EXPECT_EQ(Formulas({"- $$a$$"}, 0), "0-0_2:a");
    EXPECT_EQ(Formulas({"- [ ] $$a$$"}, 0), "0-0_6:a");
    for (const int line : {0, 1, 2}) EXPECT_EQ(Formulas({"1. $$", "   a", "   $$"}, line), "0-2_3_3_3:\na\n") << line;
    for (const int line : {2, 3, 4}) EXPECT_EQ(Formulas({"- x", "", "  $$", "  a", "  $$"}, line), "2-4_2_2_2:\na\n") << line;
    EXPECT_EQ(Formulas({"> - $$a$$"}, 0), "0-0_4:a");
    EXPECT_EQ(Formulas({"> - x", ">", ">   $$a$$"}, 2), "2-2_4:a");
    EXPECT_EQ(Formulas({"- x", "  $$a$$"}, 1), "") << "after other text";
    // Several
    EXPECT_EQ(Formulas({"$$a$$ $$b$$"}, 0), "0-0_0:a|b");
    for (const int line : {0, 1, 2, 3}) EXPECT_EQ(Formulas({"$$a$$", "$$", "b", "$$ $$c$$"}, line), "0-3_0_0_0_0:a|\nb\n|c") << line;
    EXPECT_EQ(Formulas({"- $$a$$", "  $$b$$"}, 1), "0-1_2_2:a|b");
    for (const char* none : {"x $$a$$", "$$a$$ x", "$$a$$ x $$b$$", "$$a$$, $$b$$", "$$a$$ $$ $$", "$$a$$ $$", "$$ $$", "$$$$", "$a$", "$`a`$", "$$a `c`$$", "$$[c](u)$$", "# $$a$$", "    $$a$$", "| $$a$$ |"})
        EXPECT_EQ(Formulas({none}, 0), "") << none;
    EXPECT_EQ(Formulas({"$$a$$", "==="}, 0), "");
    EXPECT_EQ(Formulas({"$$", "a", "", "$$"}, 0), "");
    EXPECT_EQ(Formulas({"```", "$$a$$", "```"}, 1), "");
    EXPECT_EQ(Formulas({"| $$a$$ |", "|---|"}, 0), "");
}

TEST(Text, M07_FormulasAreAsWritten) {
    const std::string text = "a \\\\ \\{ b \\, *c* &lt; \\} ~~d~~";
    EXPECT_EQ(Formulas({"$$" + text + "$$"}, 0), "0-0_0:" + text);
}

TEST(Text, I01_LinesWithOnlyImages) {
    EXPECT_EQ(Images({"![a](b.png)"}), "0-0_0:0=b.png(a)");
    EXPECT_EQ(Images({"  ![a *b*](<b c.png> \"t\")  "}), "0-0_0:2=b c.png(a *b*)");
    EXPECT_EQ(Images({"> - ![](b.png)"}), "0-0_0:4=b.png()");
    EXPECT_EQ(Images({"[![a](b.png)](c)"}), "0-0_0:1=b.png(a)");
    EXPECT_EQ(Images({"![a][x]", "", "[x]: b.png"}), "0-0_0:0=b.png(a)");
    EXPECT_EQ(Images({"text", "![a](b.png)", "text"}, 1), "1-1_1:0=b.png(a)");
    for (const char* none : {"x ![a](b.png)", "![a](b.png) x", "![a](b.png) [c](d)", "[x ![a](b.png)](c)", "[![a](b.png) x](c)", "# ![a](b.png)", "    ![a](b.png)",
                             "`![a](b.png)`", "\\![a](b.png)", "![a][x]", "[a](b.png)", "<div>![a](b.png)", "![a](b.png)\\"})
        EXPECT_EQ(Images({none}), "") << none;
    EXPECT_EQ(Images({"| ![a](b.png) |", "|---|"}), "");
    EXPECT_EQ(Images({"![a](b.png)", "==="}), "");
    EXPECT_EQ(Images({"```", "![a](b.png)", "```"}, 1), "");
}

TEST(Text, I08_SeveralImages) {
    EXPECT_EQ(Images({"![a](b)![c](d) ![e](f)"}), "0-0_0:0=b(a) 0:7=d(c)_0:15=f(e)");
    EXPECT_EQ(Images({"[![a](b)](x) [![c](d) ![\\]e[f]](g)](y)"}), "0-0_0:1=b(a)_0:14=d(c)_0:22=g(]e[f])");
    // Those on the next lines of the same paragraph
    const std::vector<std::string> lines{"text", "![a](b)", "  ![c](d)  ", "![e](f)\\", "![g](h)", "text"};
    for (const int line : {1, 2, 3, 4}) EXPECT_EQ(Images(lines, line), "1-4_1:0=b(a)_2:2=d(c)/3:0=f(e)/4:0=h(g)") << line;
    EXPECT_EQ(Images({"> ![a](b)", "> ![c](d)", "", "![e](f)"}, 1), "0-1_0:2=b(a)_1:2=d(c)");
    EXPECT_EQ(Images({"- ![a](b)", "- ![c](d)"}, 1), "1-1_1:2=d(c)") << "another list item";
    EXPECT_EQ(Images({"![a](b)", "", "![c](d)"}, 2), "2-2_2:0=d(c)") << "another paragraph";
    EXPECT_EQ(Images({"- [ ] ![a](b)"}), "0-0_0:6=b(a)") << "after a checkbox";
}

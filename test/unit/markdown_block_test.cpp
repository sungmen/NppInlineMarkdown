// SPDX-License-Identifier: GPL-3.0-or-later
// Unit tests for lists, quotes, code, rules and HTML. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include <gtest/gtest.h>

#include <iterator>
#include <string>
#include <vector>

#include "markdown_tools.h"
#include "markdown/fence.h"
#include "markdown/markdown.h"
#include "markdown/paragraph.h"
#include "markdown/references.h"

using namespace markdown;
using namespace markdown_tools;

TEST(Block, B01_Lists) {
    EXPECT_EQ(Render("- a"), "@ a");
    EXPECT_EQ(Render("  - [x] done"), "  @ done");
    EXPECT_EQ(Render("- [-] a"), "@ [-] a") << "not standard";
    EXPECT_EQ(Render("- [ ]"), "@ [ ]");
    EXPECT_EQ(Render("1. [X] a"), "1. @ a");
    EXPECT_EQ(Render("- > # a"), "@ @ @ a");
    EXPECT_EQ(Render("-a"), "-a");
    EXPECT_EQ(RenderAll({"text", "2. a", "- b"}), "text\n2. a\n@ b\n");
    EXPECT_EQ(RenderAll({"> - *a*", "> - ", "> - b"}), "@ @ a\n@ @ \n@ @ b\n") << "an empty item does not make a heading of the line above";
    EXPECT_EQ(StyleAll({"> - a", "> -"})[0].styles.back(), static_cast<char>(Text));
    EXPECT_EQ(StyleAll({"> a", "> -"})[0].styles.back(), static_cast<char>(Heading1 + 1));
}

TEST(Block, B02_QuotesAndCallouts) {
    EXPECT_EQ(Render("> > q"), "@ @ q");
    for (const std::string name : {"NOTE", "TIP", "IMPORTANT", "WARNING", "CAUTION"})
        EXPECT_EQ(RenderAll({"> [!" + name + "]", "> *a*"}), "@ @" + name + "\n@ a\n");
    EXPECT_EQ(RenderAll({"> [!note]", "a"}), "@ @note\na\n") << "text without the mark of the quote";
    EXPECT_EQ(RenderAll({">", "> [!TIP]", ">", "> a"}), "@\n@ @TIP\n@\n@ a\n");
    for (const char* plain : {"[!nope]", "[!INFO]", "[!NOTE] t"}) EXPECT_EQ(Render(std::string("> ") + plain), std::string("@ ") + plain);
    // Only GitHub's own places: the start of a quote that is not inside another block and goes on below.
    for (const std::vector<std::string>& none : std::vector<std::vector<std::string>>{
             {"> [!TIP]"}, {"> [!TIP]", ""}, {"> [!TIP]", "- a"}, {"> [!TIP]", "> ==="}, {"> [!TIP]", "> |---|"}, {"- > [!TIP]", "  > a"}, {"> > [!TIP]", "> > a"},
             {"> a", ">", "> [!TIP]", "> a"}, {"> # a", "> [!TIP]", "> a"}, {"> - [!TIP]", ">   a"}, {"- a", "", "  > [!TIP]", "  > a"}})
        EXPECT_NE(RenderAll(none).find("[!TIP]"), std::string::npos) << none[0];
}

TEST(Block, B11_BarOfACallout) {
    // For each line, the kind of the callout from 1, or '-' for the bar of another quote and '.' if there is none
    const auto bars = [](const std::vector<std::string>& lines) {
        std::string out;
        for (const Styled& s : StyleAll(lines)) {
            char bar = '.';
            for (const char c : s.styles) {
                if (bar != '.') break;
                if (c == static_cast<char>(QuoteBar)) bar = '-';
                else if (c >= static_cast<char>(CalloutBar1) && c < static_cast<char>(CalloutBar1 + 5)) bar = static_cast<char>('1' + c - static_cast<char>(CalloutBar1));
            }
            out += bar;
        }
        return out;
    };
    EXPECT_EQ(bars({"> [!NOTE]", "> a", ">", "> b", "c", "> d", "", "> e"}), "1111.1.-");
    EXPECT_EQ(bars({"> [!CAUTION]", "> - a", "> ```", "> > b", "> ```", "> c", "> | d |", "> |---|", "> <div>", ">", "> # e"}), "55555555555");
    EXPECT_EQ(bars({"> [!TIP]", "> a", "> [!NOTE]", "> b"}), "2222") << "a second mark is text";
    EXPECT_EQ(bars({"> a", "> [!NOTE]", "> b"}), "---");
    EXPECT_EQ(bars({"> [!TIP]", "> a", "# b", "> c"}), "22.-");
    EXPECT_EQ(bars({"- > [!TIP]", "  > a", "```", "> b", "```"}), "--...");
    EXPECT_EQ(bars({"- > a", "> b", "> [!TIP]", "> c"}), "----") << "a new quote after the list";
    EXPECT_EQ(bars({"- > a", "", "> [!TIP]", "> c"}), "-.22");
    const auto styled = StyleAll({"> [!TIP]", "> > a"});
    EXPECT_EQ(styled[1].styles.substr(0, 3), (std::string{static_cast<char>(CalloutBar1 + 1), Text, static_cast<char>(QuoteBar)})) << "a quote inside";
    EXPECT_EQ(StyleAll({"> [!TIP]", "> a"}, 0, 5, true)[1].styles[0], static_cast<char>(Dim)) << "source";
}

TEST(Block, B03_CodeFence) {
    int s = 0;
    EXPECT_EQ(Render("````cpp\n", 0, 5, false, &s), "cpp\n");
    EXPECT_EQ(Render("# **not** md\n", s, 6, false, &s), "# **not** md\n");
    s = StateAfter("```\n", s, 7);
    EXPECT_EQ(s & ModeMask, InFence) << "a shorter fence must not close";
    s = StateAfter("~~~~\n", s, 8);
    EXPECT_EQ(s & ModeMask, InFence) << "another character must not close";
    EXPECT_EQ(Render("````\n", s, 9, false, &s), "\n");
    EXPECT_EQ(s, None);
}

TEST(Block, B03_FenceInListItem) {
    EXPECT_EQ(RenderAll({"- ```", "  *a*", "", "  *b*", "*c*"}), "@ \n  *a*\n\n  *b*\nc\n");
    EXPECT_EQ(RenderAll({"1. x", "", "   ~~~", "   *a*", "- *c*"}), "1. x\n\n   \n   *a*\n@ c\n");
    EXPECT_EQ(RenderAll({"[^n]: ~~~", "    *a*", "*c*"}), "[^n]: \n    *a*\nc\n") << "footnote";
    EXPECT_EQ(RenderAll({"- a", "```", "*b*", "```", "*c*"}), "@ a\n\n*b*\n\nc\n") << "not in the item";
}

TEST(Block, B03_FenceInQuote) {
    int s = 0;
    EXPECT_EQ(Render("> ```cpp", 0, 5, false, &s), "@ cpp");
    EXPECT_EQ(Render("> *a*", s, 6, false, &s), "@ *a*");
    EXPECT_EQ(Render("*a*", s), "a") << "the code block ends with the quote";
    EXPECT_EQ(Render("> ```", s, 7, false, &s), "@");
    EXPECT_EQ(Render("> *a*", s), "@ a");
}

TEST(Block, B12_LinesOfACodeBlock) {
    const auto blocks = [](const std::vector<std::string>& lines) {
        std::vector<int> states;
        for (const auto& line : StyleAll(lines)) states.push_back(line.state);
        const Source source{static_cast<int>(lines.size()), [&](int l) { return lines[static_cast<size_t>(l)]; }, [&](int l) { return states[static_cast<size_t>(l)]; }};
        std::string out;
        for (int l = 0; l < source.count; ++l) {
            const auto [first, last] = fence::CodeBlockLines(source, l);
            out += first < 0 ? "-" : std::to_string(first) + std::to_string(last);
            out += ' ';
        }
        return out;
    };
    EXPECT_EQ(blocks({"a", "```math", "x", "", "```", "```", "y", "```", "b"}), "- 14 14 14 14 57 57 57 - ");
    EXPECT_EQ(blocks({"~~~", "```", "x"}), "02 02 02 ") << "not closed";
    EXPECT_EQ(blocks({"> ```", "> x", ">", "> ```", "> a"}), "03 03 03 03 - ");
    EXPECT_EQ(blocks({"> ```", "> x", "```", "y", "```"}), "01 01 24 24 24 ") << "ends with the quote";
    EXPECT_EQ(blocks({"- ```", "  x", "```", "y"}), "01 01 23 23 ") << "ends with the list item";
}

TEST(Block, B12_BothMarksAreShown) {
    Reveal inside;
    inside.fence = true;
    const auto look = [&](std::string_view line, int above) {
        std::string styles, out;
        const Source source{2, [&](int l) { return std::string(l ? line : ""); }, [&](int) { return above; }};
        paragraph::StyleLines(source, 1, 1, [&](int) { return inside; }, {}, [&](int l, const std::string& s, int) { if (l == 1) styles = s; });
        for (const char s : styles) out += s == static_cast<char>(CodeHidden) ? '.' : s == static_cast<char>(CodeMark) ? 'm' : s == static_cast<char>(QuoteBar) ? '|' : ' ';
        return out;
    };
    EXPECT_EQ(look("```c", 0), "mmm ");
    EXPECT_EQ(look("```", StateAfter("```c", 0, 4)), "mmm");
    EXPECT_EQ(look("> ```", 0), "| mmm") << "the mark of the quote is not touched";
}

TEST(Block, B06_IndentedCode) {
    EXPECT_TRUE(LastIsCode({"", "    *a*"}));
    EXPECT_TRUE(LastIsCode({"", "\ta"}));
    EXPECT_TRUE(LastIsCode({"# h", "    a"}));
    EXPECT_FALSE(LastIsCode({"text", "    a"})) << "a paragraph goes on";
    EXPECT_FALSE(LastIsCode({"- a", "", "    b"})) << "text of the list item";
    EXPECT_FALSE(LastIsCode({"- a", "    - b", "        - c"}));
    EXPECT_TRUE(LastIsCode({">     a"}));
    EXPECT_FALSE(LastIsCode({"> a", ">     b"}));
    EXPECT_TRUE(LastIsCode({"- a", "", "      b"}));
    EXPECT_TRUE(LastIsCode({"- a", "", "b", "", "    c"})) << "after the list";
}

TEST(Block, B04_RuleAndFrontMatter) {
    const int rule = StateAfter("---", 0, 5);
    EXPECT_EQ(rule, IsRule);
    EXPECT_EQ(StateAfter("next", rule, 6) & (ModeMask | IsRule), None);
    const int front = StateAfter("---", 0, 0);
    EXPECT_EQ(front, InFrontMatter);
    EXPECT_EQ(StateAfter("---", front, 3), None);
}

TEST(Block, B05_UnfinishedSyntax) {
    for (const char* line : {"", "\n", "\\", "[", "![", "*", "`", "|", ">", "- ", "1.", "- [", "[a](", "[a](<", "[a](b \"", "<!--", "<a", "<a@", "~", "http://", "www.", "\xEA", "a\xC2", "=", "> ", "- - -"})
        for (const bool raw : {false, true})
            for (const int prev : {0, int(InFence), int(InFrontMatter)}) Render(line, prev, 0, raw);  // Render checks the length
}

TEST(Block, B08_LineEndingsDoNotMatter) {
    const std::vector<std::string> lines{"a *b", "c* [d]", "===", "", "- [x] e", "", "> [!NOTE]", "> f", "", "| g |", "|---|", "| h |", "",
                                         "```cpp", "i", "```", "", "    j", "", "k\\", "l", "***", "[d]: u", "'t'"};
    std::string document[2];
    std::vector<std::string> ended[2];
    for (const std::string& line : lines)
        for (const int i : {0, 1}) {
            ended[i].push_back(line + (i ? "\r\n" : "\n"));
            document[i] += ended[i].back();
        }
    EXPECT_EQ(references::FindReferences(document[0]), references::FindReferences(document[1]));
    const auto unix = StyleAll(ended[0], 0, 1, false, references::FindReferences(document[0]));
    const auto windows = StyleAll(ended[1], 0, 1, false, references::FindReferences(document[1]));
    for (size_t i = 0; i < lines.size(); ++i) {
        EXPECT_EQ(windows[i].styles.substr(0, lines[i].size()), unix[i].styles.substr(0, lines[i].size())) << lines[i];
        EXPECT_EQ(windows[i].state, unix[i].state) << lines[i];
    }
}

TEST(Block, B05_LongLinesAreFast) {
    const auto repeat = [](const char* s, int n) { std::string out; while (n--) out += s; return out; };
    Render(repeat("[", 2000) + "a" + repeat("](u)", 2000));
    references::FindReferences(repeat("[a", 5000) + repeat("]:", 5000));
    for (const char* part : {"*", "*a", "a*", "_a ", "**a* ", "[", "[a](", "`", "` ``", "<", "<a ", "~", "\\", "www.", "http://a_ ", "a@", "a@b.", "<!--", "<?", "<a b=\"", "<a b='", "&", "&amp;", "&a", "_http://a_", "[http://"}) Render(repeat(part, 5000));
}

TEST(Block, B09_HtmlBlocks) {
    EXPECT_EQ(RenderAll({"<div>", "**a**", "# b", "- c", "", "**d**", "</div>"}), "<div>\n**a**\n# b\n- c\n\nd\n</div>\n");
    EXPECT_EQ(RenderAll({"<!-- a", "", "**b**", "--> **c**", "**d**"}), "<!-- a\n\n**b**\n--> **c**\nd\n");
    EXPECT_EQ(RenderAll({"<!-- a --> **b**", "**c**"}), "<!-- a --> **b**\nc\n");
    EXPECT_EQ(RenderAll({"<pre>", "", "*a*", "</PRE>", "*b*"}), "<pre>\n\n*a*\n</PRE>\nb\n");
    EXPECT_EQ(RenderAll({"<script>", "", "*a*", "</script>x", "*b*"}), "<script>\n\n*a*\n</script>x\nb\n");
    EXPECT_EQ(RenderAll({"<?a", "", "*b*", "?>", "<!A", "*c*>", "<![CDATA[", "*d*", "]]>", "*e*"}), "<?a\n\n*b*\n?>\n<!A\n*c*>\n<![CDATA[\n*d*\n]]>\ne\n");
    EXPECT_EQ(RenderAll({"<span class='x'>", "*a*", "</span>", "", "</b>", "*c*"}), "<span class='x'>\n*a*\n</span>\n\n</b>\n*c*\n") << "a tag alone on its line";
    EXPECT_EQ(RenderAll({"text", "<span>", "*a*"}), "text\n<span>\na\n") << "but not in a paragraph";
    EXPECT_EQ(RenderAll({"text", "<div>", "*a*"}), "text\n<div>\n*a*\n");
    for (const char* line : {"<span> *a*", "<div-x> *a*", "<a b=>", "<3", "<b x='>", "    <div>", "<https://a.b>"})
        EXPECT_EQ(StyleAll({line})[0].state & ModeMask, None) << line;
}

TEST(Block, B09_HtmlBlocksInQuotesAndLists) {
    EXPECT_EQ(RenderAll({"> <div>", "> *a*", "*b*"}), "@ <div>\n@ *a*\nb\n");
    EXPECT_EQ(RenderAll({"> <div>", ">", "> *a*"}), "@ <div>\n@\n@ a\n");
    EXPECT_EQ(RenderAll({"> <!--", ">", "> *a*", "> -->", "> *b*"}), "@ <!--\n@\n@ *a*\n@ -->\n@ b\n");
    EXPECT_EQ(RenderAll({"- <div>", "  *a*", "*b*"}), "@ <div>\n  *a*\nb\n");
    EXPECT_EQ(RenderAll({"- <!--", "", "  *a*", "- *b*"}), "@ <!--\n\n  *a*\n@ b\n");
    EXPECT_EQ(RenderAll({"> - <div>", ">   *a*", "> - *b*"}), "@ @ <div>\n@   *a*\n@ @ b\n");
    EXPECT_EQ(RenderAll({"- a", "", " <div>", "*b*"}), "@ a\n\n <div>\n*b*\n") << "after the list";
}

TEST(Block, B09_OnlyTagsAreDimmed) {
    // 'd' for each dimmed character
    const auto dim = [](const std::vector<std::string>& lines) {
        std::string out;
        for (const Styled& s : StyleAll(lines)) {
            for (const char c : s.styles) out += c == static_cast<char>(Dim) ? 'd' : '.';
            out += '/';
        }
        return out;
    };
    EXPECT_EQ(dim({"<p>a</p><!-- b -->c < d"}), "ddd.dddddddddddddd...../");
    EXPECT_EQ(dim({"<div a='>", "b' c>d", "<!--", "e", "-->f"}), "ddddddddd/ddddd./dddd/d/ddd./");
    EXPECT_EQ(dim({"<style>", "a", "</style>"}), "ddddddd/d/dddddddd/");
    EXPECT_EQ(dim({"<!--> a"}), "ddddd../");
}

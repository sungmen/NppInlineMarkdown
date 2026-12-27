// SPDX-License-Identifier: GPL-3.0-or-later
// Unit tests for bold, italic, character references and other marks in text. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include <gtest/gtest.h>

#include <iterator>
#include <string>
#include <vector>

#include "markdown_tools.h"
#include "markdown/entity.h"
#include "markdown/markdown.h"
#include "markdown/paragraph.h"
#include "markdown/references.h"

using namespace markdown;
using namespace markdown_tools;

TEST(Text, T08_SeveralLines) {
    EXPECT_EQ(RenderAll({"**a", "b** ~~c", "", "d~~"}), "a\nb ~~c\n\nd~~\n") << "a blank line ends the paragraph";
    EXPECT_EQ(RenderAll({"`a *b", "c*` *d*"}), "a *b\nc* d\n");
    EXPECT_EQ(RenderAll({"[a", "b](u", "'t')"}), "a\nb@\n\n");
    EXPECT_EQ(RenderAll({"x <!-- *a*", "*b* --> *c*"}), "x <!-- *a*\n*b* --> c\n");
    EXPECT_EQ(RenderAll({"- *a", "  b*", "- *c", "- d*"}), "@ a\n  b\n@ *c\n@ d*\n");
    EXPECT_EQ(RenderAll({"> *a", "> b*", "> *c", "d*"}), "@ a\n@ b\n@ c\nd\n");
    EXPECT_EQ(RenderAll({"> *a", ">> b*"}), "@ *a\n@ b*\n") << "another quote";
    EXPECT_EQ(RenderAll({"*a", "# b*"}), "*a\n@b*\n");
    EXPECT_EQ(RenderAll({"*a", "| b* |", "|---|"}), "*a\n@ b* @\n@@@@@\n");
    EXPECT_EQ(RenderAll({"a\\", "b"}), "a\nb\n") << "line break";
}

TEST(Text, T08_AnyLineCanBeStyledAlone) {
    const std::vector<std::string> lines{"x", "", "- *a", "  b", "c* [d", "e](f)", "===", "> *g", "h*", "", "| *i* |", "|---|", "j **k", "l**", "---", "m",
                                         "", "> <!--", ">", "> *n*", "> -->", "- <div a='", "  *o*", "", "> - | p |", ">   |---|", ">   | &amp; |"};
    const auto all = StyleAll(lines, 0, 0);
    for (int from = 0; from < static_cast<int>(lines.size()); ++from) {
        const Source source{static_cast<int>(lines.size()), [&](int l) { return lines[static_cast<size_t>(l)]; },
                            [&](int l) { return all[static_cast<size_t>(l)].state; }};
        int seen = 0;
        paragraph::StyleLines(source, from, from, [](int) { return false; }, {}, [&](int l, const std::string& styles, int state) {
            seen += l == from;
            EXPECT_EQ(styles, all[static_cast<size_t>(l)].styles) << from << " " << l;
            EXPECT_EQ(state, all[static_cast<size_t>(l)].state) << from << " " << l;
        });
        EXPECT_EQ(seen, 1) << from;
    }
}

TEST(Text, T08_OnlyTheCaretLineIsSource) {
    const std::vector<std::string> lines{"**a", "b**"};
    const Source source{2, [&](int l) { return lines[static_cast<size_t>(l)]; }, [](int) { return 0; }};
    std::string out;
    paragraph::StyleLines(source, 0, 0, [](int l) { return l == 0; }, {},
               [&](int l, const std::string& styles, int) { out += Visible(lines[static_cast<size_t>(l)], styles, l == 0) + "\n"; });
    EXPECT_EQ(out, "**a\nb\n");
}

TEST(Text, T08_VeryLongParagraph) {
    const std::vector<std::string> lines(700, "*a* b");
    for (const Styled& line : StyleAll(lines)) EXPECT_EQ(Visible("*a* b", line.styles), "a b");
}

TEST(Text, T01_InlineMarksAreHidden) {
    EXPECT_EQ(Render("a **b** *c* ***d*** ~~e~~ ~f~ `g*h*`"), "a b c d e f g*h*");
    EXPECT_EQ(Render("**bold *it* x**"), "bold it x");
    EXPECT_EQ(Render("*a **b** c* **a *b***"), "a b c a b");
    EXPECT_EQ(Render("__a__ _b_ `` c`d `` `` ` ``"), "a b c`d `");
}

TEST(Text, T02_OtherMarksStay) {
    EXPECT_EQ(Render("snake_case_name 2 * 3 * 4"), "snake_case_name 2 * 3 * 4");
    EXPECT_EQ(Render("foo_bar_ baz"), "foo_bar_ baz") << "underscore inside a word does not open";
    EXPECT_EQ(Render("**unclosed `x"), "**unclosed `x");
    EXPECT_EQ(Render("\\*literal\\*"), "*literal*");
}

TEST(Text, T02_EmphasisFollowsCommonMark) {
    // Examples of the CommonMark spec 0.31.2, section "Emphasis and strong emphasis" (John MacFarlane, CC BY-SA 4.0, see THIRD_PARTY_NOTICES.md)
    const std::pair<const char*, const char*> cases[] = {
        {"a * foo bar*", "a * foo bar*"}, {"a*\"foo\"*", "a*\"foo\"*"}, {"foo*bar*", "foobar"}, {"5*6*78", "5678"},
        {"foo_bar_", "foo_bar_"}, {"aa_\"bb\"_cc", "aa_\"bb\"_cc"}, {"foo-_(bar)_", "foo-(bar)"}, {"_foo*", "_foo*"},
        {"*foo bar *", "*foo bar *"}, {"*(*foo)", "*(*foo)"}, {"*(*foo*)*", "(foo)"}, {"*foo*bar", "foobar"},
        {"_foo_bar_baz_", "foo_bar_baz"}, {"** foo bar**", "** foo bar**"}, {"foo**bar**", "foobar"},
        {"**foo\"*bar*\"foo**", "foo\"bar\"foo"}, {"*foo**bar**baz*", "foobarbaz"}, {"*foo**bar*", "foo**bar"},
        {"***foo** bar*", "foo bar"}, {"foo***bar***baz", "foobarbaz"}, {"foo******bar*********baz", "foobar***baz"},
        {"****foo*", "***foo"}, {"**foo***", "foo*"}, {"*foo****", "foo***"}, {"*foo _bar* baz_", "foo _bar baz_"},
        {"**foo **bar baz**", "**foo bar baz"}, {"*a `*`*", "a *"}, {"foo *\\**", "foo *"}, {"x ~~~a~~~ ~~b~", "x ~~~a~~~ ~~b~"}, {"x*~b!*", "x~b!"}, {"~~a ~b ~~", "~~a ~b ~~"}, {"x ~~a ~b~~", "x ~~a ~b~~"}, {"x~~***)**", "x~~***)**"},
        {"**\xEA\xB0\x95\xEC\xA1\xB0**\xEB\x8A\x94", "\xEA\xB0\x95\xEC\xA1\xB0\xEB\x8A\x94"},
        {"**a(b)**\xEB\x8A\x94", "**a(b)**\xEB\x8A\x94"},
    };
    for (const auto& [line, want] : cases) EXPECT_EQ(Render(line), want) << line;
}

TEST(Text, T02_NotStandard) {
    EXPECT_EQ(Render("==a=="), "==a==");
}

TEST(Text, T04_RawLineShowsSource) {
    for (const char* line : {"## **x** [a](b) #", "- [ ] `a`", "> [!NOTE]", "| a | b |", "---"})
        EXPECT_EQ(Render(line, 0, 5, true), line);
}

// The line with the caret at each '|' of these texts, or the text between two '|' selected
TEST(Text, T04_OnlyWhatTheCaretTouches) {
    const auto show = [](std::string text) {
        const size_t from = text.find('|');
        text.erase(from, 1);
        const size_t second = text.find('|');
        if (second != std::string::npos) text.erase(second, 1);
        const size_t to = second == std::string::npos ? from : second;
        // Show the hidden characters as '.' and the others as they are.
        std::vector<std::string> lines(1), out;
        std::vector<size_t> starts = {0};
        for (size_t i = 0; i < text.size(); ++i) {
            lines.back() += text[i];
            if (text[i] == '\n') lines.emplace_back(), starts.push_back(i + 1);
        }
        const Source source{static_cast<int>(lines.size()), [&](int l) { return lines[static_cast<size_t>(l)]; }, [](int) { return 0; }};
        const auto reveal = [&](int l) -> Reveal {
            const size_t start = starts[static_cast<size_t>(l)], end = start + lines[static_cast<size_t>(l)].size();
            return from >= start && (from < end || end == text.size()) ? Reveal(from - start, to - start) : Reveal();
        };
        std::string all;
        paragraph::StyleLines(source, 0, source.count - 1, reveal, references::FindReferences(text), [&](int l, const std::string& styles, int) {
            all += Visible(lines[static_cast<size_t>(l)], styles);
        });
        return all;
    };
    EXPECT_EQ(show("a| **b** *c*"), "a b c");
    EXPECT_EQ(show("a |**b** *c*"), "a **b** c") << "right before it";
    EXPECT_EQ(show("a **b|** *c*"), "a **b** c");
    EXPECT_EQ(show("a **b**| *c*"), "a **b** c") << "right after it";
    EXPECT_EQ(show("a **b** |*c*"), "a b *c*");
    EXPECT_EQ(show("|***a***"), "***a***") << "marks next to each other";
    EXPECT_EQ(show("**a *b|***"), "**a *b***");
    EXPECT_EQ(show("**a| *b* c**"), "**a b c**") << "not what is inside";
    EXPECT_EQ(show("[a|](b) `c` [d](e)"), "[a](b) c d@");
    EXPECT_EQ(show("[a](b) `c|` ![d](e)"), "a@ `c` @d");
    EXPECT_EQ(show("&lt;| &gt; \\*"), "&lt; > *");
    EXPECT_EQ(show("&lt; \\*|"), "< \\*");
    EXPECT_EQ(show("**a\nb|** *c*"), "**a\nb** c") << "over two lines";
    EXPECT_EQ(show("a|\n*b*\n"), "a\nb\n");
    EXPECT_EQ(show("*a* *|b* *c|* *d*"), "a *b* *c* d") << "selected";
    EXPECT_EQ(show("- a| *b*"), "@ a b");
    EXPECT_EQ(show("|- *b*"), "- b");
    EXPECT_EQ(show("- [ ]| a"), "- [ ] a");
    EXPECT_EQ(show("- [ ] |a"), "@ a");
    EXPECT_EQ(show(">| a"), "> a");
    EXPECT_EQ(show("> a|"), "@ a");
    EXPECT_EQ(show("> [!N|OTE]\n> a"), "@ [!NOTE]\n@ a");
    EXPECT_EQ(show("# a| *b* #"), "# a b #") << "the marks of a heading as long as the caret is in it";
    EXPECT_EQ(show("```c|\nx\n```"), "```c\nx\n");
    EXPECT_EQ(show("-|--"), "---");
    EXPECT_EQ(show("a[^x]|\n\n[^x]: b"), "a[^x]\n\n[1]: b");
}

// Scintilla moves the caret over hidden characters next to it and does not delete them, so there must be none.
TEST(Text, T04_NothingHiddenNextToTheCaret) {
    const char* pieces[] = {"*", "**", "_", "~~", "`", "``", "[", "](u)", "![", "]", "[x]", "[^n]", "&lt;", "\\*", "\\", "<http://a.b>", "<b>", "a", " ", "b c",
                            "\n", "\n\n", "\n- ", "\n- [ ] ", "\n> ", "\n1. ", "\n# ", " #", "\n---\n", "\n===\n", "\n```\n", "\n> [!NOTE]\n", "$$", "|", "\n|-|\n"};
    unsigned seed = 1;
    const auto random = [&](size_t n) { return (seed = seed * 1103515245 + 12345) / 65536 % n; };
    for (int round = 0; round < 20000; ++round) {
        std::string text;
        for (size_t i = 0, n = 1 + random(14); i < n; ++i) text += pieces[random(std::size(pieces))];
        const References references = references::FindReferences(text += "\n\n[x]: u\n[^n]: v\n");
        std::vector<std::string> lines(1);
        for (const char c : text) {
            lines.back() += c;
            if (c == '\n') lines.emplace_back();
        }
        const int line = static_cast<int>(random(lines.size()));
        const std::string& own = lines[static_cast<size_t>(line)];
        const size_t caret = random(own.size() + (own.ends_with('\n') ? 0 : 1));
        const Source source{static_cast<int>(lines.size()), [&](int l) { return lines[static_cast<size_t>(l)]; }, [](int) { return 0; }};
        paragraph::StyleLines(source, 0, source.count - 1, [&](int l) { return l == line ? Reveal(caret, caret) : Reveal(); }, references, [&](int l, const std::string& styles, int) {
            if (l != line) return;
            for (const size_t p : {caret - 1, caret}) {
                if (p >= own.size()) continue;
                const int s = static_cast<unsigned char>(styles[p]);
                const bool hidden = s == Hidden || s == CodeHidden || s == LinkIcon || s == ImageIcon || (s >= Bullet1 && s <= Bullet4) ||
                                    (s >= Unchecked && s <= TableRight) || (s >= HeadingIcon1 && s < Callout1) || s >= CalloutIcon1;
                ASSERT_FALSE(hidden) << text << "line " << line << ", caret " << caret << ", style " << s;
            }
        });
        if (HasFatalFailure()) return;
    }
}

TEST(Text, T11_CharacterReferences) {
    EXPECT_EQ(Render("&copy; &amp; &lt;b&gt; &#35;&#x1F600;&#X22; &nbsp;|"), "\xC2\xA9 & <b> #\xF0\x9F\x98\x80\" \xC2\xA0|");
    EXPECT_EQ(Render("&#0;&#xD800;&#x110000;"), "\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD");
    EXPECT_EQ(Render("&amp;&amp;&#9;x"), "&& x") << "the same one twice";
    EXPECT_EQ(Render("*&#42;a* &#42;b*"), "*a *b*") << "not a mark";
    EXPECT_EQ(Render("# &amp; b"), "@& b");
    EXPECT_EQ(Render("[a&lt;](&amp;)"), "a<@");
    for (const char* line : {"&nbsp", "&x;", "&;", "&#;", "&#x;", "&#87654321;", "&#abcdef0;", "&COPYY;", "\\&amp;", "`&amp;`", "<a b=\"&amp;\">",
                             "<https://a.b?c&amp;d>", "https://a.b?c&copy;d", "&#1;", "&#x85;", "&NotEqualTilde;"})
        EXPECT_NE(Render(line).find('&'), std::string::npos) << line;
    EXPECT_EQ(Render("&amp;", 0, 5, true), "&amp;") << "source";
    const auto base = [](const std::string& line, size_t at) { return entity::EntityOf(static_cast<unsigned char>(StyleAll({line})[0].styles[at]))->base; };
    EXPECT_EQ(base("**&amp;**", 2), Bold);
    EXPECT_EQ(base("[&amp;](u)", 1), Link);
    EXPECT_EQ(base("&amp;", 0), Text);
    References ansi;
    ansi.unicode = false;
    const std::string line = "&copy;&amp;";
    EXPECT_EQ(Visible(line, StyleAll({line}, 0, 5, false, ansi)[0].styles), "&copy;&") << "not in every ANSI document";
}

TEST(Text, T11_ManyCharacterReferences) {
    std::string line;
    for (int i = 0; i < 400; ++i) line += "&#" + std::to_string(0x4E00 + i) + ";";
    EXPECT_NE(Render(line).find("&#"), std::string::npos) << "there are not enough styles for all of them";
    EXPECT_EQ(Render("&amp;"), "&") << "one that was used before";
}

TEST(Text, T13_Math) {
    for (const char* line : {"$$a *b* c_1_ \\{x\\} &amp; ~~d~~$$", "$$ *a* $$ ", "$$a *b*$$ *x* $$c$$", "$$a ![x](u) <br> *b*$$", "  $$*a*$$",
                             "$x_1$ and $y_2$", "$5 and $6"})
        EXPECT_EQ(Render(line), line);
    EXPECT_EQ(Render("$$a *b* \\{$$", 0, 5, true), "$$a *b* \\{$$");
    EXPECT_EQ(StyleAll({"$$a *b*$$"}, 0, 5, true)[0].styles, std::string(9, static_cast<char>(Text))) << "source looks the same";
    EXPECT_EQ(RenderAll({"$$", "a *b* \\\\", "**c**", "$$", "", "*d*"}), "$$\na *b* \\\\\n**c**\n$$\n\nd\n");
    EXPECT_EQ(RenderAll({"> $$a", "> *b*$$"}), "@ $$a\n@ *b*$$\n");
    EXPECT_EQ(RenderAll({"- x", "", "$$*a*$$"}), "@ x\n\n$$*a*$$\n");
    EXPECT_EQ(Render("- $$*a*$$"), "@ $$*a*$$");
    EXPECT_EQ(Render("- > $$*a*$$"), "@ @ $$*a*$$");
    EXPECT_EQ(Render("> - $$*a*$$"), "@ @ $$*a*$$");
    EXPECT_EQ(RenderAll({"- x", "", "  $$*a*$$"}), "@ x\n\n  $$*a*$$\n");
    EXPECT_EQ(Render("$`a *b* \\{`$"), "$a *b* \\{$");
    EXPECT_EQ(RenderAll({"```math", "a *b*", "```"}), "math\na *b*\n\n");
    // Not math on GitHub
    EXPECT_EQ(Render("$a*b*c$"), "$abc$");
    EXPECT_EQ(Render("x $$*a*$$"), "x $$a$$");
    EXPECT_EQ(Render("$$*a*$$ x"), "$$a$$ x");
    EXPECT_EQ(Render("$$*a* `c`$$"), "$$a c$$");
    EXPECT_EQ(Render("$$*a* [c](u)$$"), "$$a c@$$");
    EXPECT_EQ(Render("$$*a* https://a.b $$"), "$$a https://a.b $$");
    EXPECT_EQ(Render("$$*a* m@a.bc $$"), "$$a m@a.bc $$");
    EXPECT_EQ(Render("$$*a* <b>c</b>$$"), "$$a <b>c</b>$$");
    EXPECT_EQ(Render("# $$*a*$$"), "@$$a$$");
    EXPECT_EQ(RenderAll({"$$*a*$$", "==="}), "$$a$$\n\n");
    EXPECT_EQ(RenderAll({"$$", "*a*", "", "$$"}), "$$\na\n\n$$\n");
}

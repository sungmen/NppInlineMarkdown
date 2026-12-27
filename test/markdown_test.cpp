// SPDX-License-Identifier: GPL-3.0-or-later
// Unit tests for syntax analysis. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include "markdown.h"

#include <gtest/gtest.h>

#include <iterator>
#include <string>
#include <vector>

using namespace markdown;

namespace {

struct Styled {
    std::string styles;
    int state = 0;
};

// Styles lines whose first line has the given number and follows a line with the state prev.
std::vector<Styled> StyleAll(const std::vector<std::string>& lines, int prev = 0, int number = 5, bool raw = false,
                             const References& references = {}) {
    std::vector<Styled> out(lines.size());
    const Source source{number + static_cast<int>(lines.size()),
                        [&](int l) { return lines[static_cast<size_t>(l - number)]; },
                        [&](int) { return prev; }};
    if (prev & Paragraph) {
        // Put a line of text above, so that the first line continues its paragraph.
        std::vector<std::string> all{"text"};
        all.insert(all.end(), lines.begin(), lines.end());
        out = StyleAll(all, 0, number - 1, raw, references);
        out.erase(out.begin());
        return out;
    }
    // Styling starts one line above the first line asked for.
    StyleLines(source, number + 1, number + static_cast<int>(lines.size()) - 1, [&](int) { return raw; }, references,
               [&](int l, const std::string& styles, int state) { out[static_cast<size_t>(l - number)] = {styles, state}; });
    return out;
}

// The line without hidden characters. Styles replaced by another symbol are shown as a single '@'.
std::string Visible(const std::string& line, const std::string& st, bool raw = false) {
    EXPECT_EQ(st.size(), line.size()) << line;
    std::string out;
    int last = -1;
    for (size_t i = 0; i < line.size() && i < st.size(); ++i) {
        const int s = static_cast<unsigned char>(st[i]);
        const bool icon = s == LinkIcon || s == ImageIcon || (s >= Bullet1 && s <= Bullet4) ||
            (s >= Unchecked && s <= TableRight) || (s >= HeadingIcon1 && s < Callout1) || (s >= CalloutIcon1 && s < StyleEnd);
        if (const Entity* entity = EntityOf(s)) out += entity->glyph;
        else if (raw || !(s == Hidden || s == CodeHidden || icon)) out += line[i];
        else if (icon && s != last) out += '@';
        last = s;
    }
    return out;
}

std::string Render(const std::string& line, int prev = 0, int number = 5, bool raw = false, int* next = nullptr,
                   const std::string& below = "") {
    const Styled st = StyleAll({line, below}, prev, number, raw)[0];
    if (next) *next = st.state;
    return Visible(line, st.styles, raw);
}

int StateAfter(const std::string& line, int prev = 0, int number = 5) {
    int state = 0;
    Render(line, prev, number, false, &state);
    return state;
}

// Renders several lines together, with the reference definitions among them.
std::string RenderAll(const std::vector<std::string>& lines) {
    std::string document, out;
    for (const std::string& line : lines) document += line + "\n";
    const auto styled = StyleAll(lines, 0, 1, false, FindReferences(document));
    for (size_t i = 0; i < lines.size(); ++i) out += Visible(lines[i], styled[i].styles) + "\n";
    return out;
}

// Whether the last of these lines is shown as code
bool LastIsCode(const std::vector<std::string>& lines) {
    const std::string st = StyleAll(lines, 0, 1).back().styles;
    return !st.empty() && st.back() == static_cast<char>(Code);
}

int Level(const std::string& line, int prev = 0) { return HeadingLevel(StateAfter(line, prev)); }

}  // namespace

TEST(Heading, H01_LevelsOneToSix) {
    for (int i = 1; i <= 6; ++i) EXPECT_EQ(Level(std::string(static_cast<size_t>(i), '#') + " a\n"), i);
    EXPECT_EQ(Level("###### a"), 6) << "without a line break";
    EXPECT_EQ(Level("   # a"), 1);
    EXPECT_EQ(Render("# a ##  "), "@ a  ") << "closing marks";
    EXPECT_EQ(Render("# a#"), "@ a#");
    EXPECT_EQ(Render("## 제목 **강조**\r\n"), "@ 제목 강조\r\n");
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

TEST(Text, T08_SeveralLines) {
    EXPECT_EQ(RenderAll({"**a", "b** ~~c", "", "d~~"}), "a\nb ~~c\n\nd~~\n") << "a blank line ends the paragraph";
    EXPECT_EQ(RenderAll({"`a *b", "c*` *d*"}), "a *b\nc* d\n");
    EXPECT_EQ(RenderAll({"[a", "b](u", "'t')"}), "a\nb@\n\n");
    EXPECT_EQ(RenderAll({"x <!-- *a*", "*b* --> *c*"}), "x <!-- *a*\n*b* --> c\n");
    EXPECT_EQ(RenderAll({"- *a", "  b*", "- *c", "- d*"}), "@ a\n  b\n@ *c\n@ d*\n");
    EXPECT_EQ(RenderAll({"> *a", "> b*", "> *c", "d*"}), "@ a\n@ b\n@ c\nd\n");
    EXPECT_EQ(RenderAll({"> *a", ">> b*"}), "@ *a\n@ b*\n") << "another quote";
    EXPECT_EQ(RenderAll({"*a", "# b*"}), "*a\n@ b*\n");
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
        StyleLines(source, from, from, [](int) { return false; }, {}, [&](int l, const std::string& styles, int state) {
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
    StyleLines(source, 0, 0, [](int l) { return l == 0; }, {},
               [&](int l, const std::string& styles, int) { out += Visible(lines[static_cast<size_t>(l)], styles, l == 0) + "\n"; });
    EXPECT_EQ(out, "**a\nb\n");
}

TEST(Text, T08_VeryLongParagraph) {
    const std::vector<std::string> lines(700, "*a* b");
    for (const Styled& line : StyleAll(lines)) EXPECT_EQ(Visible("*a* b", line.styles), "a b");
}

TEST(Text, T09_ReferenceLinks) {
    const std::string def = "[Foo  *x*]: /url 'title'";
    const std::pair<const char*, const char*> cases[] = {
        {"[a][foo *X*]", "a@"}, {"[foo *x*][]", "foo x@"}, {"[foo *x*] b", "foo x@ b"}, {"![foo *x*]", "@foo x"},
        {"[a][b]", "[a][b]"}, {"[foo *x*][b]", "[foo x][b]"}, {"[a] [foo *x*]", "[a] foo x@"}, {"[foo *x*](u)", "foo x@"},
        {"\\[foo *x*]", "[foo x]"}, {"[a [foo *x*] b](u)", "[a foo x@ b](u)"},
        {"`[foo *x*]`", "[foo *x*]"}, {"# [a][foo *x*]", "@ a"}, {"[foo", "[foo"}, {"[foo *x*][ ]", "foo x@[ ]"},
    };
    for (const auto& [line, want] : cases) {
        EXPECT_EQ(RenderAll({line, "", def}), std::string(want) + "\n\n" + def + "\n") << line;
    }
}

TEST(Text, T10_ReferenceDefinitions) {
    const auto labels = [](const std::string& document) {
        const References found = FindReferences(document);
        std::string out;
        for (const char* label : {"a", "b", "c d"}) out += found.contains(label) ? label[0] : '-';
        return out;
    };
    EXPECT_EQ(labels("[a]: x\n[B]: <y z> \"t\"\r\n[C\nD]:\n  z\n  't\n t'\n"), "abc");
    EXPECT_EQ(labels("> [a]: x\n\n- [b]: y\n"), "ab-") << "in a quote or list";
    EXPECT_EQ(labels("[a]: x\n'not a title' b\n[b]: y"), "a--") << "a paragraph goes on";
    for (const char* none : {"text\n[a]: x", "```\n[a]: x\n```", "    [a]: x", "[a]:", "[a]: x y", "[a] : x", "\\[a]: x", "[a]: <x", "[a]: x \"t\" y"})
        EXPECT_EQ(labels(none), "---") << none;
    EXPECT_TRUE(FindReferences("[^1]: x\n\n[ ]: y").empty());
    EXPECT_EQ(RenderAll({"[a]: x", "===", "", "[a]"}), "[a]: x\n===\n\na@\n") << "nothing to make a heading of";
    const auto styled = StyleAll({"[a]: x", "*b*"});
    EXPECT_EQ(styled[0].styles, std::string(6, static_cast<char>(Dim)));
    EXPECT_EQ(Visible("*b*", styled[1].styles), "b");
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
    // Examples of the CommonMark spec, section "Emphasis and strong emphasis"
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

TEST(Text, T03_Addresses) {
    EXPECT_EQ(Render("<https://a.b/*c*> <a@b.c>"), "https://a.b/*c* a@b.c");
    EXPECT_EQ(Render("https://a.b/_c_ www.a.b/_c_"), "https://a.b/_c_ www.a.b/_c_");
    EXPECT_EQ(Render("(https://a.b/*c*)"), "(https://a.b/*c*)");
    for (const char* line : {"\"https://a.b", "\xEA\xB0\x80https://a.b", "www.a.b"})
        EXPECT_EQ(StyleAll({line})[0].styles.back(), static_cast<char>(Link)) << line;
    for (const char* line : {"ahttps://a.b", "https://a_b.c", "https://a.b_", "\"www.a.b"}) EXPECT_EQ(StyleAll({line})[0].styles.back(), static_cast<char>(Text)) << line;
    EXPECT_EQ(StyleAll({"_https://a.b_"})[0].styles, static_cast<char>(Hidden) + std::string(11, static_cast<char>(Link)) + static_cast<char>(Hidden));
    EXPECT_EQ(StyleAll({"[ https://a.b"})[0].styles.back(), static_cast<char>(Link));
    EXPECT_EQ(Render("a <b title=\"*x*\"> <!-- *y* --> <3"), "a <b title=\"*x*\"> <!-- *y* --> <3");
}

TEST(Text, T03_LinksAndImages) {
    EXPECT_EQ(Render("[a](<b c> \"t (x\") [a]() [a](b 'c')"), "a@ a@ a@");
    EXPECT_EQ(Render("[a [b](c) d](e)"), "[a b@ d](e)") << "no link inside a link";
    EXPECT_EQ(Render("[![i](p.png)](u)"), "i@");
    EXPECT_EQ(Render("[a `]` b](c)"), "a ] b@");
    EXPECT_EQ(Render("*[a*](b)"), "*a*@");
    EXPECT_EQ(Render("see [t](http://a_b_c/(x)) ![i](p.png)"), "see t@ @i");
    for (const char* line : {"arr[0] (x)", "[a] x)", "[a]b(x)", "[a](x", "[a](b c)", "[a](b \"c)", "[a](<b)"}) EXPECT_EQ(Render(line), line);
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
        StyleLines(source, 0, source.count - 1, reveal, FindReferences(text), [&](int l, const std::string& styles, int) {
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
        const References references = FindReferences(text += "\n\n[x]: u\n[^n]: v\n");
        std::vector<std::string> lines(1);
        for (const char c : text) {
            lines.back() += c;
            if (c == '\n') lines.emplace_back();
        }
        const int line = static_cast<int>(random(lines.size()));
        const std::string& own = lines[static_cast<size_t>(line)];
        const size_t caret = random(own.size() + (own.ends_with('\n') ? 0 : 1));
        const Source source{static_cast<int>(lines.size()), [&](int l) { return lines[static_cast<size_t>(l)]; }, [](int) { return 0; }};
        StyleLines(source, 0, source.count - 1, [&](int l) { return l == line ? Reveal(caret, caret) : Reveal(); }, references, [&](int l, const std::string& styles, int) {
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
            const auto [first, last] = CodeBlockLines(source, l);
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
        StyleLines(source, 1, 1, [&](int) { return inside; }, {}, [&](int l, const std::string& s, int) { if (l == 1) styles = s; });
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

// The level of the section each line starts, or '.' if it starts none
std::string Sections(const std::vector<std::string>& lines) {
    std::string out;
    for (const Styled& s : StyleAll(lines, 0, 0)) out += SectionLevel(s.state) ? static_cast<char>('0' + SectionLevel(s.state)) : '.';
    return out;
}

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
    EXPECT_EQ(FindReferences(document[0]), FindReferences(document[1]));
    const auto unix = StyleAll(ended[0], 0, 1, false, FindReferences(document[0]));
    const auto windows = StyleAll(ended[1], 0, 1, false, FindReferences(document[1]));
    for (size_t i = 0; i < lines.size(); ++i) {
        EXPECT_EQ(windows[i].styles.substr(0, lines[i].size()), unix[i].styles.substr(0, lines[i].size())) << lines[i];
        EXPECT_EQ(windows[i].state, unix[i].state) << lines[i];
    }
}

TEST(Block, B05_LongLinesAreFast) {
    const auto repeat = [](const char* s, int n) { std::string out; while (n--) out += s; return out; };
    Render(repeat("[", 2000) + "a" + repeat("](u)", 2000));
    FindReferences(repeat("[a", 5000) + repeat("]:", 5000));
    for (const char* part : {"*", "*a", "a*", "_a ", "**a* ", "[", "[a](", "`", "` ``", "<", "<a ", "~", "\\", "www.", "http://a_ ", "a@", "a@b.", "<!--", "<?", "<a b=\"", "<a b='", "&", "&amp;", "&a", "_http://a_", "[http://"}) Render(repeat(part, 5000));
}

// Address of the link at the mark in one of these lines, or the line and column where a footnote leads
std::string LinkIn(std::vector<std::string> lines, char mark = '^') {
    int line = 0;
    size_t column = std::string::npos;
    std::string document;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (const size_t at = lines[i].find(mark); at != std::string::npos) {
            line = static_cast<int>(i);
            column = at;
            lines[i].erase(at, 1);
        }
        document += lines[i] + "\n";
    }
    const References references = FindReferences(document);
    const auto styled = StyleAll(lines, 0, 0, false, references);
    const Source source{static_cast<int>(lines.size()), [&](int l) { return lines[static_cast<size_t>(l)]; },
                        [&](int l) { return styled[static_cast<size_t>(l)].state; }};
    const LinkTarget target = LinkAt(source, line, column, references);
    return target.line < 0 ? target.address : std::to_string(target.line) + ":" + std::to_string(target.column);
}

TEST(Text, T14_AddressAtAPosition) {
    EXPECT_EQ(LinkIn({"a [^b](c.md) d"}), "c.md");
    EXPECT_EQ(LinkIn({"a [b](c^.md \"t\") d"}), "c.md");
    EXPECT_EQ(LinkIn({"a^ [b](c.md) d"}), "") << "before";
    EXPECT_EQ(LinkIn({"a [b](c.md)^ d"}), "") << "after";
    EXPECT_EQ(LinkIn({"[a](x) [**^b**](y)"}), "y");
    EXPECT_EQ(LinkIn({"[b](<c d.md>)^"}), "");
    EXPECT_EQ(LinkIn({"[^b](<c d.md>)"}), "c d.md");
    EXPECT_EQ(LinkIn({"[^b](c\\_d?x=1&amp;y=2)"}), "c_d?x=1&y=2") << "escapes and character references";
    EXPECT_EQ(LinkIn({"[![^i](i.png)](u)"}), "u") << "an image in a link";
    EXPECT_EQ(LinkIn({"![^i](i.png)"}), "i.png");
    EXPECT_EQ(LinkIn({"`[^b](c)`"}), "") << "code";
    EXPECT_EQ(LinkIn({"[^b]()"}), "");
}

TEST(Text, T14_InEveryKindOfBlock) {
    EXPECT_EQ(LinkIn({"x", "", "one [two", "thr^ee](u) four"}), "u") << "over two lines";
    EXPECT_EQ(LinkIn({"one [t^wo", "three](u) four"}), "u");
    EXPECT_EQ(LinkIn({"> - a", ">   [^b](u)"}), "u");
    EXPECT_EQ(LinkIn({"# a [^b](u)"}), "u");
    EXPECT_EQ(LinkIn({"[a](v)", "b [^c](u)", "==="}), "u") << "underlined heading";
    EXPECT_EQ(LinkIn({"| [^a](u) | b |", "|---|---|"}), "u") << "table header";
    EXPECT_EQ(LinkIn({"| a | b |", "|---|---|", "| [a](v) | [^b](u) |"}), "u");
    EXPECT_EQ(LinkIn({"- [ ] [^b](u)"}), "u");
    EXPECT_EQ(LinkIn({"```", "[^b](u)", "```"}), "");
}

TEST(Text, T14_AddressesWithoutBrackets) {
    EXPECT_EQ(LinkIn({"a <https://^x.y> b"}), "https://x.y");
    EXPECT_EQ(LinkIn({"a <m^e@x.y> b"}), "mailto:me@x.y");
    EXPECT_EQ(LinkIn({"a https://^x.y/z. b"}), "https://x.y/z");
    EXPECT_EQ(LinkIn({"a www.^x.y b"}), "http://www.x.y");
    EXPECT_EQ(LinkIn({"a m^e@x.y b"}), "mailto:me@x.y");
    EXPECT_EQ(LinkIn({"a mailto:m^e@x.y b"}), "mailto:me@x.y");
}

TEST(Text, T14_AddressOfALabel) {
    EXPECT_EQ(LinkIn({"[^a][L]", "", "[l]: u 't'", "[l]: v"}), "u") << "the first definition counts";
    EXPECT_EQ(LinkIn({"[^a]", "", "[a]: <u v>"}), "u v");
    EXPECT_EQ(LinkIn({"[^a]", "", "[b]: u"}), "");
}

TEST(Text, T17_NumbersOfFootnotes) {
    EXPECT_EQ(RenderAll({"a[^x] b[^1] c[^X] d[^no]", "", "[^1]: one", "[^x]: *two*"}), "a[1] b[2] c[1] d[^no]\n\n[2]: one\n[1]: two\n");
    EXPECT_EQ(RenderAll({"# a[^n]", "", "**b[^n]**[^*m*]", "[^n]: x", "[^*m*]:y"}), "@ a[1]\n\nb[1][2]\n[1]: x\n[2]:y\n");
    EXPECT_EQ(RenderAll({"| a[^n] |", "|---|", "[^m]: x", "[^n]: y[^m]"}), "@ a[^n] @\n@@@@@\n[2]: x\n[1]: y[2]\n") << "in a table, and a table ends at a footnote";
    EXPECT_EQ(RenderAll({"`[^n]` \\[^n] ![^n] [^n](u) [^n][l] [^ n] [^]", "", "[^n]: x", "", "[l]: u"}).substr(0, 41), "[^n] [^n] ![1] ^n@ ^n@ [^ n] [^]\n\n[1]: x\n");
    EXPECT_EQ(RenderAll({"a[^n]", "", "    [^n]: x"}), "a[^n]\n\n    [^n]: x\n") << "code";
    EXPECT_EQ(RenderAll({"[^n]: x"}), "[^n]: x\n") << "no reference";
    EXPECT_EQ(RenderAll({"a [^b c]", "", "[^b c]: u"}), "a ^b c@\n\n[^b c]: u\n") << "with a space it is a link";
    // Shown as source, nothing is replaced.
    const std::string document = "a[^x]\n\n[^x]: b\n";
    const auto raw = StyleAll({"a[^x]", "", "[^x]: b"}, 0, 1, true, FindReferences(document));
    EXPECT_EQ(Visible("a[^x]", raw[0].styles, true), "a[^x]");
    EXPECT_EQ(Visible("[^x]: b", raw[2].styles, true), "[^x]: b");
}

TEST(Block, T17_TextOfAFootnote) {
    EXPECT_EQ(RenderAll({"[^n]: a", "    *b*", "", "    *c*", "", "    - *d*", "", "        *e*", "", "f[^n]"}), "[1]: a\n    b\n\n    c\n\n    @ d\n\n        e\n\nf[1]\n");
    EXPECT_TRUE(LastIsCode({"[^n]: a", "", "        b"}));
    EXPECT_TRUE(LastIsCode({"[^n]: a", "", "b", "", "    c"})) << "after the footnote";
    EXPECT_EQ(RenderAll({"[^n]: > q", "", "> [^m]: r[^n]"}), "[1]: @ q\n\n@ [^m]: r[1]\n");
    const auto table = StyleAll({"[^n]: | a |", "    |---|", "    | b |"});
    for (const Styled& s : table) EXPECT_TRUE(IsTable(s.state));
    EXPECT_EQ(TableBegin("[^n]: | a |", table[0].state), 6u);
}

TEST(Text, T18_WhereFootnotesLead) {
    EXPECT_EQ(LinkIn({"a [@^n] b", "", "> [^n]: x"}, '@'), "2:2");
    EXPECT_EQ(LinkIn({"b", "cd[^n]", "", "[@^n]: x[^n]"}, '@'), "1:2") << "back to the first reference";
    EXPECT_EQ(LinkIn({"- b[^n]", "", "[^n@]: x"}, '@'), "0:3");
    EXPECT_EQ(LinkIn({"| a[^n] |", "|---|", "", "[@^n]: x"}, '@'), "0:3");
    EXPECT_EQ(LinkIn({"[a[@^n]](u)", "", "[^n]: x"}, '@'), "2:0") << "in a link";
    EXPECT_EQ(LinkIn({"[@^n]: x"}, '@'), "") << "no reference";
    EXPECT_EQ(LinkIn({"a [@^n]"}, '@'), "") << "no definition";
}

TEST(Block, D01_FindingDiagrams) {
    const auto find = [](const std::vector<std::string>& lines, int line) {
        const auto styled = StyleAll(lines);
        const Source source{static_cast<int>(lines.size()), [&](int l) { return lines[static_cast<size_t>(l)] + "\n"; },
                            [&](int l) { return styled[static_cast<size_t>(l)].state; }};
        const CodeBlock b = FindCodeBlock(source, line);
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

namespace {

// "first-last" of the lines, and the column, address and text of each image. '_' is space before it and '/' a line break.
std::string Images(const std::vector<std::string>& lines, int line = 0) {
    std::string document;
    for (const std::string& l : lines) document += l + "\r\n";
    const References references = FindReferences(document);
    const auto styled = StyleAll(lines);
    const Source source{static_cast<int>(lines.size()), [&](int l) { return lines[static_cast<size_t>(l)] + "\r\n"; },
                        [&](int l) { return styled[static_cast<size_t>(l)].state; }};
    const ImageLines found = FindImages(source, line, references);
    if (found.first < 0) return "";
    std::string out = std::to_string(found.first) + "-" + std::to_string(found.last);
    for (const Image& i : found.images)
        out += std::string(i.newRow ? "/" : i.space ? "_" : " ") + std::to_string(i.line) + ":" + std::to_string(i.column) + "=" + i.address + "(" + i.text + ")";
    return out;
}

// The lines of the formulas with this line, where their text starts, and the formulas
std::string Formulas(const std::vector<std::string>& lines, int line) {
    const auto styled = StyleAll(lines);
    const Source source{static_cast<int>(lines.size()), [&](int l) { return lines[static_cast<size_t>(l)] + "\r\n"; },
                        [&](int l) { return styled[static_cast<size_t>(l)].state; }};
    const MathLines math = FindMath(source, line, {});
    std::string out = std::to_string(math.first) + "-" + std::to_string(math.last);
    for (const int column : math.columns) out += "_" + std::to_string(column);
    for (size_t i = 0; i < math.formulas.size(); ++i) out += (i ? "|" : ":") + math.formulas[i];
    return math.first < 0 ? "" : out;
}

}  // namespace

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

TEST(Text, T16_TextOfHeadings) {
    const auto texts = [](std::vector<std::string> lines) {
        const References references;
        std::string out;
        const Source source{static_cast<int>(lines.size()), [&](int l) { return lines[static_cast<size_t>(l)] + "\r\n"; }, [](int) { return 0; }};
        for (const HeadingText& h : FindHeadings(source, references)) out += std::to_string(h.line) + ":" + h.text + "|";
        return out;
    };
    EXPECT_EQ(texts({"# a **b** `c<d>` ##", "x", "## [e](u) f"}), "0:a b c<d>|2:e f|");
    EXPECT_EQ(texts({"# a", "# b", "```", "# c", "```", "> # d", "- ## e"}), "0:a|1:b|5:d|6:e|");
    EXPECT_EQ(texts({"a", "b", "===", "c", "---", "#"}), "0:a b|3:c|5:|") << "underlined headings";
    EXPECT_EQ(texts({"# <a name=\"x\"></a>a &amp; b"}), "0:a & b|") << "tags and character references";
}

TEST(Text, T11_CharacterReferences) {
    EXPECT_EQ(Render("&copy; &amp; &lt;b&gt; &#35;&#x1F600;&#X22; &nbsp;|"), "\xC2\xA9 & <b> #\xF0\x9F\x98\x80\" \xC2\xA0|");
    EXPECT_EQ(Render("&#0;&#xD800;&#x110000;"), "\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD");
    EXPECT_EQ(Render("&amp;&amp;&#9;x"), "&& x") << "the same one twice";
    EXPECT_EQ(Render("*&#42;a* &#42;b*"), "*a *b*") << "not a mark";
    EXPECT_EQ(Render("# &amp; b"), "@ & b");
    EXPECT_EQ(Render("[a&lt;](&amp;)"), "a<@");
    for (const char* line : {"&nbsp", "&x;", "&;", "&#;", "&#x;", "&#87654321;", "&#abcdef0;", "&COPYY;", "\\&amp;", "`&amp;`", "<a b=\"&amp;\">",
                             "<https://a.b?c&amp;d>", "https://a.b?c&copy;d", "&#1;", "&#x85;", "&NotEqualTilde;"})
        EXPECT_NE(Render(line).find('&'), std::string::npos) << line;
    EXPECT_EQ(Render("&amp;", 0, 5, true), "&amp;") << "source";
    const auto base = [](const std::string& line, size_t at) { return EntityOf(static_cast<unsigned char>(StyleAll({line})[0].styles[at]))->base; };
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

TEST(Text, T12_EmailAddresses) {
    // The part of the line that is a link
    const auto link = [](const std::string& line) {
        const std::string styles = StyleAll({line})[0].styles;
        std::string out;
        for (size_t i = 0; i < line.size(); ++i)
            if (styles[i] == static_cast<char>(Link)) out += line[i];
        return out;
    };
    const std::pair<const char*, const char*> cases[] = {
        {"foo@bar.baz", "foo@bar.baz"}, {"hello@mail+xyz.example isn't valid, but hello+xyz@mail.example is.", "hello+xyz@mail.example"},
        {"a.b-c_d@a.b", "a.b-c_d@a.b"}, {"a.b-c_d@a.b.", "a.b-c_d@a.b"}, {"a.b-c_d@a.b-", ""}, {"a.b-c_d@a.b_", ""},
        {"mailto:foo@bar.baz", "mailto:foo@bar.baz"}, {"mailto:a.b-c_d@a.b.", "mailto:a.b-c_d@a.b"}, {"xmpp:foo@bar.baz/txt@bin.", "xmpp:foo@bar.baz/txt@bin"},
        {"(foo@bar.baz)", "foo@bar.baz"}, {"*foo@bar.baz*", "foo@bar.baz"}, {"_foo@bar.baz_", "foo@bar.baz"}, {"[ foo@bar.baz", "foo@bar.baz"},
        {"@user", ""}, {"root@10.0.0.1", ""}, {"a@b", ""}, {"@b.c", ""}, {"a@.b", ""}, {"a@b@c.d", "b@c.d"}, {"a@b.c@d.e", "b.c@d.e"}, {"@user@host.social", "user@host.social"}, {"`a@b.c`", ""}, {"<x y=\"a@b.c\">", ""}, {"[a@b.c](u)", "a@b.c"},
        {"\xEA\xB0\x80""a@b.c\xEA\xB0\x80", "a@b.c"},
    };
    for (const auto& [line, want] : cases) EXPECT_EQ(link(line), want) << line;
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
    EXPECT_EQ(Render("# $$*a*$$"), "@ $$a$$");
    EXPECT_EQ(RenderAll({"$$*a*$$", "==="}), "$$a$$\n\n");
    EXPECT_EQ(RenderAll({"$$", "*a*", "", "$$"}), "$$\na\n\n$$\n");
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
            EXPECT_EQ(TableBegin(tables[i][l], styled[l].state), begins[i][l]) << tables[i][l];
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

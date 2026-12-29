// SPDX-License-Identifier: GPL-3.0-or-later
// Unit tests for links, addresses and footnotes. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include <gtest/gtest.h>

#include <iterator>
#include <string>
#include <vector>

#include "markdown_tools.h"
#include "markdown/markdown.h"
#include "markdown/paragraph.h"
#include "markdown/references.h"
#include "markdown/table.h"

using namespace markdown;
using namespace markdown_tools;

namespace {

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
    const References references = references::FindReferences(document);
    const auto styled = StyleAll(lines, 0, 0, false, references);
    const Source source{static_cast<int>(lines.size()), [&](int l) { return lines[static_cast<size_t>(l)]; },
                        [&](int l) { return styled[static_cast<size_t>(l)].state; }};
    const paragraph::LinkTarget target = paragraph::LinkAt(source, line, column, references);
    return target.line < 0 ? target.address : std::to_string(target.line) + ":" + std::to_string(target.column);
}

}  // namespace

TEST(Text, T09_ReferenceLinks) {
    const std::string def = "[Foo  *x*]: /url 'title'";
    const std::pair<const char*, const char*> cases[] = {
        {"[a][foo *X*]", "a@"}, {"[foo *x*][]", "foo x@"}, {"[foo *x*] b", "foo x@ b"}, {"![foo *x*]", "@foo x"},
        {"[a][b]", "[a][b]"}, {"[foo *x*][b]", "[foo x][b]"}, {"[a] [foo *x*]", "[a] foo x@"}, {"[foo *x*](u)", "foo x@"},
        {"\\[foo *x*]", "[foo x]"}, {"[a [foo *x*] b](u)", "[a foo x@ b](u)"},
        {"`[foo *x*]`", "[foo *x*]"}, {"# [a][foo *x*]", "@a"}, {"[foo", "[foo"}, {"[foo *x*][ ]", "foo x@[ ]"},
    };
    for (const auto& [line, want] : cases) {
        EXPECT_EQ(RenderAll({line, "", def}), std::string(want) + "\n\n" + def + "\n") << line;
    }
}

TEST(Text, T10_ReferenceDefinitions) {
    const auto labels = [](const std::string& document) {
        const References found = references::FindReferences(document);
        std::string out;
        for (const char* label : {"a", "b", "c d"}) out += found.contains(label) ? label[0] : '-';
        return out;
    };
    EXPECT_EQ(labels("[a]: x\n[B]: <y z> \"t\"\r\n[C\nD]:\n  z\n  't\n t'\n"), "abc");
    EXPECT_EQ(labels("> [a]: x\n\n- [b]: y\n"), "ab-") << "in a quote or list";
    EXPECT_EQ(labels("[a]: x\n'not a title' b\n[b]: y"), "a--") << "a paragraph goes on";
    for (const char* none : {"text\n[a]: x", "```\n[a]: x\n```", "    [a]: x", "[a]:", "[a]: x y", "[a] : x", "\\[a]: x", "[a]: <x", "[a]: x \"t\" y"})
        EXPECT_EQ(labels(none), "---") << none;
    EXPECT_TRUE(references::FindReferences("[^1]: x\n\n[ ]: y").empty());
    EXPECT_EQ(RenderAll({"[a]: x", "===", "", "[a]"}), "[a]: x\n===\n\na@\n") << "nothing to make a heading of";
    const auto styled = StyleAll({"[a]: x", "*b*"});
    EXPECT_EQ(styled[0].styles, std::string(6, static_cast<char>(Dim)));
    EXPECT_EQ(Visible("*b*", styled[1].styles), "b");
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
    EXPECT_EQ(RenderAll({"# a[^n]", "", "**b[^n]**[^*m*]", "[^n]: x", "[^*m*]:y"}), "@a[1]\n\nb[1][2]\n[1]: x\n[2]:y\n");
    EXPECT_EQ(RenderAll({"| a[^n] |", "|---|", "[^m]: x", "[^n]: y[^m]"}), "@ a[^n] @\n@@@@@\n[2]: x\n[1]: y[2]\n") << "in a table, and a table ends at a footnote";
    EXPECT_EQ(RenderAll({"`[^n]` \\[^n] ![^n] [^n](u) [^n][l] [^ n] [^]", "", "[^n]: x", "", "[l]: u"}).substr(0, 41), "[^n] [^n] ![1] ^n@ ^n@ [^ n] [^]\n\n[1]: x\n");
    EXPECT_EQ(RenderAll({"a[^n]", "", "    [^n]: x"}), "a[^n]\n\n    [^n]: x\n") << "code";
    EXPECT_EQ(RenderAll({"[^n]: x"}), "[^n]: x\n") << "no reference";
    EXPECT_EQ(RenderAll({"a [^b c]", "", "[^b c]: u"}), "a ^b c@\n\n[^b c]: u\n") << "with a space it is a link";
    // Only the first text of a footnote counts.
    EXPECT_EQ(RenderAll({"a[^x] b[^y]", "", "[^y]: 1", "", "[^X]: 2", "", "[^x]: 3[^y]", "", "> [^y]: 4"}),
              "a[1] b[2]\n\n[2]: 1\n\n[1]: 2\n\n[^x]: 3[2]\n\n@ [^y]: 4\n");
    EXPECT_EQ(RenderAll({"a[^x]", "", "[^x]: [^x]: 1"}), "a[1]\n\n[1]: [^x]: 1\n") << "in the same line";
    const std::vector<std::string> twice{"[^x]: a[^x]", "[^x]: b"};
    const auto dim = StyleAll(twice, 0, 0, false, references::FindReferences(twice[0] + "\n" + twice[1]));
    EXPECT_EQ(dim[1].styles.substr(0, 5), std::string(5, static_cast<char>(Dim)));
    // Numbers of two and three digits, also with equal digits
    std::vector<std::string> lines{""}, texts;
    std::string shown;
    for (int i = 1; i <= 112; ++i) {
        const std::string label = i == 112 ? "z" : "n" + std::to_string(i), number = std::to_string(i);
        lines[0] += "[^" + label + "]";
        shown += i == 112 ? "[^z]" : "[" + number + "]";  // the label has no room for this number
        texts.push_back("[^" + label + "]: x");
    }
    lines.push_back("");
    lines.insert(lines.end(), texts.begin(), texts.end());
    const std::string all = RenderAll(lines);
    EXPECT_EQ(all.substr(0, all.find('\n')), shown);
    EXPECT_NE(all.find("\n[11]: x\n"), std::string::npos);
    EXPECT_NE(all.find("\n[111]: x\n[^z]: x\n"), std::string::npos);
    // Shown as source, nothing is replaced.
    const std::string document = "a[^x]\n\n[^x]: b\n";
    const auto raw = StyleAll({"a[^x]", "", "[^x]: b"}, 0, 0, true, references::FindReferences(document));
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
    EXPECT_EQ(table::TableBegin("[^n]: | a |", table[0].state), 6u);
}

TEST(Text, T18_WhereFootnotesLead) {
    EXPECT_EQ(LinkIn({"a [@^n] b", "", "> [^n]: x"}, '@'), "2:2");
    EXPECT_EQ(LinkIn({"b", "cd[^n]", "", "[@^n]: x[^n]"}, '@'), "1:2") << "back to the first reference";
    EXPECT_EQ(LinkIn({"- b[^n]", "", "[^n@]: x"}, '@'), "0:3");
    EXPECT_EQ(LinkIn({"| a[^n] |", "|---|", "", "[@^n]: x"}, '@'), "0:3");
    EXPECT_EQ(LinkIn({"[a[@^n]](u)", "", "[^n]: x"}, '@'), "2:0") << "in a link";
    EXPECT_EQ(LinkIn({"[@^n]: x"}, '@'), "") << "no reference";
    EXPECT_EQ(LinkIn({"a[^n]", "", "[^n]: x", "", "[@^n]: y"}, '@'), "") << "not the first text";
    EXPECT_EQ(LinkIn({"a[@^n]", "", "[^n]: x", "", "[^n]: y"}, '@'), "2:0");
    EXPECT_EQ(LinkIn({"a [@^n]"}, '@'), "") << "no definition";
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

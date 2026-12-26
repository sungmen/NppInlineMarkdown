// SPDX-License-Identifier: GPL-3.0-or-later
// Line-level syntax: front matter, code blocks, quotes, callouts, horizontal rules, lists. Not headings or tables.
#include "markdown.h"

#include <algorithm>
#include <cctype>
#include <vector>

#include "markdown_internal.h"
#include "table.h"

namespace markdown {
namespace block {

bool IsDigit(char c) { return c >= '0' && c <= '9'; }

// The five kinds of alert on GitHub. The mark must be alone on the line.
int CalloutKind(std::string_view s) {
    static constexpr std::string_view kinds[] = {"[!note]", "[!tip]", "[!important]", "[!warning]", "[!caution]"};
    std::string name(s.substr(0, s.find_last_not_of(" \t") + 1));
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    for (int i = 0; i < 5; ++i)
        if (kinds[i] == name) return i;
    return -1;
}

// A horizontal rule is three or more of the same -, * or _, ignoring spaces.
bool IsHorizontalRule(std::string_view s) {
    char mark = 0;
    int count = 0;
    for (const char c : s) {
        if (IsSpace(c)) continue;
        if (c != '-' && c != '*' && c != '_') return false;
        if (mark && c != mark) return false;
        mark = c;
        ++count;
    }
    return count >= 3;
}

// Length of a list marker, or 0
Pos Marker(std::string_view s) {
    Pos n = 0;
    if (s[0] == '-' || s[0] == '*' || s[0] == '+') {
        n = 1;
    } else {
        while (n < s.size() && n < 9 && IsDigit(s[n])) ++n;
        if (n == 0 || n == s.size() || (s[n] != '.' && s[n] != ')')) return 0;
        ++n;
    }
    return n == s.size() || IsSpace(s[n]) ? n : 0;
}

int Column(std::string_view s, Pos p) {
    int column = 0;
    for (Pos i = 0; i < p; ++i) column += s[i] == '\t' ? 4 - column % 4 : 1;
    return column;
}

}  // namespace block

int StyleBlock(std::string_view full, int lineNumber, int prevState, bool raw, std::string& styles, std::string_view next,
               const References& references, Body& body, bool canUnderline) {
    styles.assign(full.size(), static_cast<char>(Text));
    Line line(full, raw, styles, references);
    Pos e = full.size();
    while (e > 0 && (full[e - 1] == '\n' || full[e - 1] == '\r')) --e;
    const auto s = full.substr(0, e);
    const int mode = prevState & ModeMask;
    const auto skipSpaces = [&](Pos p) {
        while (p < e && IsSpace(s[p])) ++p;
        return p;
    };
    Pos b = skipSpaces(0);

    if (mode == InFrontMatter) {
        line.Fill(0, e, Dim);
        return s == "---" || s == "..." ? None : InFrontMatter;
    }
    if (lineNumber == 0 && s == "---") {
        line.Fill(0, e, Dim);
        return InFrontMatter;
    }

    int list = prevState >> ListShift & ListMax;
    const int quotesAbove = prevState >> QuoteShift & QuoteMax;
    const auto fenceAt = [&](Pos p) { return p < e && (s[p] == '`' || s[p] == '~') ? line.RunLength(p, e) : 0; };
    if (mode == InFence && !(quotesAbove && (b >= e || s[b] != '>'))) {
        Pos code = 0;
        for (int i = 0; i < quotesAbove && b < e && s[b] == '>'; ++i) {
            line.Mark(b, b + 1, QuoteBar);
            code = b + 1;
            b = skipSpaces(code);
        }
        line.Fill(code, full.size(), Code);
        const Pos length = fenceAt(b);
        const bool tilde = (prevState & TildeFence) != 0;
        if (length > 0 && length >= static_cast<Pos>(prevState >> FenceLenShift & FenceLenMax) && (s[b] == '~') == tilde &&
            block::Column(s, b) < list + 4 + static_cast<int>(code ? code + 1 : 0) && skipSpaces(b + length) == e) {
            line.Mark(code, e, CodeHidden, CodeMark);
            return list << ListShift;
        }
        return prevState & ~IsRule;
    }

    if (b >= e) return list << ListShift;
    const int indent = block::Column(s, b);
    const int listAbove = list;
    const bool inItem = indent >= list;  // as far as the text of the current list item
    const bool paragraph = (prevState & Paragraph) != 0;
    int quotes = 0;
    bool item = false;
    list = std::min(list, indent);
    const auto stateOf = [&](int flags) {
        return flags | std::min<int>(list, ListMax) << ListShift | std::min<int>(quotes, QuoteMax) << QuoteShift;
    };
    // Text of a paragraph. It can continue the paragraph above without repeating the marks of its quote or list.
    const auto textFrom = [&](Pos p) {
        body = {.begin = skipSpaces(p), .end = e, .text = true, .plain = !quotes && !item};
        int count = 0;
        const bool nested = !paragraph && inItem && listAbove > 0;
        if (paragraph && !item && quotes <= quotesAbove) {
            quotes = quotesAbove;
            list = listAbove;
            count = ((prevState >> LineCountShift & LineCountMax) + 1) & LineCountMax;
        }
        return stateOf(Paragraph | count << LineCountShift | (nested ? InListItem : 0));
    };

    if ((prevState & InTable) && table::IsRowAt(s, static_cast<size_t>(listAbove))) {
        StyleTable(line, s, b, e);
        return stateOf(InTable);
    }
    if (indent - list >= 4) {
        if (paragraph) return textFrom(b);
        line.Fill(0, full.size(), Code);
        return stateOf(None);
    }

    // Quotes and list items can be nested and can contain other blocks.
    while (b < e) {
        if (s[b] == '>') {
            line.Mark(b, b + 1, QuoteBar);
            ++quotes;
            const Pos after = skipSpaces(b + 1);
            const bool indented = after < e && block::Column(s, after) - block::Column(s, b) >= 6;
            const Pos code = b + 1;
            b = after;
            if (!indented) continue;
            if (paragraph && !item && quotes <= quotesAbove) return textFrom(b);
            line.Fill(code, full.size(), Code);
            return stateOf(None);
        }
        const auto rest = s.substr(b);
        const Pos marker = block::IsHorizontalRule(rest) ? 0 : block::Marker(rest);
        if (!marker) break;
        // Only a bullet or the number 1 with text can start a list in the middle of a paragraph.
        const bool bullet = !block::IsDigit(s[b]);
        const Pos text = skipSpaces(b + marker);
        if (paragraph && inItem && !item && quotes == quotesAbove && (text == e || (!bullet && rest.substr(0, marker - 1) != "1"))) break;
        const int column = block::Column(s, b), spaces = block::Column(s, text) - column - static_cast<int>(marker);
        list = quotes ? list : column + static_cast<int>(marker) + (text < e && spaces <= 4 ? spaces : 1);
        item = true;
        const bool box = text + 3 < e && s[text] == '[' && s[text + 2] == ']' && IsSpace(s[text + 3]) &&
                         (s[text + 1] == ' ' || s[text + 1] == 'x' || s[text + 1] == 'X');
        if (bullet && box) line.Mark(b, text, Hidden);
        else if (bullet) line.Mark(b, b + 1, Bullet1 + (quotes ? 0 : column / 2 % 4));
        else line.Fill(b, b + marker, Ordered);
        b = text;
        if (box) {
            line.Mark(text, text + 3, s[text + 1] == ' ' ? Unchecked : Checked);
            return textFrom(text + 3);
        }
        if (text < e && spaces > 4) {
            line.Fill(b, e, Code);
            return stateOf(None);
        }
    }
    if (b >= e) return stateOf(None);
    const bool plain = !quotes && !item;
    const auto rest = s.substr(b);

    if (paragraph && !item && inItem && quotes == quotesAbove && SetextLevel(rest)) {
        if (!canUnderline) return textFrom(b);
        line.Mark(b, e, Hidden);
        body.underline = SetextLevel(rest);
        return stateOf(None);
    }
    if (quotes && !item && !(paragraph && quotes <= quotesAbove)) {
        if (const int kind = block::CalloutKind(rest); kind >= 0) {
            const Pos close = s.find(']', b);
            line.Mark(b, b + 2, CalloutIcon1 + kind);
            line.Fill(b + 2, close, Callout1 + kind);
            line.Mark(close, close + 1, Hidden);
            return stateOf(None);
        }
    }
    const Pos fence = fenceAt(b);
    if (fence >= 3 && (s[b] == '~' || s.find('`', b + fence) == npos)) {
        line.Fill(plain ? 0 : b, full.size(), Code);
        line.Mark(b, b + fence, CodeHidden, CodeMark);
        line.Fill(b + fence, e, CodeLang);
        const int length = static_cast<int>(std::min<Pos>(fence, FenceLenMax));
        return stateOf(InFence | (s[b] == '~' ? TildeFence : 0) | (length << FenceLenShift));
    }
    if (const int level = StyleHeading(line, full, b, e)) {
        // A heading inside a quote or list, or without content, is not enlarged.
        if (!plain) return stateOf(0);
        const Pos content = skipSpaces(b + static_cast<Pos>(level));
        const bool empty = content >= e || (s[content] == '#' && skipSpaces(content + line.RunLength(content, e)) == e);
        return stateOf(level << HeadingShift | (empty ? SmallHeading : 0) | (inItem && listAbove > 0 ? InListItem : 0));
    }
    if (block::IsHorizontalRule(rest)) {
        // No line is drawn for a horizontal rule inside a quote or list, so keep the source.
        if (plain) line.Mark(b, e, Hidden);
        else line.Fill(b, e, Dim);
        return stateOf(plain ? IsRule : 0);
    }
    if (plain && !next.empty() && table::IsRowAt(next, static_cast<size_t>(list))) {
        std::vector<table::Align> aligns;
        if (table::IsRow(s) && table::ParseDelimiter(next, aligns) && table::Split(s).size() == aligns.size()) {
            StyleTable(line, s, b, e);
            return stateOf(InTable);
        }
    }
    return textFrom(b);
}

}  // namespace markdown

// SPDX-License-Identifier: GPL-3.0-or-later
// Line-level syntax: front matter, code blocks, quotes, callouts, horizontal rules, lists. Not headings or tables.
#include "markdown.h"

#include <algorithm>
#include <cctype>
#include <vector>

#include "html.h"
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

// Position after the marks of the quotes in a line, or npos if the line is not inside all of them.
// list: column where the text of the list item around the quotes starts
Pos InsideQuotes(std::string_view s, int list, int quotes) {
    Pos p = 0;
    for (int i = 0; i < quotes; ++i) {
        const Pos from = p;
        while (p < s.size() && IsSpace(s[p])) ++p;
        const int column = Column(s, p) - (i ? Column(s, from) : list);
        if (p == s.size() || s[p] != '>' || column < 0 || column > 3) return npos;
        ++p;
        if (p < s.size() && IsSpace(s[p])) ++p;
    }
    return p;
}

// Whether a table goes on with this line. column: where the text of a list item inside the quotes starts
bool IsTableRow(std::string_view s, int list, int quotes, int column) {
    if (!quotes) return table::IsRowAt(s, static_cast<size_t>(list));
    const Pos p = InsideQuotes(s, list, quotes);
    return p != npos && table::IsRowAt(s.substr(p), static_cast<size_t>(column));
}

// Whether a quote that is one level deep goes on with text in this line, so that its first line can be the mark of a callout.
// An underline would make a heading of that mark, and a delimiter row a table header.
bool QuoteGoesOn(std::string_view s) {
    const Pos p = InsideQuotes(s, 0, 1);
    if (p == npos) return table::IsRow(s);
    std::vector<table::Align> columns;
    return !SetextLevel(s.substr(p)) && !(table::ParseDelimiter(s.substr(p), columns) && columns.size() == 1);
}

}  // namespace block

size_t TableBegin(std::string_view s, int state) {
    int quotes = state >> QuoteShift & QuoteMax;
    Pos p = 0;
    for (;;) {
        while (p < s.size() && IsSpace(s[p])) ++p;
        if (p < s.size() && s[p] == '>' && quotes-- > 0) {
            ++p;
            continue;
        }
        Pos marker = p < s.size() && (state & TableHeader) && !block::IsHorizontalRule(s.substr(p)) ? block::Marker(s.substr(p)) : 0;
        if (!marker && (state & TableHeader)) marker = table::FootnoteMark(s.substr(p));
        if (!marker) return p;
        p += marker;
    }
}

namespace {

// The outermost quote of a line
struct Quote {
    Pos bar = npos;     // its mark, if the line has one
    int callout = -1;   // kind of the callout that starts in this line
};

int StyleInQuote(std::string_view full, int lineNumber, int prevState, Reveal reveal, std::string& styles, std::string_view next,
                 const References& references, Body& body, bool canUnderline, Links* links, Quote& quote) {
    styles.assign(full.size(), static_cast<char>(Text));
    Line line(full, reveal, styles, references, links);
    Pos e = full.size();
    while (e > 0 && (full[e - 1] == '\n' || full[e - 1] == '\r')) --e;
    const auto s = full.substr(0, e);
    const int mode = prevState & ModeMask;
    const auto quoteMark = [&](Pos p) {
        if (quote.bar == npos) quote.bar = p;
        line.Mark(p, p + 1, QuoteBar, line.Shows(p, p + 1));
    };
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
    // The block also ends with the quote or list item it is in.
    const bool leftItem = !quotesAbove && b < e && block::Column(s, b) < list;
    if (mode == InFence && !leftItem && !(quotesAbove && (b >= e || s[b] != '>'))) {
        Pos code = 0;
        for (int i = 0; i < quotesAbove && b < e && s[b] == '>'; ++i) {
            quoteMark(b);
            code = b + 1;
            b = skipSpaces(code);
        }
        line.Fill(code, full.size(), Code);
        const Pos length = fenceAt(b);
        const bool tilde = (prevState & TildeFence) != 0;
        if (length > 0 && length >= static_cast<Pos>(prevState >> FenceLenShift & FenceLenMax) && (s[b] == '~') == tilde &&
            block::Column(s, b) < list + 4 + static_cast<int>(code ? code + 1 : 0) && skipSpaces(b + length) == e) {
            line.Mark(code, e, CodeHidden, line.ShowsFence(), CodeMark);
            return list << ListShift;
        }
        return prevState & ~IsRule;
    }

    if (mode == InHtml) {
        // The block also ends with the quote or list item it is in.
        const Pos inside = block::InsideQuotes(s, list, quotesAbove);
        const Pos from = inside == npos ? e : skipSpaces(inside);
        const int above = prevState >> HtmlShift & HtmlMask, kind = above & HtmlKindMask;
        const bool blank = from >= e, untilBlank = kind == html::Element || kind == html::Tag;
        if (inside != npos && !(blank && untilBlank) && (blank || (quotesAbove ? !(prevState & HtmlInQuotedItem) || table::Indent(s.substr(inside)) >= 2 : block::Column(s, b) >= list))) {
            for (Pos p = 0; p < inside; ++p)
                if (s[p] == '>') quoteMark(p);
            const int html = StyleHtml(line, s, from, e, above);
            return (html ? InHtml | html << HtmlShift | (prevState & HtmlInQuotedItem) : 0) | list << ListShift | quotesAbove << QuoteShift;
        }
    }

    if (b >= e) return list << ListShift;
    const int indent = block::Column(s, b);
    const int listAbove = list;
    const bool inItem = indent >= list;  // as far as the text of the current list item
    const bool paragraph = (prevState & Paragraph) != 0;
    int quotes = 0;
    bool item = false;
    list = std::min(list, indent);
    if (list < 2) list = 0;  // the text of a list item never starts before column 2
    const auto stateOf = [&](int flags) {
        return flags | std::min<int>(list, ListMax) << ListShift | std::min<int>(quotes, QuoteMax) << QuoteShift;
    };
    // Text of a paragraph. It can continue the paragraph above without repeating the marks of its quote or list.
    const auto textFrom = [&](Pos p) {
        body = {.begin = skipSpaces(p), .end = e, .text = true, .plain = !quotes && !item};
        int count = 0;
        bool nested = !paragraph && inItem && listAbove > 0;
        if (quotes) nested = item || (paragraph && (prevState & InListItem));
        if (paragraph && !item && quotes <= quotesAbove) {
            quotes = quotesAbove;
            list = listAbove;
            count = ((prevState >> LineCountShift & LineCountMax) + 1) & LineCountMax;
        }
        return stateOf(Paragraph | count << LineCountShift | (nested ? InListItem : 0));
    };

    if (const int column = prevState >> TableColumnShift & TableColumnMax;
        IsTable(prevState) && block::IsTableRow(s, listAbove, quotesAbove, column)) {
        const Pos from = TableBegin(s, quotesAbove << QuoteShift);
        for (Pos p = 0; p < from; ++p)
            if (s[p] == '>') quoteMark(p);
        StyleTable(line, s, from, e);
        quotes = quotesAbove;
        list = listAbove;
        return stateOf(InTable | column << TableColumnShift);
    }
    if (indent - list >= 4) {
        if (paragraph) return textFrom(b);
        line.Fill(0, full.size(), Code);
        return stateOf(None);
    }

    // Quotes and list items can be nested and can contain other blocks.
    Pos inside = 0;         // position after the last quote mark
    int columnInQuote = 0;  // where the text of the list item after it starts
    // Whether the line is not indented as far as the text of the list item that the paragraph above is in
    const auto outside = [&] { return quotes ? (prevState & InListItem) && table::Indent(s.substr(inside)) < 2 : !inItem; };
    while (b < e) {
        if (s[b] == '>') {
            quoteMark(b);
            ++quotes;
            inside = b + 1 < e && IsSpace(s[b + 1]) ? b + 2 : b + 1;
            columnInQuote = 0;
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
        if (const Pos mark = table::FootnoteMark(rest)) {
            // Its text is like that of a list item, 4 columns further in.
            const auto label = rest.substr(2, mark - 4);
            const auto note = references.footnotes.find(NormalizeLabel(label));
            const std::string number = std::to_string(note == references.footnotes.end() ? 0 : note->second.number);
            const bool raw = line.Shows(b, b + mark);
            line.Fill(b, b + mark, Dim);
            if (number != "0") {
                const int style = raw || label == number ? 0 : EntityStyle(Link, "[" + number + "]");
                line.Fill(b + (raw ? 2 : 0), b + mark - (raw ? 2 : 1), Link);
                if (style) {
                    line.Fill(b, b + 1, style);
                    line.Fill(b + 1, b + mark - 1, Hidden);
                } else if (!raw && label == number) {
                    line.Fill(b + 1, b + 2, Hidden);
                }
            }
            if (links) links->push_back({b, b + mark, std::string(label), LinkSpan::FootnoteDefinition});
            if (quotes) columnInQuote = 4;
            else list += 4;
            item = true;
            b = skipSpaces(b + mark);
            continue;
        }
        const Pos marker = block::IsHorizontalRule(rest) ? 0 : block::Marker(rest);
        if (!marker) break;
        // Only a bullet or the number 1 with text can start a list in the middle of a paragraph.
        const bool bullet = !block::IsDigit(s[b]);
        const Pos text = skipSpaces(b + marker);
        if (paragraph && !item && quotes == quotesAbove && !outside() && (text == e || (!bullet && rest.substr(0, marker - 1) != "1"))) break;
        const int column = block::Column(s, b), spaces = block::Column(s, text) - column - static_cast<int>(marker);
        list = quotes ? list : column + static_cast<int>(marker) + (text < e && spaces <= 4 ? spaces : 1);
        item = true;
        if (quotes) columnInQuote = block::Column(s.substr(inside), text - inside);
        const bool box = text + 3 < e && s[text] == '[' && s[text + 2] == ']' && IsSpace(s[text + 3]) &&
                         (s[text + 1] == ' ' || s[text + 1] == 'x' || s[text + 1] == 'X');
        const bool shown = line.Shows(b, box ? text + 3 : b + marker);
        if (bullet && box) line.Mark(b, text, Hidden, shown);
        else if (bullet) line.Mark(b, b + 1, Bullet1 + (quotes ? 0 : column / 2 % 4), shown);
        else line.Fill(b, b + marker, Ordered);
        b = text;
        if (box) {
            line.Mark(text, text + 3, s[text + 1] == ' ' ? Unchecked : Checked, shown);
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

    if (paragraph && !item && quotes == quotesAbove && !outside() && SetextLevel(rest)) {
        if (!canUnderline) return textFrom(b);
        line.Mark(b, e, Hidden, line.ShowsAny());
        body.underline = SetextLevel(rest);
        return stateOf(None);
    }
    // Like GitHub, only at the start of a quote that is not inside another block.
    if (const int outer = OutermostQuote(prevState); quotes == 1 && !item && !list && (outer == NoQuote || outer == EmptyQuote)) {
        if (const int kind = block::CalloutKind(rest); kind >= 0 && block::QuoteGoesOn(next)) {
            quote.callout = kind;
            const Pos close = s.find(']', b);
            const bool shown = line.Shows(b, close + 1);
            line.Mark(b, b + 2, CalloutIcon1 + kind, shown);
            line.Fill(b + 2, close, Callout1 + kind);
            line.Mark(close, close + 1, Hidden, shown);
            return stateOf(Paragraph);  // the text below it is the same paragraph to GitHub
        }
    }
    const Pos fence = fenceAt(b);
    if (fence >= 3 && (s[b] == '~' || s.find('`', b + fence) == npos)) {
        line.Fill(plain ? 0 : b, full.size(), Code);
        line.Mark(b, b + fence, CodeHidden, line.ShowsFence(), CodeMark);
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
    // A paragraph can go on with a tag alone on its line.
    if (const int kind = html::BlockStart(rest); kind && !(kind == html::Tag && paragraph && !item && quotes <= quotesAbove)) {
        const int html = StyleHtml(line, s, b, e, 0);
        return stateOf(html ? InHtml | html << HtmlShift | (columnInQuote ? HtmlInQuotedItem : 0) : 0);
    }
    if (block::IsHorizontalRule(rest)) {
        // No line is drawn for a horizontal rule inside a quote or list, so keep the source.
        if (plain) line.Mark(b, e, Hidden, line.ShowsAny());
        else line.Fill(b, e, Dim);
        return stateOf(plain ? IsRule : 0);
    }
    // Text of a quote or list item without its mark or indentation cannot start a table.
    const bool lazy = paragraph && !item && (quotes < quotesAbove || (quotes == quotesAbove && outside()));
    if (!next.empty() && !lazy && quotes <= QuoteMax && columnInQuote <= TableColumnMax && block::IsTableRow(next, list, quotes, columnInQuote)) {
        std::vector<table::Align> aligns;
        const Pos below = quotes ? block::InsideQuotes(next, list, quotes) : 0;
        if (table::IsRow(rest) && table::ParseDelimiter(next.substr(below), aligns) && table::Split(rest).size() == aligns.size()) {
            StyleTable(line, s, b, e);
            return stateOf(InTable | TableHeader | columnInQuote << TableColumnShift);
        }
    }
    return textFrom(b);
}

}  // namespace

int StyleBlock(std::string_view full, int lineNumber, int prevState, Reveal reveal, std::string& styles, std::string_view next,
               const References& references, Body& body, bool canUnderline, Links* links) {
    Quote quote;
    const int state = StyleInQuote(full, lineNumber, prevState, reveal, styles, next, references, body, canUnderline, links, quote);
    // Text without a mark can go on with the paragraph in the quote.
    const bool lazy = quote.bar == npos && body.text && (state >> QuoteShift & QuoteMax) && (state >> LineCountShift & LineCountMax);
    const int list = std::min(state >> ListShift & ListMax, prevState >> ListShift & ListMax);
    const bool outermost = quote.bar != npos && full.find_first_not_of(" \t") == quote.bar && (!list || block::Column(full, quote.bar) < list);
    int kind = NoQuote;
    if (outermost || lazy) {
        kind = OutermostQuote(prevState);
        if (quote.callout >= 0) kind = CalloutQuote1 + quote.callout;
        else if ((kind == NoQuote || kind == EmptyQuote) && !lazy) kind = full.find_first_not_of(" \t\r\n", quote.bar + 1) == npos ? EmptyQuote : PlainQuote;
    }
    const bool shown = outermost && Line(full, reveal, styles, references).Shows(quote.bar, quote.bar + 1);
    if (outermost && !shown && kind >= CalloutQuote1 && kind < EmptyQuote) styles[quote.bar] = static_cast<char>(CalloutBar1 + kind - CalloutQuote1);
    return static_cast<int>((static_cast<unsigned>(state) & ~(7u << OutermostShift)) | static_cast<unsigned>(kind) << OutermostShift);
}

}  // namespace markdown

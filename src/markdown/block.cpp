// SPDX-License-Identifier: GPL-3.0-or-later
#include "markdown/block.h"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "common/ascii.h"
#include "markdown/entity.h"
#include "markdown/heading.h"
#include "markdown/html.h"
#include "markdown/link.h"
#include "markdown/marks.h"
#include "markdown/table.h"
#include "markdown/text.h"

namespace markdown::block {

using common::ascii::IsBlank;

namespace {

// The five kinds of alert on GitHub. The mark must be alone on the line.
int CalloutKind(std::string_view s) {
    static constexpr std::string_view kinds[] = {"[!note]", "[!tip]", "[!important]", "[!warning]", "[!caution]"};
    const std::string name = common::ascii::Lower(s.substr(0, s.find_last_not_of(" \t") + 1));
    for (int i = 0; i < 5; ++i)
        if (kinds[i] == name) return i;
    return -1;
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
        while (p < s.size() && IsBlank(s[p])) ++p;
        const int column = Column(s, p) - (i ? Column(s, from) : list);
        if (p == s.size() || s[p] != '>' || column < 0 || column > 3) return npos;
        ++p;
        if (p < s.size() && IsBlank(s[p])) ++p;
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
    return !heading::SetextLevel(s.substr(p)) && !(table::ParseDelimiter(s.substr(p), columns) && columns.size() == 1);
}

// The outermost quote of a line
struct Quote {
    Pos bar = npos;     // its mark, if the line has one
    int callout = -1;   // kind of the callout that starts in this line
};

// Styles one line. Each part that a line can have is a function that returns the state after the line if it has styled the rest of it.
class Styler {
public:
    Styler(std::string_view full, int number, int prev, Reveal reveal, std::string& styles, std::string_view next, const References& references,
           Body& body, bool canUnderline, link::Links* links)
        : full_(full), next_(next), number_(number), prev_(prev), canUnderline_(canUnderline), references_(references), body_(body), links_(links),
          line_(full, reveal, styles, references, links) {
        styles.assign(full.size(), static_cast<char>(Text));
        e_ = full.size();
        while (e_ > 0 && (full[e_ - 1] == '\n' || full[e_ - 1] == '\r')) --e_;
        s_ = full.substr(0, e_);
        b_ = SkipSpaces(0);
        list_ = listAbove_ = prev >> ListShift & ListMax;
        quotesAbove_ = prev >> QuoteShift & QuoteMax;
        paragraph_ = (prev & Paragraph) != 0;
    }

    int Style() {
        // Blocks that go on whatever the line is
        if (const Result state = FrontMatter()) return *state;
        if (const Result state = InsideFence()) return *state;
        if (const Result state = InsideHtml()) return *state;
        if (b_ >= e_) return list_ << ListShift;

        indent_ = Column(s_, b_);
        inItem_ = indent_ >= list_;
        list_ = std::min(list_, indent_);
        if (list_ < 2) list_ = 0;  // the text of a list item never starts before column 2
        if (const Result state = TableRow()) return *state;
        if (const Result state = IndentedCode()) return *state;
        if (const Result state = Containers()) return *state;
        if (b_ >= e_) return StateOf(None);

        // What starts here, inside the quotes and list items of the line
        if (const Result state = Underline()) return *state;
        if (const Result state = Callout()) return *state;
        if (const Result state = FenceStart()) return *state;
        if (const Result state = Heading()) return *state;
        if (const Result state = HtmlStart()) return *state;
        if (const Result state = HorizontalRule()) return *state;
        if (const Result state = TableStart()) return *state;
        return TextFrom(b_);
    }

    const Quote& OuterQuote() const { return quote_; }

private:
    using Result = std::optional<int>;  // the state after the line, or nothing to go on with the next part

    Pos SkipSpaces(Pos p) const {
        while (p < e_ && IsBlank(s_[p])) ++p;
        return p;
    }
    void QuoteMark(Pos p) {
        if (quote_.bar == npos) quote_.bar = p;
        line_.Mark(p, p + 1, QuoteBar, line_.Shows(p, p + 1));
    }
    // Styles the marks of the quotes before this position.
    void QuoteMarksBefore(Pos end) {
        for (Pos p = 0; p < end; ++p)
            if (s_[p] == '>') QuoteMark(p);
    }
    // Length of the run of '`' or '~' at p, or 0
    Pos FenceAt(Pos p) const { return p < e_ && (s_[p] == '`' || s_[p] == '~') ? line_.RunLength(p, e_) : 0; }
    // The state after this line: flags, and the quotes and the list item that it is in
    int StateOf(int flags) const {
        return flags | std::min<int>(list_, ListMax) << ListShift | std::min<int>(quotes_, QuoteMax) << QuoteShift;
    }
    // Whether the line can be text of the paragraph above, because it starts no other quote or list item
    bool GoesOn() const { return paragraph_ && !item_ && quotes_ <= quotesAbove_; }
    // Whether the line is not indented as far as the text of the list item that the paragraph above is in
    bool IsOutside() const { return quotes_ ? (prev_ & InListItem) && marks::Indent(s_.substr(inside_)) < 2 : !inItem_; }

    // Text of a paragraph. It can continue the paragraph above without repeating the marks of its quote or list.
    int TextFrom(Pos p) {
        body_ = {.begin = SkipSpaces(p), .end = e_, .text = true, .plain = !quotes_ && !item_};
        int count = 0;
        bool nested = !paragraph_ && inItem_ && listAbove_ > 0;
        if (quotes_) nested = item_ || (paragraph_ && (prev_ & InListItem));
        if (GoesOn()) {
            quotes_ = quotesAbove_;
            list_ = listAbove_;
            count = (LineInParagraph(prev_) + 1) & LineCountMax;
        }
        return StateOf(Paragraph | count << LineCountShift | (nested ? InListItem : 0));
    }

    Result FrontMatter() {
        const bool inside = (prev_ & ModeMask) == InFrontMatter;
        if (!inside && !(number_ == 0 && s_ == "---")) return {};
        line_.Fill(0, e_, Dim);
        return inside && (s_ == "---" || s_ == "...") ? None : InFrontMatter;
    }

    // A line of the code block above. The block also ends with the quote or list item it is in.
    Result InsideFence() {
        const bool leftItem = !quotesAbove_ && b_ < e_ && Column(s_, b_) < list_;
        if (!InCode(prev_) || leftItem || (quotesAbove_ && (b_ >= e_ || s_[b_] != '>'))) return {};
        Pos code = 0;
        for (int i = 0; i < quotesAbove_ && b_ < e_ && s_[b_] == '>'; ++i) {
            QuoteMark(b_);
            code = b_ + 1;
            b_ = SkipSpaces(code);
        }
        line_.Fill(code, full_.size(), Code);
        const Pos length = FenceAt(b_);
        const bool tilde = (prev_ & TildeFence) != 0;
        if (length > 0 && length >= static_cast<Pos>(prev_ >> FenceLenShift & FenceLenMax) && (s_[b_] == '~') == tilde &&
            Column(s_, b_) < list_ + 4 + static_cast<int>(code ? code + 1 : 0) && SkipSpaces(b_ + length) == e_) {
            line_.Mark(code, e_, CodeHidden, line_.ShowsFence(), CodeMark);
            return list_ << ListShift;
        }
        return prev_ & ~IsRule;
    }

    // A line of the HTML block above. The block also ends with the quote or list item it is in.
    Result InsideHtml() {
        if ((prev_ & ModeMask) != InHtml) return {};
        const Pos inside = InsideQuotes(s_, list_, quotesAbove_);
        if (inside == npos) return {};
        const Pos from = SkipSpaces(inside);
        const int above = prev_ >> HtmlShift & HtmlMask, kind = above & html::HtmlKindMask;
        const bool untilBlank = kind == html::Element || kind == html::Tag;
        if (from >= e_ ? untilBlank
                       : quotesAbove_ ? (prev_ & HtmlInQuotedItem) && marks::Indent(s_.substr(inside)) < 2 : Column(s_, b_) < list_)
            return {};
        QuoteMarksBefore(inside);
        const int html = html::StyleHtml(line_, s_, from, e_, above);
        return (html ? InHtml | html << HtmlShift | (prev_ & HtmlInQuotedItem) : 0) | list_ << ListShift | quotesAbove_ << QuoteShift;
    }

    // A line of the table above
    Result TableRow() {
        const int column = prev_ >> TableColumnShift & TableColumnMax;
        if (!IsTable(prev_) || !IsTableRow(s_, listAbove_, quotesAbove_, column)) return {};
        const Pos from = table::TableBegin(s_, quotesAbove_ << QuoteShift);
        QuoteMarksBefore(from);
        table::StyleTable(line_, s_, from, e_);
        quotes_ = quotesAbove_;
        list_ = listAbove_;
        return StateOf(InTable | column << TableColumnShift);
    }

    Result IndentedCode() {
        if (indent_ - list_ < 4) return {};
        if (paragraph_) return TextFrom(b_);
        line_.Fill(0, full_.size(), Code);
        return StateOf(None);
    }

    // The marks of quotes, footnotes and list items. They can be nested and can contain other blocks.
    Result Containers() {
        while (b_ < e_) {
            if (s_[b_] == '>') {
                if (const Result state = StartQuote()) return state;
            } else if (const Pos note = marks::Footnote(s_.substr(b_))) {
                StartFootnote(note);
            } else {
                const Pos marker = marks::IsHorizontalRule(s_.substr(b_)) ? 0 : marks::ListItem(s_.substr(b_));
                if (!marker || !CanStartList(marker)) break;
                if (const Result state = StartListItem(marker)) return state;
            }
        }
        return {};
    }

    Result StartQuote() {
        QuoteMark(b_);
        ++quotes_;
        inside_ = b_ + 1 < e_ && IsBlank(s_[b_ + 1]) ? b_ + 2 : b_ + 1;
        columnInQuote_ = 0;
        const Pos code = b_ + 1, after = SkipSpaces(code);
        const bool indented = after < e_ && Column(s_, after) - Column(s_, b_) >= 6;
        b_ = after;
        if (!indented) return {};
        if (GoesOn()) return TextFrom(b_);
        line_.Fill(code, full_.size(), Code);
        return StateOf(None);
    }

    // The text of a footnote is like that of a list item, 4 columns further in.
    void StartFootnote(Pos mark) {
        const auto label = s_.substr(b_ + 2, mark - 4);
        const auto note = references_.footnotes.find(link::NormalizeLabel(label));
        const std::string number = std::to_string(note == references_.footnotes.end() ? 0 : note->second.number);
        const bool raw = line_.Shows(b_, b_ + mark);
        line_.Fill(b_, b_ + mark, Dim);
        if (number != "0") {
            const int style = raw || label == number ? 0 : entity::EntityStyle(Link, "[" + number + "]");
            line_.Fill(b_ + (raw ? 2 : 0), b_ + mark - (raw ? 2 : 1), Link);
            if (style) {
                line_.Fill(b_, b_ + 1, style);
                line_.Fill(b_ + 1, b_ + mark - 1, Hidden);
            } else if (!raw && label == number) {
                line_.Fill(b_ + 1, b_ + 2, Hidden);
            }
        }
        if (links_) links_->push_back({b_, b_ + mark, std::string(label), link::LinkSpan::FootnoteDefinition});
        if (quotes_) columnInQuote_ = 4;
        else list_ += 4;
        item_ = true;
        b_ = SkipSpaces(b_ + mark);
    }

    // Only a bullet or the number 1 with text can start a list in the middle of a paragraph.
    bool CanStartList(Pos marker) const {
        if (!paragraph_ || item_ || quotes_ != quotesAbove_ || IsOutside()) return true;
        const bool bullet = !common::ascii::IsDigit(s_[b_]);
        return SkipSpaces(b_ + marker) < e_ && (bullet || s_.substr(b_, marker - 1) == "1");
    }

    Result StartListItem(Pos marker) {
        const bool bullet = !common::ascii::IsDigit(s_[b_]);
        const Pos text = SkipSpaces(b_ + marker);
        const int column = Column(s_, b_), spaces = Column(s_, text) - column - static_cast<int>(marker);
        if (!quotes_) list_ = column + static_cast<int>(marker) + (text < e_ && spaces <= 4 ? spaces : 1);
        item_ = true;
        if (quotes_) columnInQuote_ = Column(s_.substr(inside_), text - inside_);
        const bool box = text + 3 < e_ && s_[text] == '[' && s_[text + 2] == ']' && IsBlank(s_[text + 3]) &&
                         (s_[text + 1] == ' ' || s_[text + 1] == 'x' || s_[text + 1] == 'X');
        const bool shown = line_.Shows(b_, box ? text + 3 : b_ + marker);
        if (bullet && box) line_.Mark(b_, text, Hidden, shown);
        else if (bullet) line_.Mark(b_, b_ + 1, Bullet1 + (quotes_ ? 0 : column / 2 % 4), shown);
        else line_.Fill(b_, b_ + marker, Ordered);
        b_ = text;
        if (box) {
            line_.Mark(text, text + 3, s_[text + 1] == ' ' ? Unchecked : Checked, shown);
            return TextFrom(text + 3);
        }
        if (text >= e_ || spaces <= 4) return {};
        line_.Fill(b_, e_, Code);
        return StateOf(None);
    }

    // The line of === or --- below the text of a heading
    Result Underline() {
        const int level = paragraph_ && !item_ && quotes_ == quotesAbove_ && !IsOutside() ? heading::SetextLevel(s_.substr(b_)) : 0;
        if (!level) return {};
        if (!canUnderline_) return TextFrom(b_);
        line_.Mark(b_, e_, Hidden, line_.ShowsAny());
        body_.underline = level;
        return StateOf(None);
    }

    // Like GitHub, only at the start of a quote that is not inside another block.
    Result Callout() {
        const int outer = OutermostQuote(prev_);
        if (quotes_ != 1 || item_ || list_ || (outer != NoQuote && outer != EmptyQuote)) return {};
        const int kind = CalloutKind(s_.substr(b_));
        if (kind < 0 || !QuoteGoesOn(next_)) return {};
        quote_.callout = kind;
        const Pos close = s_.find(']', b_);
        const bool shown = line_.Shows(b_, close + 1);
        line_.Mark(b_, b_ + 2, CalloutIcon1 + kind, shown);
        line_.Fill(b_ + 2, close, Callout1 + kind);
        line_.Mark(close, close + 1, Hidden, shown);
        return StateOf(Paragraph);  // the text below it is the same paragraph to GitHub
    }

    Result FenceStart() {
        const Pos fence = FenceAt(b_);
        if (fence < 3 || (s_[b_] == '`' && s_.find('`', b_ + fence) != npos)) return {};
        line_.Fill(IsPlain() ? 0 : b_, full_.size(), Code);
        line_.Mark(b_, b_ + fence, CodeHidden, line_.ShowsFence(), CodeMark);
        line_.Fill(b_ + fence, e_, CodeLang);
        const int length = static_cast<int>(std::min<Pos>(fence, FenceLenMax));
        return StateOf(InFence | (s_[b_] == '~' ? TildeFence : 0) | (length << FenceLenShift));
    }

    // A heading inside a quote or list, or without content, is not enlarged.
    Result Heading() {
        const int level = heading::StyleHeading(line_, full_, b_, e_);
        if (!level) return {};
        if (!IsPlain()) return StateOf(0);
        const Pos content = SkipSpaces(b_ + static_cast<Pos>(level));
        const bool empty = content >= e_ || (s_[content] == '#' && SkipSpaces(content + line_.RunLength(content, e_)) == e_);
        return StateOf(level << HeadingShift | (empty ? SmallHeading : 0) | (inItem_ && listAbove_ > 0 ? InListItem : 0));
    }

    // A paragraph can go on with a tag alone on its line.
    Result HtmlStart() {
        const int kind = html::BlockStart(s_.substr(b_));
        if (!kind || (kind == html::Tag && GoesOn())) return {};
        const int html = html::StyleHtml(line_, s_, b_, e_, 0);
        return StateOf(html ? InHtml | html << HtmlShift | (columnInQuote_ ? HtmlInQuotedItem : 0) : 0);
    }

    // No line is drawn for a horizontal rule inside a quote or list, so keep the source.
    Result HorizontalRule() {
        if (!marks::IsHorizontalRule(s_.substr(b_))) return {};
        if (IsPlain()) line_.Mark(b_, e_, Hidden, line_.ShowsAny());
        else line_.Fill(b_, e_, Dim);
        return StateOf(IsPlain() ? IsRule : 0);
    }

    // The header of a table, if the line below it is the delimiter row.
    // Text of a quote or list item without its mark or indentation cannot start a table.
    Result TableStart() {
        const bool lazy = paragraph_ && !item_ && (quotes_ < quotesAbove_ || (quotes_ == quotesAbove_ && IsOutside()));
        if (next_.empty() || lazy || quotes_ > QuoteMax || columnInQuote_ > TableColumnMax || !IsTableRow(next_, list_, quotes_, columnInQuote_)) return {};
        std::vector<table::Align> aligns;
        const auto rest = s_.substr(b_);
        const Pos below = quotes_ ? InsideQuotes(next_, list_, quotes_) : 0;
        if (!table::IsRow(rest) || !table::ParseDelimiter(next_.substr(below), aligns) || table::Split(rest).size() != aligns.size()) return {};
        table::StyleTable(line_, s_, b_, e_);
        return StateOf(InTable | TableHeader | columnInQuote_ << TableColumnShift);
    }

    bool IsPlain() const { return !quotes_ && !item_; }

    std::string_view full_, s_, next_;  // the line, the line without its line ending, and the line below
    int number_, prev_;                 // prev: the state of the line above
    bool canUnderline_;
    const References& references_;
    Body& body_;
    link::Links* links_;
    text::Line line_;
    Quote quote_;

    Pos b_ = 0, e_ = 0;                 // what is not styled yet
    int indent_ = 0;                    // of the line, in columns
    int list_ = 0, listAbove_ = 0;      // column where the text of the current list item starts, or 0
    int quotes_ = 0, quotesAbove_ = 0;  // how many quotes the line and the line above are in
    bool inItem_ = false;               // whether it is indented as far as the text of the list item above
    bool paragraph_ = false;            // whether the paragraph above can go on
    bool item_ = false;                 // whether the line has the mark of a list item or footnote
    Pos inside_ = 0;                    // position after the last quote mark
    int columnInQuote_ = 0;             // where the text of the list item after it starts
};

}  // namespace

int StyleBlock(std::string_view full, int lineNumber, int prevState, Reveal reveal, std::string& styles, std::string_view next,
               const References& references, Body& body, bool canUnderline, link::Links* links) {
    Styler styler(full, lineNumber, prevState, reveal, styles, next, references, body, canUnderline, links);
    const int state = styler.Style();
    const Quote& quote = styler.OuterQuote();
    // Text without a mark can go on with the paragraph in the quote.
    const bool lazy = quote.bar == npos && body.text && (state >> QuoteShift & QuoteMax) && LineInParagraph(state);
    const int list = std::min(state >> ListShift & ListMax, prevState >> ListShift & ListMax);
    const bool outermost = quote.bar != npos && full.find_first_not_of(" \t") == quote.bar && (!list || Column(full, quote.bar) < list);
    int kind = NoQuote;
    if (outermost || lazy) {
        kind = OutermostQuote(prevState);
        if (quote.callout >= 0) kind = CalloutQuote1 + quote.callout;
        else if ((kind == NoQuote || kind == EmptyQuote) && !lazy) kind = full.find_first_not_of(" \t\r\n", quote.bar + 1) == npos ? EmptyQuote : PlainQuote;
    }
    const bool shown = outermost && text::Line(full, reveal, styles, references).Shows(quote.bar, quote.bar + 1);
    if (outermost && !shown && kind >= CalloutQuote1 && kind < EmptyQuote) styles[quote.bar] = static_cast<char>(CalloutBar1 + kind - CalloutQuote1);
    return static_cast<int>((static_cast<unsigned>(state) & ~(7u << OutermostShift)) | static_cast<unsigned>(kind) << OutermostShift);
}

}  // namespace markdown::block

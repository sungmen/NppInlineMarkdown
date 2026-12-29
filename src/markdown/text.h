// SPDX-License-Identifier: GPL-3.0-or-later
// Inline syntax of CommonMark and GFM: emphasis, strikethrough, inline code, links, images, autolinks, HTML tags
#pragma once
#include <string>
#include <string_view>
#include <vector>

#include "markdown/entity.h"
#include "markdown/link.h"
#include "markdown/markdown.h"

namespace markdown::text {

// Styles one line, or the lines of a paragraph joined with '\n'.
class Line {
public:
    // links: receives the links if it is given
    Line(std::string_view text, Reveal reveal, std::string& out, const References& references, link::Links* links = nullptr)
        : s_(text), reveal_(reveal), out_(out), references_(references), links_(links) {}

    // The same line with all its marks shown
    Line AsRaw() const { return Line(s_, true, out_, references_, links_); }

    // Gives all bytes from b to e this style.
    void Fill(Pos b, Pos e, int style) {
        for (; b < e; ++b) out_[b] = static_cast<char>(style);
    }
    // Shows the label of a footnote, from the '^' at b to e, as this number.
    void ShowNumber(Pos b, Pos e, int number) { entity::ShowNumber(out_, b, e, number); }
    // Whether the element from b to e shows its marks. The caret right before or after it counts too, so it never jumps over hidden marks.
    bool Shows(Pos b, Pos e) const { return reveal_.all || (reveal_.from != npos && reveal_.to >= b && reveal_.from <= e); }
    // The same for the whole line
    bool ShowsAny() const { return Shows(0, s_.size()); }
    // The same for the marks of a fenced code block, a table row and the underline of a heading
    bool ShowsBlock() const { return reveal_.block || ShowsAny(); }
    // Styles a mark with style, or with rawStyle if the element that it belongs to shows its marks.
    void Mark(Pos b, Pos e, int style, bool shown, int rawStyle = Dim) { Fill(b, e, shown ? rawStyle : style); }

    // How often the character at p is repeated
    Pos RunLength(Pos p, Pos e) const {
        Pos n = p;
        while (n < e && s_[n] == s_[p]) ++n;
        return n - p;
    }

    // fixed>=0 fixes the text style (headings, inside links). Returns whether there is a link, inline code or a closing HTML tag.
    bool Inline(Pos b, Pos e, int fixed = -1);

private:
    struct Run;      // a run of the marks of emphasis
    class Inliner;   // styles a range of the line, one mark after another
    // End of the code span that starts at p, or npos
    Pos CodeEnd(Pos p, Pos e) const;
    // End of the link whose text is from text to close, or npos
    Pos LinkEnd(Pos text, Pos close, Pos e, std::string_view& address) const;
    // Tells the caller about a link, if it wants to know. scheme: what is missing at the start of the address
    void AddLink(Pos b, Pos e, std::string_view address, const char* scheme = "") {
        if (links_) links_->push_back({b, e, scheme + std::string(address), link::LinkSpan::Address});
    }
    // The defined footnote whose reference is from the '[' at p to the ']' at close, or null
    const Footnote* FootnoteAt(Pos p, Pos close) const;
    // Hides the marks of matching runs and calls matched(begin, end, kind) for the text between them.
    template <class Matched> void Emphasis(std::vector<Run>& runs, int rawMark, Matched matched);

    std::string_view s_;
    Reveal reveal_;
    std::string& out_;
    const References& references_;
    link::Links* links_;
};

// Styles only inline elements, without block syntax (for table cells). source: whether to show their marks.
void StyleInline(std::string_view text, std::string& styles, const References& references, bool source = false);

}  // namespace markdown::text

// SPDX-License-Identifier: GPL-3.0-or-later
// Declarations used only among the syntax analysis files. Everything else uses only markdown.h.
#pragma once
#include <string>
#include <string_view>
#include <vector>

#include "markdown.h"

namespace markdown {

using Pos = size_t;
constexpr Pos npos = std::string_view::npos;

inline bool IsSpace(char c) { return c == ' ' || c == '\t'; }
inline bool IsWhite(char c) { return IsSpace(c) || c == '\n'; }
inline bool IsPunct(char c) { return (c >= '!' && c <= '/') || (c >= ':' && c <= '@') || (c >= '[' && c <= '`') || (c >= '{' && c <= '~'); }

// A link, image or footnote, including its marks
struct LinkSpan {
    enum Kind { Address, FootnoteReference, FootnoteDefinition };
    Pos begin = 0, end = 0;
    std::string address;  // as written, or the label of the footnote
    Kind kind = Address;
};
using Links = std::vector<LinkSpan>;

// Styles one line, or the lines of a paragraph joined with '\n'. The inline syntax (bold, code, links and so on) is in markdown_text.cpp.
class Line {
public:
    // links: receives the links if it is given
    Line(std::string_view text, Reveal reveal, std::string& out, const References& references, Links* links = nullptr)
        : s_(text), reveal_(reveal), out_(out), references_(references), links_(links) {}

    Line AsRaw() const { return Line(s_, true, out_, references_, links_); }

    void Fill(Pos b, Pos e, int style) {
        for (; b < e; ++b) out_[b] = static_cast<char>(style);
    }
    // Whether the element from b to e shows its marks. The caret right before or after it counts too, so it never jumps over hidden marks.
    bool Shows(Pos b, Pos e) const { return reveal_.all || (reveal_.from != npos && reveal_.to >= b && reveal_.from <= e); }
    bool ShowsAny() const { return Shows(0, s_.size()); }
    bool ShowsFence() const { return reveal_.fence || ShowsAny(); }
    // Styles a mark with style, or with rawStyle if the element that it belongs to shows its marks.
    void Mark(Pos b, Pos e, int style, bool shown, int rawStyle = Dim) { Fill(b, e, shown ? rawStyle : style); }

    Pos RunLength(Pos p, Pos e) const {
        Pos n = p;
        while (n < e && s_[n] == s_[p]) ++n;
        return n - p;
    }

    // fixed>=0 fixes the text style (headings, inside links). Returns whether there is a link, inline code or a closing HTML tag.
    bool Inline(Pos b, Pos e, int fixed = -1);

private:
    struct Run;
    Pos CodeEnd(Pos p, Pos e) const;
    // End of the link whose text is from text to close, or npos
    Pos LinkEnd(Pos text, Pos close, Pos e, std::string_view& address) const;
    void AddLink(Pos b, Pos e, std::string_view address, const char* scheme = "") {
        if (links_) links_->push_back({b, e, scheme + std::string(address), LinkSpan::Address});
    }
    // The defined footnote whose reference is from the '[' at p to the ']' at close, or null
    const Footnote* FootnoteAt(Pos p, Pos close) const;
    // Hides the marks of matching runs and calls matched(begin, end, kind) for the text between them.
    template <class Matched> void Emphasis(std::vector<Run>& runs, int rawMark, Matched matched);

    std::string_view s_;
    Reveal reveal_;
    std::string& out_;
    const References& references_;
    Links* links_;
};

// Styles the line and returns the level if it is a heading with '#', otherwise returns 0.
int StyleHeading(Line& line, std::string_view full, Pos b, Pos e);
// Level of the heading that this line makes of the paragraph above it (===, ---), or 0
int SetextLevel(std::string_view line);
// The part of a line that has inline syntax
struct Body {
    Pos begin = 0, end = 0;
    bool text = false;   // whether it is a line of a paragraph. Its inline syntax is styled later, with the whole paragraph.
    bool plain = false;  // not inside a quote and not on the line of a list mark
    int underline = 0;   // level of the heading that this line makes of the paragraph above it
};
// Styles one line, except the text of paragraphs, and returns the state after it.
// next: the line below, which can make this line the header of a table.
// canUnderline: false if the paragraph above has only reference definitions, so that it cannot become a heading.
int StyleBlock(std::string_view line, int lineNumber, int prevState, Reveal reveal, std::string& styles, std::string_view next,
               const References& references, Body& body, bool canUnderline = true, Links* links = nullptr);

// --- markdown_html.cpp ---
constexpr int HtmlKindMask = 0xF, HtmlOpenShift = 4;
// Styles a line of an HTML block and returns the HtmlMask bits of the state after it, or 0 if the block has ended.
// above: these bits of the line above, or 0 if the block starts here. Also returns 0, without styling, if none does.
int StyleHtml(Line& line, std::string_view s, Pos b, Pos e, int above);

// --- markdown_entity.cpp ---
// End of the character reference at p, or npos if there is none or it cannot be shown
Pos EntityEnd(std::string_view s, Pos p, Pos e, bool unicode, std::string& glyph);
// Style that shows glyph with the look of base, or 0 if there are too many
int EntityStyle(int base, const std::string& glyph);

// --- markdown_link.cpp ---
constexpr Pos kMaxLabel = 999;
// End of the [label] at p, or npos
Pos LabelEnd(std::string_view s, Pos p);
// Labels are compared without regard to spaces and the case of A to Z.
std::string NormalizeLabel(std::string_view label);
// End of the (address "title") at p, or npos
Pos TargetEnd(std::string_view s, Pos p, std::string_view& address);
// End of the line with the reference definition at p ([label]: address "title"), or npos
Pos DefinitionEnd(std::string_view s, Pos p, std::string& label, std::string_view& address);
// An address without its <>, escapes and character references
std::string PlainAddress(std::string_view address, bool unicode);
// Position after the reference definitions at the start of a paragraph. Adds them to found if it is given.
Pos SkipDefinitions(std::string_view paragraph, References* found = nullptr);

void StyleTable(Line& line, std::string_view s, Pos b, Pos e);

}  // namespace markdown

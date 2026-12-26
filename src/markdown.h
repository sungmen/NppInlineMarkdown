// SPDX-License-Identifier: GPL-3.0-or-later
// Takes the lines of a document and produces a style number for each byte. Does not depend on Scintilla, so it can be tested on its own.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_set>

namespace markdown {

// Styles 32 to 39 are reserved by Scintilla, so start from 40.
enum Style : uint8_t {
    Text = 0,
    Hidden = 40,   // completely hidden
    Dim,           // Markdown marks when shown as source
    Bold, Italic, BoldItalic, Strike,
    InlineCode, Code, CodeMark, CodeHidden, CodeLang,
    Link, LinkIcon, ImageIcon,
    Bullet1, Bullet2, Bullet3, Bullet4, Ordered,
    Unchecked, Checked,
    QuoteBar,
    TableBarA, TableBarB, TableLineA, TableLineB, TableAlign,
    TableLeft, TableCross, TableRight,
    Rule,
    Heading1,                          // Heading1..6
    HeadingIcon1 = Heading1 + 6,       // HeadingIcon1..6
    Callout1 = HeadingIcon1 + 6,       // Note, Tip, Important, Warning, Caution
    CalloutIcon1 = Callout1 + 5,
    StyleEnd = CalloutIcon1 + 5
};

// State after the end of a line. Stored as is in the Scintilla line state.
enum State : int {
    None = 0,
    InFence = 1,
    InFrontMatter = 2,
    ModeMask = 3,
    TildeFence = 4,
    IsRule = 8,          // whether this line is a horizontal rule (not carried over to the next line)
    HeadingShift = 4,    // bits 4 to 6: level (1 to 6) of a heading to enlarge; not carried over to the next line
    HeadingMask = 7 << HeadingShift,
    SmallHeading = 1 << 7,   // a heading without content, which is not enlarged
    FenceLenShift = 8,       // bits 8 to 15
    FenceLenMax = 0xFF,
    LineCountShift = 8,      // the same bits in a paragraph: how many of its lines are above this one
    LineCountMax = 0xFF,     // a longer paragraph is handled in parts
    InListItem = 1 << 16,    // whether this heading or the first line of this paragraph is inside a list item
    Paragraph = 1 << 17,     // the next line can continue this paragraph
    InTable = 1 << 18,
    ListShift = 19,          // bits 19 to 25: column where the text of the current list item starts, or 0
    ListMax = 0x7F,
    QuoteShift = 26,         // bits 26 to 28: how many quotes the line is inside of
    QuoteMax = 7
};
// Level of a heading to enlarge, or 0
inline int HeadingLevel(int state) {
    return (state & ModeMask) == None && !(state & SmallHeading) ? (state & HeadingMask) >> HeadingShift : 0;
}
// Level of the section that starts at this line, or 0. An underlined heading starts at its first line.
inline int SectionLevel(int state) {
    if ((state & ModeMask) != None || (state & InListItem) || (state >> LineCountShift & LineCountMax)) return 0;
    return (state & HeadingMask) >> HeadingShift;
}

// Labels of the reference definitions ([label]: address) in a document
using References = std::unordered_set<std::string>;
References FindReferences(std::string_view document);

// The document to style
struct Source {
    int count = 0;                              // number of lines
    std::function<std::string(int)> line;       // one line including its line ending
    std::function<int(int)> state;              // state after a line that is already styled
};

// Styles the lines from first to last and passes them to write in order: line number, a style for each byte, state.
// Lines before and after them are included if they are part of the same paragraph.
// isRaw: whether the marks of a line are shown.
void StyleLines(const Source& source, int first, int last, const std::function<bool(int)>& isRaw, const References& references,
                const std::function<void(int, const std::string&, int)>& write);

// Styles only inline elements, without block syntax (for table cells).
void StyleInline(std::string_view text, std::string& styles, const References& references);

}  // namespace markdown

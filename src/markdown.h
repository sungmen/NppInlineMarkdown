// SPDX-License-Identifier: GPL-3.0-or-later
// Takes the lines of a document and produces a style number for each byte. Does not depend on Scintilla, so it can be tested on its own.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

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
    CalloutBar1 = CalloutIcon1 + 5,    // mark of the quote that is a callout
    StyleEnd = CalloutBar1 + 5         // the styles from here on are for character references
};

// A character reference such as &amp; is replaced with its character, which keeps the look of the text around it.
struct Entity {
    int base = 0;       // style of the text around it
    std::string glyph;  // UTF-8
};
// What the styles from StyleEnd on stand for. New ones are added at the end as they are used.
const std::vector<Entity>& Entities();
const Entity* EntityOf(int style);  // null for other styles

// State after the end of a line. Stored as is in the Scintilla line state.
enum State : int {
    None = 0,
    InFence = 1,
    InFrontMatter = 2,
    InHtml = 3,
    ModeMask = 3,
    TildeFence = 4,
    IsRule = 8,          // whether this line is a horizontal rule (not carried over to the next line)
    HeadingShift = 4,    // bits 4 to 6: level (1 to 6) of a heading to enlarge; not carried over to the next line
    HeadingMask = 7 << HeadingShift,
    SmallHeading = 1 << 7,   // a heading without content, which is not enlarged
    FenceLenShift = 8,       // bits 8 to 15
    FenceLenMax = 0xFF,
    HtmlShift = 8,           // the same bits in an HTML block: its kind, and what is open at the end of the line
    HtmlMask = 0x7F,
    HtmlInQuotedItem = 1 << 15,  // whether the block is in a list item inside a quote
    TableHeader = 1 << 8,    // the same bits in a table: whether this is its first line,
    TableColumnShift = 9,    // and the column inside the quote where the text of the list item starts
    TableColumnMax = 0x7F,
    LineCountShift = 8,      // the same bits in a paragraph: how many of its lines are above this one
    LineCountMax = 0xFF,     // a longer paragraph is handled in parts
    InListItem = 1 << 16,    // whether this heading or the first line of this paragraph is inside a list item. In a quote, any line of it.
    Paragraph = 1 << 17,     // the next line can continue this paragraph
    InTable = 1 << 18,
    ListShift = 19,          // bits 19 to 25: column where the text of the current list item starts, or 0
    ListMax = 0x7F,
    QuoteShift = 26,         // bits 26 to 28: how many quotes the line is inside of
    QuoteMax = 7,
    OutermostShift = 29      // bits 29 to 31: what the quote around the line is, if it is not inside a list. See Outermost.
};
enum Outermost {
    NoQuote = 0,
    CalloutQuote1 = 1,       // the five kinds of callout
    EmptyQuote = 6,          // without any text yet, so that it can still become a callout
    PlainQuote = 7
};
inline int OutermostQuote(int state) { return state >> OutermostShift & 7; }
// Level of a heading to enlarge, or 0
inline int HeadingLevel(int state) {
    return (state & ModeMask) == None && !(state & SmallHeading) ? (state & HeadingMask) >> HeadingShift : 0;
}
// Level of the section that starts at this line, or 0. An underlined heading starts at its first line.
inline int SectionLevel(int state) {
    if ((state & ModeMask) != None || (state & InListItem) || (state >> LineCountShift & LineCountMax)) return 0;
    return (state & HeadingMask) >> HeadingShift;
}

// Whether a paragraph or code block whose first line has this state is in a list. Later paragraphs of a list in a quote are not known.
inline bool InList(int state) { return (state >> ListShift & ListMax) || ((state & ModeMask) == None && (state & InListItem)); }
// Whether the line is in a table
inline bool InCode(int state) { return (state & ModeMask) == InFence; }
inline bool IsTable(int state) { return (state & ModeMask) == None && (state & InTable); }
// Position where the cells start in a line of a table, after the marks of quotes and lists
size_t TableBegin(std::string_view line, int state);

// A footnote. Lines are counted from 0, and columns are in bytes.
struct Footnote {
    int number = 0;                         // in the order of the first references, or 0 if there is no reference
    int line = 0, column = 0;               // the definition ([^label]: text)
    int usedLine = 0, usedColumn = 0;       // the first reference ([^label])
    bool operator==(const Footnote&) const = default;
};

// What has to be known of the whole document: the labels of its reference definitions ([label]: address), with the addresses as written
struct References : std::unordered_map<std::string, std::string> {
    bool unicode = true;  // whether the document can contain any character. If not, only ASCII character references are replaced.
    std::unordered_map<std::string, Footnote> footnotes;  // the defined ones, by label without the '^'
    bool operator==(const References&) const = default;
    // Whether the document looks the same with both. The addresses do not matter.
    bool LooksLike(const References& other) const;
};
References FindReferences(std::string_view document);

// The document to style
struct Source {
    int count = 0;                              // number of lines
    std::function<std::string(int)> line;       // one line including its line ending
    std::function<int(int)> state;              // state after a line that is already styled
};

// Which marks of a line are shown as source: all of them, or those of the elements that the caret or the selected text is in or next to.
struct Reveal {
    Reveal(bool all = false) : all(all) {}
    Reveal(size_t from, size_t to) : all(false), from(from), to(to) {}
    bool all;
    size_t from = std::string_view::npos, to = 0;  // in bytes from the start of the line. Both are the same for a caret; from is npos without one.
    bool fence = false;  // the marks of a fenced code block too, because the caret is in another line of the block
    bool operator==(const Reveal&) const = default;
};

// Styles the lines from first to last and passes them to write in order: line number, a style for each byte, state.
// Lines before and after them are included if they are part of the same paragraph.
void StyleLines(const Source& source, int first, int last, const std::function<Reveal(int)>& reveal, const References& references,
                const std::function<void(int, const std::string&, int)>& write);

// A fenced code block. Lines are counted from 0.
struct CodeBlock {
    int first = -1, last = -1;  // with the lines of its marks; -1 if there is none
    bool closed = false;        // whether it has a closing mark
    int column = 0;             // byte of the first line where its mark starts
    std::string language;       // in small letters
    std::string text;           // without the marks of the quote or list it is in
};
// The code block with this line. The lines above and in it must already be styled. Blocks of more than 2000 lines are not found.
CodeBlock FindCodeBlock(const Source& source, int line);
// The first and last line of the fenced code block with this line, or -1 if there is none. Blocks can have any length.
std::pair<int, int> CodeBlockLines(const Source& source, int line);

// An image on a line that has only images, which can be in links
struct Image {
    int line = 0, column = 0;   // where it starts, in bytes
    std::string address, text;
    bool space = false;         // whether there is space before it
    bool newRow = false;        // whether the line before it ends with a line break
};
// Lines that have only images and follow each other in the same paragraph
struct ImageLines {
    int first = -1, last = -1;  // -1 if there are none
    std::vector<int> columns;   // where the text of each line starts, in bytes
    std::vector<Image> images;
};
// Those with this line. The lines above must already be styled.
ImageLines FindImages(const Source& source, int line, const References& references);

// A paragraph of formulas between $$
struct MathLines {
    int first = -1, last = -1;  // -1 if there is none
    std::vector<int> columns;   // where the text of each line starts, in bytes
    std::vector<std::string> formulas;  // without the $$ and the marks of the quote or list they are in
};
// The one with this line. The lines above and in it must already be styled.
MathLines FindMath(const Source& source, int line, const References& references);

// Where a link leads
struct LinkTarget {
    std::string address;   // empty if there is no link
    int line = -1;         // for a footnote, its place in the document instead: the text, or from there the first reference
    int column = 0;
};
// The link, image or footnote at this byte of a line. The lines above must already be styled.
LinkTarget LinkAt(const Source& source, int line, size_t column, const References& references);

// A heading as links to it see it, wherever it is. The text has no marks and no HTML tags.
struct HeadingText {
    int line = 0;
    std::string text;
};
std::vector<HeadingText> FindHeadings(const Source& source, const References& references);

// Styles only inline elements, without block syntax (for table cells). source: whether to show their marks.
void StyleInline(std::string_view text, std::string& styles, const References& references, bool source = false);

}  // namespace markdown

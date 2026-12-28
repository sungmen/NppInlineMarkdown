// SPDX-License-Identifier: GPL-3.0-or-later
#include "markdown/references.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "markdown/block.h"
#include "markdown/link.h"
#include "markdown/text.h"

namespace markdown::references {
namespace {

class Collector {
public:
    explicit Collector(std::string_view document) : document_(document), last_(document.rfind("]:")) {}

    References Collect() {
        if (last_ == npos) return found_;
        notes_ = document_.find("[^") < last_;
        FindDefinitions();
        if (!found_.footnotes.empty()) NumberFootnotes();
        return std::move(found_);
    }

private:
    // Text that may refer to footnotes. They can be told only when all definitions are known.
    struct Part {
        int line = 0, column = 0;
        Pos at = 0;                 // in the text of the paragraph
    };
    struct Passage {
        std::string text;
        std::vector<Part> parts;    // its lines, or empty for a line of another block
        Pos begin = 0;              // after its definitions
        std::string_view line, next;
        int number = 0, above = 0;
    };

    // The line that starts at p, with its line ending
    std::string_view LineAt(Pos p) const {
        const Pos end = document_.find_first_of("\r\n", p);
        if (end == npos) return document_.substr(p);
        return document_.substr(p, end - p + (document_.substr(end, 2) == "\r\n" ? 2 : 1));
    }

    void FindDefinitions() {
        std::string styles;
        link::Links links;
        int state = 0, number = 0;
        for (Pos p = 0; p < document_.size() && (notes_ || p <= last_ || !joined_.empty()); ++number) {
            const auto line = LineAt(p);
            p += line.size();
            block::Body body;
            const int above = state;
            links.clear();
            state = block::StyleBlock(line, number, above, false, styles, LineAt(p), {}, body, true, notes_ ? &links : nullptr);
            if (body.underline && link::OnlyDefinitions(joined_)) state = block::StyleBlock(line, number, above, false, styles, LineAt(p), {}, body = {}, false);
            for (const link::LinkSpan& link : links)
                if (link.kind == link::LinkSpan::FootnoteDefinition)
                    found_.footnotes.try_emplace(link::NormalizeLabel(link.address), Footnote{.line = number, .column = static_cast<int>(link.begin)});
            if (!body.text || !LineInParagraph(state)) FinishParagraph();
            if (body.text) AddToParagraph(line, body, state, number);
            else if (notes_ && line.find("[^") != npos) texts_.push_back({{}, {}, 0, line, LineAt(p), number, above});
        }
        FinishParagraph();
    }

    void AddToParagraph(std::string_view line, const block::Body& body, int state, int number) {
        if (joined_.empty()) {
            whole_ = !LineInParagraph(state);
            if (!notes_ && (!whole_ || line[body.begin] != '[')) return;
        } else {
            joined_ += '\n';
        }
        parts_.push_back({number, static_cast<int>(body.begin), joined_.size()});
        joined_.append(line.substr(body.begin, body.end - body.begin));
    }

    // Takes the definitions at the start of the paragraph.
    void FinishParagraph() {
        const Pos begin = whole_ ? link::SkipDefinitions(joined_, &found_) : 0;
        if (notes_ && joined_.find("[^") != npos) texts_.push_back({joined_, parts_, begin, {}, {}, 0, 0});
        joined_.clear();
        parts_.clear();
    }

    // Numbers the footnotes in the order of their first references.
    void NumberFootnotes() {
        int count = 0;
        for (const Passage& paragraph : texts_)
            for (const link::LinkSpan& link : LinksOf(paragraph)) {
                if (link.kind != link::LinkSpan::FootnoteReference) continue;
                Footnote& note = found_.footnotes.at(link::NormalizeLabel(link.address));
                if (note.number) continue;
                note.number = ++count;
                note.usedLine = paragraph.number;
                note.usedColumn = static_cast<int>(link.begin);
                for (const Part& part : paragraph.parts) {
                    if (part.at > link.begin) break;
                    note.usedLine = part.line;
                    note.usedColumn = part.column + static_cast<int>(link.begin - part.at);
                }
            }
    }

    link::Links LinksOf(const Passage& paragraph) const {
        link::Links links;
        std::string styles;
        if (paragraph.parts.empty()) {
            block::Body body;
            block::StyleBlock(paragraph.line, paragraph.number, paragraph.above, true, styles, paragraph.next, found_, body, true, &links);
        } else {
            styles.assign(paragraph.text.size(), static_cast<char>(Text));
            text::Line(paragraph.text, true, styles, found_, &links).Inline(paragraph.begin, paragraph.text.size());
        }
        return links;
    }

    std::string_view document_;
    Pos last_;                      // the last place where a definition can be
    bool notes_ = false;            // whether there may be footnotes, whose references can be anywhere
    References found_;
    std::vector<Passage> texts_;
    std::string joined_;            // the paragraph being read
    std::vector<Part> parts_;
    bool whole_ = true;             // whether joined_ starts at the start of its paragraph
};

}  // namespace

References FindReferences(std::string_view document) { return Collector(document).Collect(); }

}  // namespace markdown::references

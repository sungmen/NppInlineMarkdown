// SPDX-License-Identifier: GPL-3.0-or-later
#include "markdown/references.h"

#include <algorithm>
#include <string>
#include <vector>

#include "markdown/block.h"
#include "markdown/link.h"
#include "markdown/text.h"

namespace markdown::references {

References FindReferences(std::string_view document) {
    References found;
    const Pos last = document.rfind("]:");
    if (last == npos) return found;
    const bool notes = document.find("[^") < last;  // whether there may be footnotes, whose references can be anywhere
    // Text that may refer to footnotes. They can be told only when all definitions are known.
    struct Part {
        int line = 0, column = 0;
        Pos at = 0;                 // in the text of the paragraph
    };
    struct Text {
        std::string text;
        std::vector<Part> parts;    // lines of the paragraph, or empty for a line of another block
        Pos begin = 0;              // after its definitions
        std::string_view line, next;
        int number = 0, above = 0;
    };
    std::vector<Text> texts;
    std::string joined, styles;
    std::vector<Part> parts;
    bool whole = true;  // whether joined starts at the start of its paragraph
    const auto finish = [&] {
        const Pos begin = whole ? link::SkipDefinitions(joined, &found) : 0;
        if (notes && joined.find("[^") != npos) texts.push_back({joined, parts, begin, {}, {}, 0, 0});
        joined.clear();
        parts.clear();
    };
    const auto lineAt = [&](Pos p) {
        const Pos end = document.find_first_of("\r\n", p);
        if (end == npos) return document.substr(p);
        return document.substr(p, end - p + (document.substr(end, 2) == "\r\n" ? 2 : 1));
    };
    int state = 0, number = 0;
    link::Links links;
    for (Pos p = 0; p < document.size() && (notes || p <= last || !joined.empty()); ++number) {
        const auto text = lineAt(p);
        p += text.size();
        block::Body body;
        const int above = state;
        links.clear();
        state = block::StyleBlock(text, number, above, false, styles, lineAt(p), {}, body, true, notes ? &links : nullptr);
        if (body.underline && link::OnlyDefinitions(joined)) state = block::StyleBlock(text, number, above, false, styles, lineAt(p), {}, body = {}, false);
        for (const link::LinkSpan& link : links)
            if (link.kind == link::LinkSpan::FootnoteDefinition)
                found.footnotes.try_emplace(link::NormalizeLabel(link.address), Footnote{.line = number, .column = static_cast<int>(link.begin)});
        if (!body.text || !LineInParagraph(state)) finish();
        if (!body.text) {
            if (notes && text.find("[^") != npos) texts.push_back({{}, {}, 0, text, lineAt(p), number, above});
            continue;
        }
        if (joined.empty()) {
            whole = !LineInParagraph(state);
            if (!notes && (!whole || text[body.begin] != '[')) continue;
        } else {
            joined += '\n';
        }
        parts.push_back({number, static_cast<int>(body.begin), joined.size()});
        joined.append(text.substr(body.begin, body.end - body.begin));
    }
    finish();

    if (found.footnotes.empty()) return found;
    int count = 0;
    for (const Text& t : texts) {
        links.clear();
        if (t.parts.empty()) {
            block::Body body;
            block::StyleBlock(t.line, t.number, t.above, true, styles, t.next, found, body, true, &links);
        } else {
            styles.assign(t.text.size(), static_cast<char>(markdown::Text));
            text::Line(t.text, true, styles, found, &links).Inline(t.begin, t.text.size());
        }
        for (const link::LinkSpan& link : links) {
            if (link.kind != link::LinkSpan::FootnoteReference) continue;
            Footnote& note = found.footnotes.at(link::NormalizeLabel(link.address));
            if (note.number) continue;
            note.number = ++count;
            note.usedLine = t.number;
            note.usedColumn = static_cast<int>(link.begin);
            for (const Part& part : t.parts) {
                if (part.at > link.begin) break;
                note.usedLine = part.line;
                note.usedColumn = part.column + static_cast<int>(link.begin - part.at);
            }
        }
    }
    return found;
}

}  // namespace markdown::references

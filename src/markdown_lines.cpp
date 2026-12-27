// SPDX-License-Identifier: GPL-3.0-or-later
// Puts the lines of a paragraph together, so that emphasis and links can span several lines
#include <algorithm>
#include <vector>

#include "markdown_internal.h"

namespace markdown {
namespace {

int LineInParagraph(int state) { return state >> LineCountShift & LineCountMax; }

struct Pending {
    std::string text, styles;
    Body body;
    int state = 0;
    Reveal reveal;
};

std::string Join(const std::vector<Pending>& lines) {
    std::string joined;
    for (const Pending& line : lines) {
        if (!joined.empty()) joined += '\n';
        joined.append(line.text, line.body.begin, line.body.end - line.body.begin);
    }
    return joined;
}

bool OnlyDefinitions(const std::string& paragraph) { return !paragraph.empty() && SkipDefinitions(paragraph) == paragraph.size(); }

// Whether GitHub shows the text of a paragraph as math if it has no link, inline code or closing HTML tag.
bool IsMath(std::string_view text) {
    const Pos end = text.find_last_not_of(" \t\n");
    if (end == npos) return false;
    text = text.substr(0, end + 1);
    return text.size() > 4 && text.starts_with("$$") && text.ends_with("$$");
}

// The place whose link and formula are looked for
struct Place {
    int line = 0;
    Pos column = 0;
    LinkSpan link;
    MathLines math;
};

// Of a link and the image in it, the outer one counts, as on GitHub. A footnote counts also in a link.
void FindIn(const Links& links, Pos at, Place& place) {
    Pos widest = 0;
    for (const LinkSpan& link : links) {
        const Pos width = link.kind == LinkSpan::Address ? link.end - link.begin : npos;
        if (at < link.begin || at >= link.end || width <= widest) continue;
        widest = width;
        place.link = link;
    }
}

// Styles the inline syntax of a whole paragraph and returns whether it is math. level: 1 or 2 if it is an underlined heading.
bool StyleParagraph(std::vector<Pending>& lines, int level, const References& references, Links* links) {
    const std::string joined = Join(lines);
    // The mark of a callout is above the first line of its paragraph, so there are no definitions then.
    const Pos rest = LineInParagraph(lines.front().state) ? 0 : SkipDefinitions(joined);
    const bool large = level && std::all_of(lines.begin(), lines.end(), [](const Pending& l) { return l.body.plain; });
    bool math = !level && IsMath(std::string_view(joined).substr(rest));
    Reveal shown;  // in the joined text
    for (Pos at = 0; const Pending& line : lines) {
        const auto& [begin, end, text, plain, underline] = line.body;
        if (line.reveal.from != npos && line.reveal.to >= begin && line.reveal.from <= end)
            shown = {at + std::max(line.reveal.from, begin) - begin, at + std::min(line.reveal.to, end) - begin};
        at += line.body.end - line.body.begin + 1;
    }
    std::string styles[2];  // rendered, source
    for (const bool raw : {false, true}) {
        if (std::none_of(lines.begin(), lines.end(), [&](const Pending& l) { return l.reveal.all == raw; })) continue;
        styles[raw].assign(joined.size(), static_cast<char>(Dim));
        Line line(joined, raw ? Reveal(true) : shown, styles[raw], references, links);
        const bool other = line.Inline(rest, joined.size(), level ? Heading1 + level - 1 : -1);
        math = math && !other;
        if (math) line.Fill(rest, joined.size(), Text);
    }
    Pos at = 0;
    for (Pending& line : lines) {
        const Pos length = line.body.end - line.body.begin;
        if (level && at >= rest) {
            std::fill(line.styles.begin() + static_cast<ptrdiff_t>(line.body.begin), line.styles.end(), static_cast<char>(Heading1 + level - 1));
            if (large) line.state |= level << HeadingShift;
        }
        line.styles.replace(line.body.begin, length, styles[line.reveal.all], at, length);
        at += length + 1;
    }
    return math;
}

// The formulas of a paragraph that is math, if there is no other text between them
void TakeMath(const std::vector<Pending>& lines, int first, MathLines& math) {
    const std::string joined = Join(lines);
    std::vector<std::string> formulas;
    for (Pos at = 0; at != npos; at = joined.find_first_not_of(" \t\n", at)) {
        const Pos end = joined.compare(at, 2, "$$") ? npos : joined.find("$$", at + 2);
        if (end == npos) return;
        formulas.push_back(joined.substr(at + 2, end - at - 2));
        if (formulas.back().find_first_not_of(" \t\n") == npos) return;
        at = end + 2;
    }
    math.formulas = std::move(formulas);
    math.first = first;
    math.last = first + static_cast<int>(lines.size()) - 1;
    for (const Pending& line : lines) math.columns.push_back(static_cast<int>(line.body.begin));
}

// place: if given, receives the address of the link there and the formula that the line is in
void StyleAndFind(const Source& source, int first, int last, const std::function<Reveal(int)>& reveal, const References& references,
                  const std::function<void(int, const std::string&, int)>& write, Place* place) {
    // A line can turn the line above it into a table header, and it can change the whole paragraph it belongs to.
    first = std::max(first - 1, 0);
    if (first > 0)
        if (const int above = source.state(first - 1); above & Paragraph) first = std::max(first - 1 - LineInParagraph(above), 0);

    std::vector<Pending> paragraph;
    int start = first;  // line number of the first line in paragraph
    Links links;
    Links* const wanted = place ? &links : nullptr;
    const auto finish = [&](int level) {
        if (paragraph.empty()) return;
        links.clear();
        const bool math = StyleParagraph(paragraph, level, references, wanted);
        if (const int index = place ? place->line - start : -1; index >= 0 && index < static_cast<int>(paragraph.size())) {
            Pos at = 0;  // in the joined text
            for (int i = 0; i < index; ++i) at += paragraph[static_cast<size_t>(i)].body.end - paragraph[static_cast<size_t>(i)].body.begin + 1;
            const Body& body = paragraph[static_cast<size_t>(index)].body;
            if (place->column >= body.begin && place->column < body.end) FindIn(links, at + place->column - body.begin, *place);
            if (math) TakeMath(paragraph, start, place->math);
        }
        for (const Pending& line : paragraph) write(start++, line.styles, line.state);
        paragraph.clear();
    };
    int state = first > 0 ? source.state(first - 1) : 0;
    std::string next = source.line(first);
    for (int number = first; number < source.count; ++number) {
        Pending line;
        line.text.swap(next);
        if (number + 1 < source.count) next = source.line(number + 1);
        line.reveal = reveal(number);
        const auto style = [&](bool canUnderline) {
            line.body = {};
            links.clear();
            return StyleBlock(line.text, number, state, line.reveal, line.styles, next, references, line.body, canUnderline, wanted);
        };
        line.state = style(true);
        if (line.body.underline && OnlyDefinitions(Join(paragraph))) line.state = style(false);
        state = line.state;
        if (place && number == place->line) FindIn(links, place->column, *place);
        if (!line.body.text || !LineInParagraph(state)) finish(line.body.underline);
        if (number > last && paragraph.empty()) return;
        if (line.body.text) {
            if (paragraph.empty()) start = number;
            paragraph.push_back(std::move(line));
        } else {
            write(number, line.styles, line.state);
        }
    }
    finish(0);
}

}  // namespace

void StyleLines(const Source& source, int first, int last, const std::function<Reveal(int)>& reveal, const References& references,
                const std::function<void(int, const std::string&, int)>& write) {
    StyleAndFind(source, first, last, reveal, references, write, nullptr);
}

LinkTarget LinkAt(const Source& source, int line, size_t column, const References& references) {
    Place place{line, column, {}, {}};
    StyleAndFind(source, line, line, [](int) { return false; }, references, [](int, const std::string&, int) {}, &place);
    if (place.link.kind == LinkSpan::Address) return {PlainAddress(place.link.address, references.unicode)};
    const auto found = references.footnotes.find(NormalizeLabel(place.link.address));
    if (found == references.footnotes.end() || !found->second.number) return {};
    const Footnote& note = found->second;
    if (place.link.kind == LinkSpan::FootnoteReference) return {{}, note.line, note.column};
    return {{}, note.usedLine, note.usedColumn};
}

MathLines FindMath(const Source& source, int line, const References& references) {
    const int state = source.state(line);
    if (!(state & Paragraph) || (state & ModeMask) != None || source.line(std::max(0, line - LineInParagraph(state))).find("$$") == npos) return {};
    Place place{line, npos, {}, {}};
    StyleAndFind(source, line, line, [](int) { return false; }, references, [](int, const std::string&, int) {}, &place);
    return place.math;
}

bool References::LooksLike(const References& other) const {
    return unicode == other.unicode && size() == other.size() &&
           std::all_of(begin(), end(), [&](const auto& definition) { return other.contains(definition.first); }) &&
           footnotes.size() == other.footnotes.size() && std::all_of(footnotes.begin(), footnotes.end(), [&](const auto& note) {
               const auto same = other.footnotes.find(note.first);
               return same != other.footnotes.end() && same->second.number == note.second.number;
           });
}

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
        const Pos begin = whole ? SkipDefinitions(joined, &found) : 0;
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
    Links links;
    for (Pos p = 0; p < document.size() && (notes || p <= last || !joined.empty()); ++number) {
        const auto text = lineAt(p);
        p += text.size();
        Body body;
        const int above = state;
        links.clear();
        state = StyleBlock(text, number, above, false, styles, lineAt(p), {}, body, true, notes ? &links : nullptr);
        if (body.underline && OnlyDefinitions(joined)) state = StyleBlock(text, number, above, false, styles, lineAt(p), {}, body = {}, false);
        for (const LinkSpan& link : links)
            if (link.kind == LinkSpan::FootnoteDefinition)
                found.footnotes.try_emplace(NormalizeLabel(link.address), Footnote{.line = number, .column = static_cast<int>(link.begin)});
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
            Body body;
            StyleBlock(t.line, t.number, t.above, true, styles, t.next, found, body, true, &links);
        } else {
            styles.assign(t.text.size(), static_cast<char>(markdown::Text));
            Line(t.text, true, styles, found, &links).Inline(t.begin, t.text.size());
        }
        for (const LinkSpan& link : links) {
            if (link.kind != LinkSpan::FootnoteReference) continue;
            Footnote& note = found.footnotes.at(NormalizeLabel(link.address));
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

}  // namespace markdown

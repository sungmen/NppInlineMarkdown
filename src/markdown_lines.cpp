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
    bool raw = false;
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
// state: that of its first line
bool IsMath(std::string_view text, int state) {
    const Pos end = text.find_last_not_of(" \t\n");
    if (end == npos || (state & InListItem) || (state >> ListShift & ListMax)) return false;
    text = text.substr(0, end + 1);
    return text.size() > 4 && text.starts_with("$$") && text.ends_with("$$");
}

// The place whose link is looked for
struct Place {
    int line = 0;
    Pos column = 0;
    std::string address;
};

// Of a link and the image in it, the outer one counts, as on GitHub.
void FindIn(const Links& links, Pos at, Place& place) {
    Pos widest = 0;
    for (const LinkSpan& link : links) {
        if (at < link.begin || at >= link.end || link.end - link.begin <= widest) continue;
        widest = link.end - link.begin;
        place.address = link.address;
    }
}

// Styles the inline syntax of a whole paragraph. level: 1 or 2 if it is an underlined heading.
void StyleParagraph(std::vector<Pending>& lines, int level, const References& references, Links* links) {
    const std::string joined = Join(lines);
    const Pos rest = SkipDefinitions(joined);
    const bool large = level && std::all_of(lines.begin(), lines.end(), [](const Pending& l) { return l.body.plain; });
    const bool math = !level && IsMath(std::string_view(joined).substr(rest), lines.front().state);
    std::string styles[2];  // rendered, source
    for (const bool raw : {false, true}) {
        if (std::none_of(lines.begin(), lines.end(), [&](const Pending& l) { return l.raw == raw; })) continue;
        styles[raw].assign(joined.size(), static_cast<char>(Dim));
        Line line(joined, raw, styles[raw], references, links);
        const bool other = line.Inline(rest, joined.size(), level ? Heading1 + level - 1 : -1);
        if (math && !other) line.Fill(rest, joined.size(), Text);
    }
    Pos at = 0;
    for (Pending& line : lines) {
        const Pos length = line.body.end - line.body.begin;
        if (level && at >= rest) {
            std::fill(line.styles.begin() + static_cast<ptrdiff_t>(line.body.begin), line.styles.end(), static_cast<char>(Heading1 + level - 1));
            if (large) line.state |= level << HeadingShift;
        }
        line.styles.replace(line.body.begin, length, styles[line.raw], at, length);
        at += length + 1;
    }
}

// place: if given, receives the address of the link there
void StyleAndFind(const Source& source, int first, int last, const std::function<bool(int)>& isRaw, const References& references,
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
        StyleParagraph(paragraph, level, references, wanted);
        if (const int index = place ? place->line - start : -1; index >= 0 && index < static_cast<int>(paragraph.size())) {
            Pos at = 0;  // in the joined text
            for (int i = 0; i < index; ++i) at += paragraph[static_cast<size_t>(i)].body.end - paragraph[static_cast<size_t>(i)].body.begin + 1;
            const Body& body = paragraph[static_cast<size_t>(index)].body;
            if (place->column >= body.begin && place->column < body.end) FindIn(links, at + place->column - body.begin, *place);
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
        line.raw = isRaw(number);
        const auto style = [&](bool canUnderline) {
            line.body = {};
            links.clear();
            return StyleBlock(line.text, number, state, line.raw, line.styles, next, references, line.body, canUnderline, wanted);
        };
        line.state = style(true);
        if (line.body.underline && OnlyDefinitions(Join(paragraph))) line.state = style(false);
        state = line.state;
        if (place && number == place->line && !line.body.text) FindIn(links, place->column, *place);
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

void StyleLines(const Source& source, int first, int last, const std::function<bool(int)>& isRaw, const References& references,
                const std::function<void(int, const std::string&, int)>& write) {
    StyleAndFind(source, first, last, isRaw, references, write, nullptr);
}

std::string LinkAt(const Source& source, int line, size_t column, const References& references) {
    Place place{line, column, {}};
    StyleAndFind(source, line, line, [](int) { return false; }, references, [](int, const std::string&, int) {}, &place);
    return PlainAddress(place.address, references.unicode);
}

bool References::LooksLike(const References& other) const {
    return unicode == other.unicode && size() == other.size() &&
           std::all_of(begin(), end(), [&](const auto& definition) { return other.contains(definition.first); });
}

References FindReferences(std::string_view document) {
    References found;
    const Pos last = document.rfind("]:");
    if (last == npos) return found;
    std::string joined, styles;
    const auto finish = [&] {
        SkipDefinitions(joined, &found);
        joined.clear();
    };
    const auto lineAt = [&](Pos p) {
        const Pos end = document.find_first_of("\r\n", p);
        if (end == npos) return document.substr(p);
        return document.substr(p, end - p + (document.substr(end, 2) == "\r\n" ? 2 : 1));
    };
    int state = 0, number = 0;
    for (Pos p = 0; p < document.size() && (p <= last || !joined.empty()); ++number) {
        const auto text = lineAt(p);
        p += text.size();
        Body body;
        const int above = state;
        state = StyleBlock(text, number, above, false, styles, lineAt(p), {}, body);
        if (body.underline && OnlyDefinitions(joined)) state = StyleBlock(text, number, above, false, styles, lineAt(p), {}, body = {}, false);
        if (!body.text || !LineInParagraph(state)) finish();
        if (!body.text || (joined.empty() && (LineInParagraph(state) || text[body.begin] != '['))) continue;
        if (!joined.empty()) joined += '\n';
        joined.append(text.substr(body.begin, body.end - body.begin));
    }
    finish();
    return found;
}

}  // namespace markdown

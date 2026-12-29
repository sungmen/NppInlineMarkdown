// SPDX-License-Identifier: GPL-3.0-or-later
#include "markdown/heading.h"

#include <utility>

#include "common/ascii.h"
#include "markdown/block.h"
#include "markdown/entity.h"
#include "markdown/html.h"
#include "markdown/paragraph.h"
#include "markdown/text.h"

namespace markdown::heading {

using common::ascii::IsBlank;

int StyleHeading(text::Line& line, std::string_view full, Pos b, Pos e) {
    const auto s = full.substr(0, e);
    if (b >= e || s[b] != '#') return 0;
    const Pos level = line.RunLength(b, e);
    if (level > 6 || (b + level != e && !IsBlank(s[b + level]))) return 0;
    const int text = Heading1 + static_cast<int>(level) - 1;
    const int icon = HeadingIcon1 + static_cast<int>(level) - 1, space = HeadingSpace1 + static_cast<int>(level) - 1;
    line.Fill(b, full.size(), text);
    line.Mark(b, b + level, icon, line.ShowsAny(), text);
    Pos begin = b + level;
    while (begin < e && IsBlank(s[begin])) ++begin;
    line.Mark(b + level, begin, space, line.ShowsAny(), text);
    // A closing run of '#' after a space is not part of the heading.
    Pos end = e;
    while (end > begin && IsBlank(s[end - 1])) --end;
    Pos close = end;
    while (close > begin && s[close - 1] == '#') --close;
    if (close < end && IsBlank(s[close - 1])) {
        while (close > begin && IsBlank(s[close - 1])) --close;
        line.Mark(close, end, Hidden, line.ShowsAny(), text);
        end = close;
    }
    line.Inline(begin, end, text);
    return static_cast<int>(level);
}

std::vector<HeadingText> FindHeadings(const Source& source, const References& references) {
    std::vector<HeadingText> found;
    if (source.count <= 0) return found;
    bool above = false;  // whether the line above is a heading
    paragraph::StyleLines(source, 0, source.count - 1, [](int) { return false; }, references, [&](int number, const std::string& styles, int state) {
        const std::string line = source.line(number);
        std::string text;
        bool heading = false, code = false;
        for (Pos p = 0; p < line.size() && p < styles.size(); ++p) {
            const int style = static_cast<unsigned char>(styles[p]);
            const entity::Entity* entity = entity::EntityOf(style);
            const int look = entity ? entity->base : style;
            if (look >= Heading1 && look < Callout1) heading = true;
            // The marks of inline code are the only '`' that are hidden.
            if (line[p] == '`' && style == Hidden && (p == 0 || line[p - 1] != '`' || styles[p - 1] != styles[p])) code = !code;
            if (look < Heading1 || look >= HeadingIcon1 || line[p] == '\r' || line[p] == '\n') continue;
            if (const Pos tag = line[p] == '<' && !code ? html::TagEnd(line, p) : npos; tag != npos) p = tag - 1;
            else if (entity) text += entity->glyph;
            else text += line[p];
        }
        const Pos begin = text.find_first_not_of(" \t");
        text = begin == npos ? "" : text.substr(begin, text.find_last_not_of(" \t") - begin + 1);
        // An underlined heading can have several lines.
        if (heading && above && (state & Paragraph) && (state >> LineCountShift & LineCountMax)) found.back().text += ' ' + text;
        else if (heading) found.push_back({number, text});
        above = heading;
    });
    return found;
}

int SetextLevel(std::string_view s) {
    Pos b = 0, e = s.size();
    while (e > b && (IsBlank(s[e - 1]) || s[e - 1] == '\r' || s[e - 1] == '\n')) --e;
    while (b < e && IsBlank(s[b])) ++b;
    if (b == e || (s[b] != '=' && s[b] != '-')) return 0;
    for (Pos p = b; p < e; ++p)
        if (s[p] != s[b]) return 0;
    return s[b] == '=' ? 1 : 2;
}

int UnderlineBelow(const Source& source, int line) {
    int state = source.state(line);
    if (!(state & Paragraph)) return -1;
    for (++line; line < source.count; ++line) {
        const int above = std::exchange(state, source.state(line));
        if ((state & Paragraph) && LineInParagraph(state) == LineInParagraph(above) + 1) continue;
        // Below a paragraph with only reference definitions, the line is text.
        if (state & Paragraph) return -1;
        std::string styles;
        block::Body body;
        block::StyleBlock(source.line(line), line, above, false, styles, {}, {}, body);
        return body.underline ? line : -1;
    }
    return -1;
}

}  // namespace markdown::heading

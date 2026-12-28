// SPDX-License-Identifier: GPL-3.0-or-later
#include "markdown/image.h"

#include <algorithm>
#include <iterator>
#include <utility>

#include "common/ascii.h"
#include "markdown/block.h"
#include "markdown/link.h"
#include "markdown/text.h"

namespace markdown::image {

using common::ascii::IsBlank, common::ascii::IsPunct;

namespace {

constexpr int kMaxLines = 200;

struct Found {
    int column = 0;
    std::vector<Image> images;  // none if the line has anything else
    bool lineBreak = false;     // whether it ends with one
};

// Whether the line continues the paragraph of the line above it
bool Continues(const Source& source, int line) {
    return line > 0 && line < source.count && (source.state(line - 1) & Paragraph) && (source.state(line) >> LineCountShift & LineCountMax);
}

// The text between the brackets of an image that starts at p
std::string TextOf(std::string_view s, Pos p, Pos end) {
    std::string text;
    int depth = 0;
    for (p += 2; p < end; ++p) {
        if (s[p] == '\\' && p + 1 < end && IsPunct(s[p + 1])) ++p;
        else if (s[p] == '[') ++depth;
        else if (s[p] == ']' && depth-- == 0) break;
        text += s[p];
    }
    return text;
}

// The images of one line
Found FindInLine(const Source& source, int line, const References& references) {
    const std::string text = source.line(line);
    if (text.find("![") == npos) return {};
    block::Body body;
    std::string styles;
    block::StyleBlock(text, line, line ? source.state(line - 1) : 0, false, styles, line + 1 < source.count ? source.line(line + 1) : "", references, body);
    const int state = source.state(line);
    if (!body.text || HeadingLevel(state)) return {};
    const auto s = std::string_view(text).substr(body.begin, body.end - body.begin);
    Pos end = s.find_last_not_of(" \t\r\n") + 1;
    Found found;
    found.lineBreak = s.substr(end).starts_with("  ");
    if (end && s[end - 1] == '\\' && Continues(source, line + 1)) {
        found.lineBreak = true;
        --end;
    }
    link::Links links;
    styles.assign(s.size(), static_cast<char>(Text));
    text::Line(s, false, styles, references, &links).Inline(0, s.size());
    const auto linkAt = [&](Pos p) {
        const auto it = std::find_if(links.begin(), links.end(), [&](const link::LinkSpan& l) { return l.kind == link::LinkSpan::Address && l.begin == p; });
        return it == links.end() ? nullptr : &*it;
    };
    const link::LinkSpan* around = nullptr;
    bool space = false;
    for (Pos p = 0; p < end;) {
        const link::LinkSpan* const link = linkAt(p);
        if (IsBlank(s[p])) {
            space = true;
            ++p;
        } else if (link && s.substr(p, 2) == "![") {
            found.images.push_back({line, static_cast<int>(body.begin + p), link::PlainAddress(link->address, references.unicode), TextOf(s, p, link->end), space, false});
            space = false;
            p = link->end;
        } else if (link && s[p] == '[' && !around) {
            around = link;
            ++p;
        } else if (around && s[p] == ']') {
            p = std::exchange(around, nullptr)->end;
        } else {
            return {};
        }
    }
    found.column = static_cast<int>(body.begin);
    return found;
}

}  // namespace

ImageLines FindImages(const Source& source, int line, const References& references) {
    std::vector<Found> lines{FindInLine(source, line, references)};
    if (lines[0].images.empty()) return {};
    ImageLines block{.first = line, .last = line};
    while (block.last - block.first < kMaxLines && Continues(source, block.first)) {
        Found above = FindInLine(source, block.first - 1, references);
        if (above.images.empty()) break;
        lines.insert(lines.begin(), std::move(above));
        --block.first;
    }
    while (block.last - block.first < kMaxLines && Continues(source, block.last + 1)) {
        Found below = FindInLine(source, block.last + 1, references);
        if (below.images.empty()) break;
        lines.push_back(std::move(below));
        ++block.last;
    }
    bool newRow = false;
    for (Found& found : lines) {
        found.images[0].space = true;  // the end of the line above
        found.images[0].newRow = newRow;
        newRow = found.lineBreak;
        block.columns.push_back(found.column);
        std::move(found.images.begin(), found.images.end(), std::back_inserter(block.images));
    }
    return block;
}

}  // namespace markdown::image

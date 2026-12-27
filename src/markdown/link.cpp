// SPDX-License-Identifier: GPL-3.0-or-later
#include "markdown/link.h"

#include "common/ascii.h"
#include "markdown/entity.h"
#include "markdown/marks.h"

namespace markdown::link {

using common::ascii::IsBlank, common::ascii::IsPunct, common::ascii::IsWhite;

namespace {

Pos SkipWhite(std::string_view s, Pos p) {
    while (p < s.size() && IsWhite(s[p])) ++p;
    return p;
}

// End of the address starting at p, or npos
Pos AddressEnd(std::string_view s, Pos p) {
    if (p < s.size() && s[p] == '<') {
        for (++p; p < s.size() && s[p] != '>'; ++p) {
            if (s[p] == '<' || s[p] == '\n') return npos;
            if (s[p] == '\\' && p + 1 < s.size() && IsPunct(s[p + 1])) ++p;
        }
        return p < s.size() ? p + 1 : npos;
    }
    int depth = 0;
    for (; p < s.size() && !IsWhite(s[p]); ++p) {
        if (s[p] == '\\' && p + 1 < s.size() && IsPunct(s[p + 1])) ++p;
        else if (s[p] == '(') ++depth;
        else if (s[p] == ')' && depth-- == 0) return p;
    }
    return depth > 0 ? npos : p;
}

// End of the title starting at p, or npos
Pos TitleEnd(std::string_view s, Pos p) {
    if (p >= s.size() || (s[p] != '"' && s[p] != '\'' && s[p] != '(')) return npos;
    const char open = s[p], close = open == '(' ? ')' : open;
    for (++p; p < s.size(); ++p) {
        if (s[p] == close) return p + 1;
        if (s[p] == '\\') ++p;
        else if (open == '(' && s[p] == '(') return npos;
    }
    return npos;
}

}  // namespace

Pos LabelEnd(std::string_view s, Pos p) {
    if (p >= s.size() || s[p] != '[') return npos;
    for (Pos q = p + 1; q < s.size() && q - p <= kMaxLabel + 1; ++q) {
        if (s[q] == ']') return q + 1;
        if (s[q] == '[') return npos;
        if (s[q] == '\\' && q + 1 < s.size() && IsPunct(s[q + 1])) ++q;
    }
    return npos;
}

std::string NormalizeLabel(std::string_view label) {
    std::string out;
    for (const char c : label) {
        if (!IsWhite(c)) out += common::ascii::Lower(c);
        else if (!out.empty() && out.back() != ' ') out += ' ';
    }
    if (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

Pos TargetEnd(std::string_view s, Pos p, std::string_view& address) {
    if (p >= s.size() || s[p] != '(') return npos;
    const Pos begin = SkipWhite(s, p + 1);
    Pos q = AddressEnd(s, begin);
    if (q == npos) return npos;
    address = s.substr(begin, q - begin);
    const Pos title = SkipWhite(s, q);
    if (title > q)
        if (const Pos end = TitleEnd(s, title); end != npos) q = end;
    q = SkipWhite(s, q);
    return q < s.size() && s[q] == ')' ? q + 1 : npos;
}

Pos DefinitionEnd(std::string_view s, Pos p, std::string& label, std::string_view& address) {
    const Pos close = LabelEnd(s, p);
    if (close == npos || close >= s.size() || s[close] != ':' || marks::Footnote(s.substr(p))) return npos;
    label = NormalizeLabel(s.substr(p + 1, close - p - 2));
    if (label.empty()) return npos;
    const Pos begin = SkipWhite(s, close + 1);
    const Pos end = AddressEnd(s, begin);
    if (end == npos || end == begin || (end < s.size() && !IsWhite(s[end]))) return npos;
    address = s.substr(begin, end - begin);
    const auto lineEnd = [&](Pos q) {
        while (q < s.size() && IsBlank(s[q])) ++q;
        return q == s.size() || s[q] == '\n' ? q : npos;
    };
    if (const Pos title = SkipWhite(s, end); title > end)
        if (const Pos titleEnd = TitleEnd(s, title); titleEnd != npos)
            if (const Pos done = lineEnd(titleEnd); done != npos) return done;
    return lineEnd(end);  // without a title, or the next line is not one
}

std::string PlainAddress(std::string_view address, bool unicode) {
    if (address.size() >= 2 && address.front() == '<') address = address.substr(1, address.size() - 2);
    std::string out, glyph;
    for (Pos p = 0; p < address.size(); ++p) {
        if (address[p] == '\\' && p + 1 < address.size() && IsPunct(address[p + 1])) {
            out += address[++p];
        } else if (const Pos end = address[p] == '&' ? entity::EntityEnd(address, p, address.size(), unicode, glyph) : npos; end != npos) {
            out += glyph;
            p = end - 1;
        } else {
            out += address[p];
        }
    }
    return out;
}

Pos SkipDefinitions(std::string_view paragraph, References* found) {
    std::string label;
    std::string_view address;
    Pos p = 0;
    while (p < paragraph.size()) {
        const Pos end = DefinitionEnd(paragraph, p, label, address);
        if (end == npos) break;
        if (found) found->try_emplace(label, address);  // the first one counts
        p = std::min(end + 1, paragraph.size());
    }
    return p;
}

bool OnlyDefinitions(std::string_view paragraph) { return !paragraph.empty() && SkipDefinitions(paragraph) == paragraph.size(); }

}  // namespace markdown::link

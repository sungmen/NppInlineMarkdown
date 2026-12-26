// SPDX-License-Identifier: GPL-3.0-or-later
// The parts of links: addresses, titles, labels and reference definitions
#include "markdown_internal.h"

namespace markdown {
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
        if (!IsWhite(c)) out += c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
        else if (!out.empty() && out.back() != ' ') out += ' ';
    }
    if (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

Pos TargetEnd(std::string_view s, Pos p) {
    if (p >= s.size() || s[p] != '(') return npos;
    const Pos address = SkipWhite(s, p + 1);
    Pos q = AddressEnd(s, address);
    if (q == npos) return npos;
    const Pos title = SkipWhite(s, q);
    if (title > q)
        if (const Pos end = TitleEnd(s, title); end != npos) q = end;
    q = SkipWhite(s, q);
    return q < s.size() && s[q] == ')' ? q + 1 : npos;
}

Pos DefinitionEnd(std::string_view s, Pos p, std::string& label) {
    const Pos close = LabelEnd(s, p);
    if (close == npos || close >= s.size() || s[close] != ':' || s[p + 1] == '^') return npos;  // [^1]: is a footnote
    label = NormalizeLabel(s.substr(p + 1, close - p - 2));
    if (label.empty()) return npos;
    const Pos address = SkipWhite(s, close + 1);
    const Pos end = AddressEnd(s, address);
    if (end == npos || end == address || (end < s.size() && !IsWhite(s[end]))) return npos;
    const auto lineEnd = [&](Pos q) {
        while (q < s.size() && IsSpace(s[q])) ++q;
        return q == s.size() || s[q] == '\n' ? q : npos;
    };
    if (const Pos title = SkipWhite(s, end); title > end)
        if (const Pos titleEnd = TitleEnd(s, title); titleEnd != npos)
            if (const Pos done = lineEnd(titleEnd); done != npos) return done;
    return lineEnd(end);  // without a title, or the next line is not one
}

Pos SkipDefinitions(std::string_view paragraph, References* found) {
    std::string label;
    Pos p = 0;
    while (p < paragraph.size()) {
        const Pos end = DefinitionEnd(paragraph, p, label);
        if (end == npos) break;
        if (found) found->insert(label);
        p = std::min(end + 1, paragraph.size());
    }
    return p;
}

}  // namespace markdown

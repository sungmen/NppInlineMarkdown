// SPDX-License-Identifier: GPL-3.0-or-later
#include "table.h"

#include <algorithm>
#include <string>

namespace table {
namespace row {

constexpr size_t npos = std::string_view::npos;

bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

// As in GFM, a '\' right before a '|' is the only thing that keeps it from separating cells. Inline code does not.
std::vector<size_t> Bars(std::string_view s) {
    std::vector<size_t> bars;
    for (size_t p = 0; p < s.size(); ++p)
        if (s[p] == '|' && (p == 0 || s[p - 1] != '\\')) bars.push_back(p);
    return bars;
}

bool IsDigit(char c) { return c >= '0' && c <= '9'; }
bool IsLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
size_t Run(std::string_view s, char c) { return std::min(s.find_first_not_of(c), s.size()); }

std::string_view Trim(std::string_view s) {
    while (!s.empty() && IsSpace(s.back())) s.remove_suffix(1);
    while (!s.empty() && IsSpace(s.front())) s.remove_prefix(1);
    return s;
}

// Length of a list marker, or 0
size_t Marker(std::string_view s) {
    size_t n = 0;
    if (!s.empty() && (s[0] == '-' || s[0] == '*' || s[0] == '+')) {
        n = 1;
    } else {
        while (n < s.size() && n < 9 && IsDigit(s[n])) ++n;
        if (n == 0 || n == s.size() || (s[n] != '.' && s[n] != ')')) return 0;
        ++n;
    }
    return n == s.size() || IsSpace(s[n]) ? n : 0;
}

bool IsHorizontalRule(std::string_view s) {
    if (s.empty() || (s[0] != '-' && s[0] != '*' && s[0] != '_')) return false;
    const auto marks = std::count(s.begin(), s.end(), s[0]);
    return marks >= 3 && std::all_of(s.begin(), s.end(), [&](char c) { return c == s[0] || IsSpace(c); });
}

// Start conditions of an HTML block in CommonMark
bool IsHtml(std::string_view s) {
    if (s.size() < 2 || s[0] != '<') return false;
    if (s[1] == '?' || s.starts_with("<!--") || s.starts_with("<![CDATA[") || (s[1] == '!' && s.size() > 2 && IsLetter(s[2])))
        return true;
    const bool closing = s[1] == '/';
    std::string name = " ";
    size_t p = closing ? 2 : 1;
    if (p == s.size() || !IsLetter(s[p])) return false;
    for (; p < s.size() && (IsLetter(s[p]) || IsDigit(s[p]) || s[p] == '-'); ++p)
        name += static_cast<char>(s[p] >= 'A' && s[p] <= 'Z' ? s[p] + 32 : s[p]);
    name += ' ';
    const bool slash = s.substr(p).starts_with("/>");
    if (p < s.size() && !IsSpace(s[p]) && s[p] != '>' && !slash) return false;
    static constexpr std::string_view raw = " script pre style textarea ", block =
        " address article aside base basefont blockquote body caption center col colgroup dd details dialog dir div dl dt "
        "fieldset figcaption figure footer form frame frameset h1 h2 h3 h4 h5 h6 head header hr html iframe legend li link "
        "main menu menuitem nav noframes ol optgroup option p param search section source summary table tbody td tfoot th "
        "thead title tr track ul ";
    if (block.find(name) != npos || (!closing && !slash && raw.find(name) != npos)) return true;
    // Any other tag starts a block only if it is alone on the line.
    char quote = 0;
    for (; p < s.size(); ++p) {
        if (quote) quote = s[p] == quote ? '\0' : quote;
        else if (s[p] == '"' || s[p] == '\'') quote = s[p];
        else if (s[p] == '>') return p + 1 == s.size();
    }
    return false;
}

}  // namespace row

size_t Indent(std::string_view line) {
    size_t columns = 0;
    for (const char c : line) {
        if (c == ' ') ++columns;
        else if (c == '\t') columns += 4 - columns % 4;
        else break;
    }
    return columns;
}

bool IsBlank(std::string_view line) { return row::Trim(line).empty(); }

size_t ListContent(std::string_view line) {
    const auto s = row::Trim(line);
    const size_t marker = row::Marker(s);
    if (marker == 0 || row::IsHorizontalRule(s)) return row::npos;
    const size_t begin = Indent(line) + marker, spaces = Indent(s.substr(marker));
    return begin + (spaces >= 1 && spaces <= 4 ? spaces : 1);
}

bool IsRow(std::string_view line) {
    const auto s = row::Trim(line);
    if (s.empty() || s == "|" || s[0] == '>') return false;
    if (const size_t n = row::Run(s, '#'); n >= 1 && n <= 6 && (n == s.size() || row::IsSpace(s[n]))) return false;
    if (const size_t n = row::Run(s, '`'); n >= 3 && s.find('`', n) == row::npos) return false;
    return row::Run(s, '~') < 3 && !row::IsHorizontalRule(s) && !row::Marker(s) && !row::IsHtml(s);
}

bool IsRowAt(std::string_view line, size_t content) {
    const size_t indent = Indent(line);
    return indent >= content && indent < content + 4 && IsRow(line);
}

std::vector<Cell> Split(std::string_view line) {
    size_t b = 0, e = line.size();
    while (e > b && row::IsSpace(line[e - 1])) --e;
    while (b < e && row::IsSpace(line[b])) ++b;
    std::vector<Cell> cells;
    if (b == e) return cells;

    const auto add = [&](size_t from, size_t to) {
        Cell c{from, to, from, to};
        while (c.begin < c.end && row::IsSpace(line[c.begin])) ++c.begin;
        while (c.end > c.begin && row::IsSpace(line[c.end - 1])) --c.end;
        cells.push_back(c);
    };
    size_t from = b;
    for (const size_t bar : row::Bars(line)) {
        if (bar > b) add(from, bar);  // a '|' at the very start is the opening mark
        from = bar + 1;
    }
    if (from < e) add(from, e);
    return cells;
}

bool ParseDelimiter(std::string_view line, std::vector<Align>& aligns) {
    aligns.clear();
    if (line.find_first_of("|:") == row::npos) return false;  // a line under a paragraph makes a heading
    for (const Cell& c : Split(line)) {
        auto s = line.substr(c.begin, c.end - c.begin);
        const bool left = !s.empty() && s.front() == ':';
        if (left) s.remove_prefix(1);
        const bool right = !s.empty() && s.back() == ':';
        if (right) s.remove_suffix(1);
        if (s.empty() || s.find_first_not_of('-') != row::npos) return false;
        aligns.push_back(right ? (left ? Align::Center : Align::Right) : Align::Left);
    }
    return !aligns.empty();
}

size_t ClosingBar(std::string_view line) {
    size_t e = line.size();
    while (e > 0 && row::IsSpace(line[e - 1])) --e;
    const auto bars = row::Bars(line);
    // A line with only the opening '|' has no closing mark.
    return bars.size() > 1 && bars.back() + 1 == e ? bars.back() : row::npos;
}

}  // namespace table

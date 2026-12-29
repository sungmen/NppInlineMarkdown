// SPDX-License-Identifier: GPL-3.0-or-later
#include "markdown/table.h"

#include <algorithm>

#include "common/ascii.h"
#include "markdown/html.h"
#include "markdown/marks.h"
#include "markdown/text.h"

namespace markdown::table {

using common::ascii::IsBlank;

namespace {

// As in GFM, a '\' right before a '|' is the only thing that keeps it from separating cells. Inline code does not.
std::vector<size_t> Bars(std::string_view s) {
    std::vector<size_t> bars;
    for (size_t p = 0; p < s.size(); ++p)
        if (s[p] == '|' && (p == 0 || s[p - 1] != '\\')) bars.push_back(p);
    return bars;
}

size_t Run(std::string_view s, char c) { return std::min(s.find_first_not_of(c), s.size()); }

std::string_view Trim(std::string_view s) {
    while (!s.empty() && common::ascii::IsSpace(s.back())) s.remove_suffix(1);
    while (!s.empty() && common::ascii::IsSpace(s.front())) s.remove_prefix(1);
    return s;
}

}  // namespace

bool IsRow(std::string_view line) {
    const auto s = Trim(line);
    if (s.empty() || s == "|" || s[0] == '>') return false;
    if (const size_t n = Run(s, '#'); n >= 1 && n <= 6 && (n == s.size() || common::ascii::IsSpace(s[n]))) return false;
    if (const size_t n = Run(s, '`'); n >= 3 && s.find('`', n) == npos) return false;
    return Run(s, '~') < 3 && !marks::IsHorizontalRule(s) && !marks::ListItem(s) && !marks::Footnote(s) && !html::BlockStart(s);
}

bool IsRowAt(std::string_view line, size_t content) {
    const size_t indent = marks::Indent(line);
    return indent >= content && indent < content + 4 && IsRow(line);
}

std::vector<Cell> Split(std::string_view line) {
    size_t b = 0, e = line.size();
    while (e > b && common::ascii::IsSpace(line[e - 1])) --e;
    while (b < e && common::ascii::IsSpace(line[b])) ++b;
    std::vector<Cell> cells;
    if (b == e) return cells;

    const auto add = [&](size_t from, size_t to) {
        Cell c{from, to, from, to};
        while (c.begin < c.end && common::ascii::IsSpace(line[c.begin])) ++c.begin;
        while (c.end > c.begin && common::ascii::IsSpace(line[c.end - 1])) --c.end;
        cells.push_back(c);
    };
    size_t from = b;
    for (const size_t bar : Bars(line)) {
        if (bar > b) add(from, bar);  // a '|' at the very start is the opening mark
        from = bar + 1;
    }
    if (from < e) add(from, e);
    return cells;
}

bool ParseDelimiter(std::string_view line, std::vector<Align>& aligns) {
    aligns.clear();
    if (line.find_first_of("|:") == npos) return false;  // a line under a paragraph makes a heading
    for (const Cell& c : Split(line)) {
        auto s = line.substr(c.begin, c.end - c.begin);
        const bool left = !s.empty() && s.front() == ':';
        if (left) s.remove_prefix(1);
        const bool right = !s.empty() && s.back() == ':';
        if (right) s.remove_suffix(1);
        if (s.empty() || s.find_first_not_of('-') != npos) return false;
        aligns.push_back(right ? (left ? Align::Center : Align::Right) : Align::Left);
    }
    return !aligns.empty();
}

size_t ClosingBar(std::string_view line) {
    size_t e = line.size();
    while (e > 0 && common::ascii::IsSpace(line[e - 1])) --e;
    const auto bars = Bars(line);
    // A line with only the opening '|' has no closing mark.
    return bars.size() > 1 && bars.back() + 1 == e ? bars.back() : npos;
}

size_t TableBegin(std::string_view s, int state) {
    int quotes = state >> QuoteShift & QuoteMax;
    Pos p = 0;
    for (;;) {
        while (p < s.size() && IsBlank(s[p])) ++p;
        if (p < s.size() && s[p] == '>' && quotes-- > 0) {
            ++p;
            continue;
        }
        Pos marker = p < s.size() && (state & TableHeader) && !marks::IsHorizontalRule(s.substr(p)) ? marks::ListItem(s.substr(p)) : 0;
        if (!marker && (state & TableHeader)) marker = marks::Footnote(s.substr(p));
        if (!marker) return p;
        p += marker;
    }
}

void StyleTable(text::Line& line, std::string_view s, Pos b, Pos e) {
    Pos last = e;
    while (last > b && IsBlank(s[last - 1])) --last;
    const auto row = s.substr(b, last - b);
    const bool delimiter = row.find('-') != npos && row.find_first_not_of("|-: \t") == npos;

    const bool shown = line.ShowsBlock();
    // A run of the same style is merged into one character, so alternate between A and B.
    if (delimiter) {
        for (Pos p = b; p < last; ++p) {
            int style = (p - b) % 2 ? TableLineA : TableLineB;
            if (s[p] == '|') style = p == b ? TableLeft : p + 1 == last ? TableRight : TableCross;
            else if (s[p] == ':') style = TableAlign;
            line.Mark(p, p + 1, style, shown);
        }
        return;
    }
    // Hiding marks inside cells would misalign the columns, so only dim them.
    text::Line cells = line.AsRaw();
    int bars = 0;
    Pos cell = b;
    for (Pos p = b; p <= last; ++p) {
        if (p < last && (s[p] != '|' || (p > b && s[p - 1] == '\\'))) continue;
        if (cell < p) cells.Inline(cell, p);
        if (p < last) line.Mark(p, p + 1, bars++ % 2 ? TableBarA : TableBarB, shown);
        cell = p + 1;
    }
}

}  // namespace markdown::table

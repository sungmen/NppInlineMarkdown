// SPDX-License-Identifier: GPL-3.0-or-later
// Source lines of tables
#include "markdown_internal.h"

namespace markdown {

void StyleTable(Line& line, std::string_view s, Pos b, Pos e) {
    Pos last = e;
    while (last > b && IsSpace(s[last - 1])) --last;
    const auto row = s.substr(b, last - b);
    const bool delimiter = row.find('-') != npos && row.find_first_not_of("|-: \t") == npos;

    const bool shown = line.ShowsAny();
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
    Line cells = line.AsRaw();
    int bars = 0;
    Pos cell = b;
    for (Pos p = b; p <= last; ++p) {
        if (p < last && (s[p] != '|' || (p > b && s[p - 1] == '\\'))) continue;
        if (cell < p) cells.Inline(cell, p);
        if (p < last) line.Mark(p, p + 1, bars++ % 2 ? TableBarA : TableBarB, shown);
        cell = p + 1;
    }
}

}  // namespace markdown

// SPDX-License-Identifier: GPL-3.0-or-later
// Headings
#include "markdown_internal.h"

namespace markdown {

int StyleHeading(Line& line, std::string_view full, Pos b, Pos e) {
    const auto s = full.substr(0, e);
    if (b >= e || s[b] != '#') return 0;
    const Pos level = line.RunLength(b, e);
    if (level > 6 || (b + level != e && !IsSpace(s[b + level]))) return 0;
    const int text = Heading1 + static_cast<int>(level) - 1;
    const int icon = HeadingIcon1 + static_cast<int>(level) - 1;
    line.Fill(b, full.size(), text);
    line.Mark(b, b + level, icon, text);
    // A closing run of '#' after a space is not part of the heading.
    Pos end = e;
    while (end > b + level && IsSpace(s[end - 1])) --end;
    Pos close = end;
    while (close > b + level && s[close - 1] == '#') --close;
    if (close < end && IsSpace(s[close - 1])) {
        while (close > b + level && IsSpace(s[close - 1])) --close;
        line.Mark(close, end, Hidden, text);
        end = close;
    }
    line.Inline(b + level, end, text);
    return static_cast<int>(level);
}

int SetextLevel(std::string_view s) {
    Pos b = 0, e = s.size();
    while (e > b && (IsSpace(s[e - 1]) || s[e - 1] == '\r' || s[e - 1] == '\n')) --e;
    while (b < e && IsSpace(s[b])) ++b;
    if (b == e || (s[b] != '=' && s[b] != '-')) return 0;
    for (Pos p = b; p < e; ++p)
        if (s[p] != s[b]) return 0;
    return s[b] == '=' ? 1 : 2;
}

}  // namespace markdown

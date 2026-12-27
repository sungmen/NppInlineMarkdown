// SPDX-License-Identifier: GPL-3.0-or-later
#include "marks.h"

#include "ascii.h"

namespace marks {

size_t Indent(std::string_view line) {
    size_t columns = 0;
    for (const char c : line) {
        if (c == ' ') ++columns;
        else if (c == '\t') columns += 4 - columns % 4;
        else break;
    }
    return columns;
}

size_t ListItem(std::string_view s) {
    size_t n = 0;
    if (!s.empty() && (s[0] == '-' || s[0] == '*' || s[0] == '+')) {
        n = 1;
    } else {
        while (n < s.size() && n < 9 && ascii::IsDigit(s[n])) ++n;
        if (n == 0 || n == s.size() || (s[n] != '.' && s[n] != ')')) return 0;
        ++n;
    }
    return n == s.size() || ascii::IsSpace(s[n]) ? n : 0;
}

size_t Footnote(std::string_view s) {
    if (!s.starts_with("[^")) return 0;
    const size_t end = s.find_first_of("] \t\r\n", 2);
    return end != std::string_view::npos && end > 2 && s.substr(end, 2) == "]:" ? end + 2 : 0;
}

bool IsHorizontalRule(std::string_view s) {
    char mark = 0;
    int count = 0;
    for (const char c : s) {
        if (ascii::IsSpace(c)) continue;
        if ((c != '-' && c != '*' && c != '_') || (mark && c != mark)) return false;
        mark = c;
        ++count;
    }
    return count >= 3;
}

}  // namespace marks

// SPDX-License-Identifier: GPL-3.0-or-later
// Kinds of ASCII characters, whatever the locale is
#pragma once
#include <string>
#include <string_view>

namespace common::ascii {

// Any space, also at the end of a line
inline bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
// Spaces in a line, and spaces in the lines of a paragraph that are joined with '\n'
inline bool IsBlank(char c) { return c == ' ' || c == '\t'; }
inline bool IsWhite(char c) { return IsBlank(c) || c == '\n'; }
// What CommonMark calls ASCII punctuation
inline bool IsPunct(char c) { return (c >= '!' && c <= '/') || (c >= ':' && c <= '@') || (c >= '[' && c <= '`') || (c >= '{' && c <= '~'); }
inline bool IsDigit(char c) { return c >= '0' && c <= '9'; }
inline bool IsLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
inline bool IsAlnum(char c) { return IsLetter(c) || IsDigit(c); }

// Value of a hexadecimal digit, or -1
inline int HexDigit(char c) {
    return IsDigit(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

// Only A to Z are changed.
inline char Lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }
inline std::string Lower(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = Lower(c);
    return out;
}

}  // namespace common::ascii

// SPDX-License-Identifier: GPL-3.0-or-later
// Character references such as &amp; and &#169;. Each pair of a character and the style around it gets a style of its own.
#include <algorithm>
#include <iterator>

#include "markdown_internal.h"

namespace markdown {
namespace {

struct Named {
    std::string_view name;
    char32_t character;  // 0 if it stands for two characters
};
constexpr Named kNamed[] = {
#include "entities.inc"
};

constexpr size_t kMaxEntities = 255 - StyleEnd;
std::vector<Entity> g_entities;

std::string Utf8(char32_t c) {
    const auto byte = [](char32_t v) { return static_cast<char>(static_cast<unsigned char>(v)); };
    if (c < 0x80) return {byte(c)};
    if (c < 0x800) return {byte(0xC0 | c >> 6), byte(0x80 | (c & 0x3F))};
    if (c < 0x10000) return {byte(0xE0 | c >> 12), byte(0x80 | (c >> 6 & 0x3F)), byte(0x80 | (c & 0x3F))};
    return {byte(0xF0 | c >> 18), byte(0x80 | (c >> 12 & 0x3F)), byte(0x80 | (c >> 6 & 0x3F)), byte(0x80 | (c & 0x3F))};
}

// The character of the text between '&' and ';', or 0
char32_t Decode(std::string_view name) {
    if (name.empty()) return 0;
    if (name[0] != '#') {
        const auto found = std::lower_bound(std::begin(kNamed), std::end(kNamed), name, [](const Named& n, std::string_view s) { return n.name < s; });
        return found != std::end(kNamed) && found->name == name ? found->character : 0;
    }
    const bool hex = name.size() > 1 && (name[1] == 'x' || name[1] == 'X');
    const auto digits = name.substr(hex ? 2 : 1);
    if (digits.empty() || digits.size() > (hex ? 6u : 7u)) return 0;
    char32_t value = 0;
    for (const char c : digits) {
        const int digit = c >= '0' && c <= '9' ? c - '0' : hex && c >= 'a' && c <= 'f' ? c - 'a' + 10 : hex && c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (digit < 0) return 0;
        value = value * (hex ? 16 : 10) + static_cast<char32_t>(digit);
    }
    if (value == 0 || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF)) return 0xFFFD;
    return value;
}

}  // namespace

const std::vector<Entity>& Entities() { return g_entities; }

const Entity* EntityOf(int style) {
    const auto index = static_cast<size_t>(style - StyleEnd);
    return style >= StyleEnd && index < g_entities.size() ? &g_entities[index] : nullptr;
}

int EntityStyle(int base, const std::string& glyph) {
    const auto found = std::find_if(g_entities.begin(), g_entities.end(), [&](const Entity& x) { return x.base == base && x.glyph == glyph; });
    const auto index = static_cast<size_t>(found - g_entities.begin());
    if (found == g_entities.end()) {
        if (index >= kMaxEntities) return 0;
        g_entities.push_back({base, glyph});
    }
    return StyleEnd + static_cast<int>(index);
}

Pos EntityEnd(std::string_view s, Pos p, Pos e, bool unicode, std::string& glyph) {
    constexpr Pos longest = 33;  // of the names, with the '&' and the ';'
    const Pos close = s.substr(0, std::min(e, p + longest)).find(';', p);
    if (close == npos) return npos;
    char32_t c = Decode(s.substr(p + 1, close - p - 1));
    if (c == '\t' || c == '\n' || c == '\r') c = ' ';
    // Control characters have no look of their own.
    if (c < 0x20 || (c >= 0x7F && c < 0xA0) || (!unicode && c >= 0x80)) return npos;
    glyph = Utf8(c);
    return close + 1;
}

}  // namespace markdown

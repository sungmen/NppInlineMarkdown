// SPDX-License-Identifier: GPL-3.0-or-later
#include "html.h"

#include <string>

namespace html {
namespace {

constexpr size_t npos = std::string_view::npos;

bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
bool IsLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool IsAlnum(char c) { return IsLetter(c) || (c >= '0' && c <= '9'); }

std::string Lower(std::string_view s) {
    std::string out(s);
    for (char& c : out)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    return out;
}

}  // namespace

std::string_view Closer(std::string_view s) {
    if (s.starts_with("<!--")) return "-->";
    if (s.starts_with("<?")) return "?>";
    if (s.starts_with("<![CDATA[")) return "]]>";
    return s.size() > 2 && s.starts_with("<!") && IsLetter(s[2]) ? ">" : "";
}

size_t TagEnd(std::string_view s, size_t p) {
    const auto at = [&](size_t q) { return q < s.size() ? s[q] : '\0'; };
    const auto skipSpaces = [&](size_t q) {
        while (IsSpace(at(q))) ++q;
        return q;
    };
    size_t q = p + 1;
    const bool closing = at(q) == '/';
    if (closing) ++q;
    if (at(p) != '<' || !IsLetter(at(q))) return npos;
    while (IsAlnum(at(q)) || at(q) == '-') ++q;
    if (closing) return at(q = skipSpaces(q)) == '>' ? q + 1 : npos;
    for (;;) {
        const size_t name = skipSpaces(q);
        if (at(name) == '>') return name + 1;
        if (at(name) == '/') return at(name + 1) == '>' ? name + 2 : npos;
        if (name == q || !(IsLetter(at(name)) || at(name) == '_' || at(name) == ':')) return npos;
        q = name;
        while (IsAlnum(at(q)) || (at(q) && std::string_view("_.:-").find(at(q)) != npos)) ++q;
        const size_t equals = skipSpaces(q);
        if (at(equals) != '=') continue;
        q = skipSpaces(equals + 1);
        if (at(q) == '"' || at(q) == '\'') {
            q = s.find(at(q), q + 1);
            if (q++ == npos) return npos;
        } else {
            const size_t value = q;
            while (q < s.size() && !IsSpace(s[q]) && std::string_view("\"'=<>`").find(s[q]) == npos) ++q;
            if (q == value) return npos;
        }
    }
}

Block BlockStart(std::string_view s) {
    while (!s.empty() && IsSpace(s.back())) s.remove_suffix(1);
    if (s.size() < 2 || s[0] != '<') return None;
    if (const auto closer = Closer(s); !closer.empty())
        return closer == "-->" ? Comment : closer == "?>" ? Instruction : closer == "]]>" ? CData : Declaration;
    const bool closing = s[1] == '/';
    const size_t begin = closing ? 2 : 1;
    size_t p = begin;
    while (p < s.size() && IsAlnum(s[p])) ++p;
    const std::string name = " " + Lower(s.substr(begin, p - begin)) + " ";
    const bool ends = p == s.size() || IsSpace(s[p]) || s[p] == '>';
    if (!closing && (name == " script " || name == " style ")) return ends ? Script : None;
    if (!closing && (name == " pre " || name == " textarea ")) return ends ? Preformatted : None;
    static constexpr std::string_view elements =
        " address article aside base basefont blockquote body caption center col colgroup dd details dialog dir div dl dt "
        "fieldset figcaption figure footer form frame frameset h1 h2 h3 h4 h5 h6 head header hr html iframe legend li link "
        "main menu menuitem nav noframes ol optgroup option p param search section source summary table tbody td tfoot th "
        "thead title tr track ul ";
    if (name.size() > 2 && (ends || s.substr(p).starts_with("/>")) && elements.find(name) != npos) return Element;
    // Any other tag starts a block only if it is complete and alone on the line.
    return TagEnd(s, 0) == s.size() ? Tag : None;
}

bool BlockEnds(Block kind, std::string_view line) {
    const auto has = [&](std::string_view s) { return line.find(s) != npos; };
    switch (kind) {
    case Script:
    case Preformatted: {
        const std::string lower = Lower(line);
        for (const char* tag : {"</script>", "</pre>", "</style>", "</textarea>"})
            if (lower.find(tag) != npos) return true;
        return false;
    }
    case Comment: return has("-->");
    case Instruction: return has("?>");
    case Declaration: return has(">");
    case CData: return has("]]>");
    default: return false;
    }
}

}  // namespace html

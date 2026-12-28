// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings/theme.h"

#include <algorithm>
#include <cstdlib>

#include "markdown/markdown.h"

namespace settings::theme {
namespace {

// A JSON parser that reads only what the settings need. Nested keys are joined with '.', and arrays are dropped.
class Json {
public:
    Json(std::string_view text, std::map<std::string, std::string>& out) : s_(text), out_(out) {}

    bool Parse() {
        if (s_.substr(0, 3) == "\xEF\xBB\xBF") p_ = 3;
        Space();
        if (p_ >= s_.size() || s_[p_] != '{' || !Value("", 0)) return false;
        Space();
        return p_ == s_.size();
    }

    // Range of the top-level "custom" value, and position of the '}' that closes the top-level object
    size_t customKey = std::string_view::npos, customBegin = 0, customEnd = 0, rootEnd = 0;

private:
    void Space() {
        while (p_ < s_.size() && (s_[p_] == ' ' || s_[p_] == '\t' || s_[p_] == '\r' || s_[p_] == '\n')) ++p_;
    }
    bool Eat(char c) {
        Space();
        if (p_ >= s_.size() || s_[p_] != c) return false;
        ++p_;
        return true;
    }

    bool Close(int depth) {
        if (!Eat('}')) return false;
        if (depth == 0) rootEnd = p_ - 1;
        return true;
    }

    bool Value(const std::string& key, int depth) {
        if (depth > 16) return false;
        Space();
        if (Eat('{')) {
            if (Close(depth)) return true;
            do {
                std::string name;
                Space();
                const size_t at = p_;
                if (!String(name) || !Eat(':')) return false;
                Space();
                const size_t begin = p_;
                if (!Value(key.empty() ? name : key + "." + name, depth + 1)) return false;
                if (depth == 0 && name == "custom") {
                    customKey = at;
                    customBegin = begin;
                    customEnd = p_;
                }
            } while (Eat(','));
            return Close(depth);
        }
        if (Eat('[')) {
            if (Eat(']')) return true;
            do {
                if (!Value("", depth + 1)) return false;
            } while (Eat(','));
            return Eat(']');
        }
        std::string value;
        if (p_ < s_.size() && s_[p_] == '"') {
            if (!String(value)) return false;
        } else {
            const size_t begin = p_;
            while (p_ < s_.size() && std::string_view(",}] \t\r\n").find(s_[p_]) == std::string_view::npos) ++p_;
            value = s_.substr(begin, p_ - begin);
            char* end = nullptr;
            std::strtod(value.c_str(), &end);
            const bool number = !value.empty() && *end == '\0';
            if (!number && value != "true" && value != "false" && value != "null") return false;
        }
        if (!key.empty()) out_[key] = value;
        return true;
    }

    bool Hex4(unsigned& out) {
        if (p_ + 4 > s_.size()) return false;
        const std::string hex(s_.substr(p_, 4));
        if (hex.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) return false;
        out = static_cast<unsigned>(std::strtoul(hex.c_str(), nullptr, 16));
        p_ += 4;
        return true;
    }

    static void Utf8(unsigned c, std::string& out) {
        if (c < 0x80) {
            out += static_cast<char>(c);
            return;
        }
        const int extra = c < 0x800 ? 1 : c < 0x10000 ? 2 : 3;
        out += static_cast<char>(((0xF0 << (3 - extra)) & 0xFF) | (c >> (6 * extra)));
        for (int i = extra - 1; i >= 0; --i) out += static_cast<char>(0x80 | ((c >> (6 * i)) & 0x3F));
    }

    bool String(std::string& out) {
        if (p_ >= s_.size() || s_[p_] != '"') return false;
        for (++p_; p_ < s_.size();) {
            const char c = s_[p_++];
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20) return false;
            if (c != '\\') {
                out += c;
                continue;
            }
            if (p_ >= s_.size()) return false;
            const char e = s_[p_++];
            if (e == '"' || e == '\\' || e == '/') out += e;
            else if (e == 'n') out += '\n';
            else if (e == 't') out += '\t';
            else if (e == 'r') out += '\r';
            else if (e == 'b') out += '\b';
            else if (e == 'f') out += '\f';
            else if (e == 'u') {
                unsigned code = 0, low = 0;
                if (!Hex4(code)) return false;
                if (code >= 0xD800 && code < 0xDC00) {
                    if (s_.substr(p_, 2) != "\\u") return false;
                    p_ += 2;
                    if (!Hex4(low) || low < 0xDC00 || low > 0xDFFF) return false;
                    code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                }
                Utf8(code, out);
            } else {
                return false;
            }
        }
        return false;
    }

    std::string_view s_;
    std::map<std::string, std::string>& out_;
    size_t p_ = 0;
};

std::string Quote(const std::string& text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (static_cast<unsigned char>(c) < 0x20) {
            constexpr char digits[] = "0123456789abcdef";
            out += "\\u00";
            out += digits[c >> 4];
            out += digits[c & 15];
        } else {
            out += c;
        }
    }
    return out + '"';
}

}  // namespace

bool EditCustom(std::string& json, const std::string& element, const std::vector<Change>& changes) {
    std::map<std::string, std::string> parsed;
    Json parser(json, parsed);
    if (!parser.Parse()) return false;

    // Collect the custom section by element, change it and write the whole section again.
    constexpr std::string_view prefix = "custom.";
    std::map<std::string, std::map<std::string, std::string>> custom;
    for (const auto& [key, value] : parsed) {
        const size_t dot = key.find('.', prefix.size());
        if (key.compare(0, prefix.size(), prefix) != 0 || dot == std::string::npos) continue;
        custom[key.substr(prefix.size(), dot - prefix.size())][key.substr(dot + 1)] = value;
    }
    if (changes.empty()) custom.erase(element);
    for (const Change& change : changes) {
        if (change.value) custom[element][change.key] = *change.value;
        else custom[element].erase(change.key);
    }

    const std::string eol = json.find("\r\n") == std::string::npos ? "\n" : "\r\n";
    std::string body;
    for (const auto& [name, values] : custom) {
        if (values.empty()) continue;
        body += (body.empty() ? "" : ",") + eol + "    " + Quote(name) + ": {";
        const char* separator = " ";
        for (const auto& [key, value] : values) {
            const bool number = (key == "tint" || key == "scale") && !value.empty() && value.size() < 4 &&
                                value.find_first_not_of("0123456789") == std::string::npos &&
                                (value.size() == 1 || value[0] != '0');
            body += separator + Quote(key) + ": " + (number ? value : Quote(value));
            separator = ", ";
        }
        body += " }";
    }
    body = body.empty() ? "{}" : "{" + body + eol + "  }";

    if (parser.customKey != std::string_view::npos) {
        json.replace(parser.customBegin, parser.customEnd - parser.customBegin, body);
        return true;
    }
    const size_t last = json.find_last_not_of(" \t\r\n", parser.rootEnd - 1);
    json.replace(last + 1, parser.rootEnd - last - 1,
                 (json[last] == '{' ? "" : ",") + eol + "  \"custom\": " + body + eol);
    return true;
}

size_t FindCustom(std::string_view json, const std::string& element) {
    std::map<std::string, std::string> parsed;
    Json parser(json, parsed);
    if (!parser.Parse() || parser.customKey == std::string_view::npos) return std::string_view::npos;
    const size_t at = json.find(Quote(element), parser.customBegin);
    return at < parser.customEnd ? at : std::string_view::npos;
}

const std::vector<Binding>& Bindings() {
    static const std::vector<Binding> bindings = [] {
        using namespace markdown;
        std::vector<Binding> list = {
            {"dim", {Dim}, {}},
            {"strikethrough", {Strike}, {}},
            {"inlineCode", {InlineCode}, {}},
            {"codeBlock", {Code}, {}},
            {"codeFence", {CodeMark, CodeHidden}, {}},
            {"codeLanguage", {CodeLang}, {}},
            {"link", {Link, LinkIcon}, {LinkIcon}},
            {"image", {ImageIcon}, {ImageIcon}},
            {"bullet1", {Bullet1}, {Bullet1}},
            {"bullet2", {Bullet2}, {Bullet2}},
            {"bullet3", {Bullet3}, {Bullet3}},
            {"bullet4", {Bullet4}, {Bullet4}},
            {"orderedList", {Ordered}, {}},
            {"taskUnchecked", {Unchecked}, {Unchecked}},
            {"taskChecked", {Checked}, {Checked}},
            {"quoteBar", {QuoteBar}, {QuoteBar}},
            {"tableBar", {TableBarA, TableBarB}, {TableBarA, TableBarB}},
            {"tableLine", {TableLineA, TableLineB}, {TableLineA, TableLineB}},
            {"tableAlign", {TableAlign}, {TableAlign}},
            {"tableLeft", {TableLeft}, {TableLeft}},
            {"tableCross", {TableCross}, {TableCross}},
            {"tableRight", {TableRight}, {TableRight}},
            // The horizontal rule glyph is drawn as an end-of-line annotation, so it is not in icons.
            {"horizontalRule", {Rule}, {}},
        };
        for (int i = 0; i < 6; ++i)
            list.push_back({"heading" + std::to_string(i + 1), {Heading1 + i, HeadingIcon1 + i, HeadingSpace1 + i}, {HeadingIcon1 + i}});
        // The bar has the color of the callout and the symbol of a quote bar.
        const char* callouts[] = {"calloutNote", "calloutTip", "calloutImportant", "calloutWarning", "calloutCaution"};
        for (int i = 0; i < 5; ++i)
            list.push_back({callouts[i], {Callout1 + i, CalloutIcon1 + i, CalloutBar1 + i}, {CalloutIcon1 + i}});
        return list;
    }();
    return bindings;
}

uint32_t Mix(uint32_t a, uint32_t b, int percentB) {
    const auto ch = [&](int shift) {
        const int x = (a >> shift) & 0xFF, y = (b >> shift) & 0xFF;
        return static_cast<uint32_t>((x * (100 - percentB) + y * percentB) / 100) << shift;
    };
    return ch(0) | ch(8) | ch(16);
}

bool IsDark(uint32_t c) { return (c & 0xFF) * 299 + (c >> 8 & 0xFF) * 587 + (c >> 16 & 0xFF) * 114 < 128000; }

bool Theme::Load(std::string_view json) {
    std::map<std::string, std::string> parsed;
    if (!Json(json, parsed).Parse()) return false;
    for (auto& [key, value] : parsed) values_[key] = std::move(value);
    return true;
}

std::string Theme::Get(const std::string& key) const {
    const auto found = values_.find(key);
    return found == values_.end() ? std::string() : found->second;
}

std::string Theme::Value(const std::string& element, const std::string& key) const {
    const auto found = values_.find("custom." + element + "." + key);
    return found == values_.end() ? Base(element, key) : found->second;
}

bool Theme::IsCustom(const std::string& element) const {
    const std::string prefix = "custom." + element + ".";
    const auto found = values_.lower_bound(prefix);
    return found != values_.end() && found->first.compare(0, prefix.size(), prefix) == 0;
}

std::vector<std::string> Theme::Palette() const {
    constexpr std::string_view prefix = "colors.", suffix = ".light";
    std::vector<std::string> names;
    for (const auto& [key, value] : values_)
        if (key.size() > prefix.size() + suffix.size() && key.compare(0, prefix.size(), prefix) == 0 &&
            key.compare(key.size() - suffix.size(), suffix.size(), suffix) == 0)
            names.push_back(key.substr(prefix.size(), key.size() - prefix.size() - suffix.size()));
    return names;
}

uint32_t Theme::Color(const std::string& name, bool dark, uint32_t fg, uint32_t bg, uint32_t fallback) const {
    const std::string named = Get("colors." + name + (dark ? ".dark" : ".light"));
    const std::string& hex = named.empty() ? name : named;
    if (hex.size() == 7 && hex[0] == '#' && hex.find_first_not_of("0123456789abcdefABCDEF", 1) == std::string::npos) {
        const auto rgb = static_cast<uint32_t>(std::strtoul(hex.c_str() + 1, nullptr, 16));
        return (rgb >> 16) | (rgb & 0xFF00) | ((rgb & 0xFF) << 16);
    }
    if (name == "fg") return fg;
    if (name == "bg") return bg;
    if (name == "dim") return Mix(fg, bg, 55);
    return fallback;
}

int Theme::Scale(const std::string& element) const {
    const std::string scale = Value(element, "scale");
    return scale.empty() ? 100 : std::clamp(std::atoi(scale.c_str()), 100, 200);
}

uint32_t Theme::Fore(const std::string& element, bool dark, uint32_t fg, uint32_t bg) const {
    return Color(Value(element, "color"), dark, fg, bg, fg);
}

uint32_t Theme::Back(const std::string& element, bool dark, uint32_t fg, uint32_t bg) const {
    const std::string tint = Value(element, "tint");
    const int percent = tint.empty() ? 100 : std::clamp(std::atoi(tint.c_str()), 0, 100);
    return Mix(bg, Color(Value(element, "background"), dark, fg, bg, bg), percent);
}

}  // namespace settings::theme

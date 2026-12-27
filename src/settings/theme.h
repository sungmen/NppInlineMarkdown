// SPDX-License-Identifier: GPL-3.0-or-later
// Reads the shapes and colors in rendercustom.json and maps them to styles. Does not depend on Scintilla.
#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace settings::theme {

// The styles that one element name applies to. icons are the styles drawn as the element's glyph.
struct Binding {
    std::string element;
    std::vector<int> styles;
    std::vector<int> icons;
};
// All elements that settings can change
const std::vector<Binding>& Bindings();

// An entry to change in one element of the "custom" section. Without a value, the entry is removed.
struct Change {
    std::string key;
    std::optional<std::string> value;
};
// Changes only the "custom" section of json and leaves all other text as it is. Empty changes remove the whole element.
// On a syntax error, changes nothing and returns false.
bool EditCustom(std::string& json, const std::string& element, const std::vector<Change>& changes);
// Byte position where the element name is written in the "custom" section, or npos
size_t FindCustom(std::string_view json, const std::string& element);

// Colors are 0x00BBGGRR, the same as COLORREF.
// percentB: how much of b, from 0 to 100
uint32_t Mix(uint32_t a, uint32_t b, int percentB);
// Whether text on this background should be light
bool IsDark(uint32_t background);

class Theme {
public:
    // Overrides only the entries written in json. On a syntax error, changes nothing and returns false.
    bool Load(std::string_view json);

    // Values written in "custom" take precedence over "elements".
    std::string Value(const std::string& element, const std::string& key) const;
    // Values without "custom"
    std::string Base(const std::string& element, const std::string& key) const {
        return Get("elements." + element + "." + key);
    }
    // Whether the element has any entry in "custom"
    bool IsCustom(const std::string& element) const;
    std::vector<std::string> Palette() const;  // the names in colors
    // The value of a color as written in the settings. dark: whether the editor is dark. fg, bg: its default colors
    uint32_t Resolve(const std::string& color, bool dark, uint32_t fg, uint32_t bg) const {
        return Color(color, dark, fg, bg, fg);
    }

    // A checkbox is drawn instead of a character.
    static constexpr char kBox[] = "box";
    // The symbol of an element, and the one for documents whose encoding does not have it
    std::string Glyph(const std::string& element) const { return Value(element, "glyph"); }
    std::string Fallback(const std::string& element) const { return Value(element, "fallback"); }
    int Scale(const std::string& element) const;  // text size (%), 100 to 200
    // Text color of an element, and its background color
    uint32_t Fore(const std::string& element, bool dark, uint32_t fg, uint32_t bg) const;
    uint32_t Back(const std::string& element, bool dark, uint32_t fg, uint32_t bg) const;

private:
    // The value of a key such as "elements.heading1.color", or an empty string
    std::string Get(const std::string& key) const;
    // name: "#RRGGBB", a name in colors, or fg/bg/dim, which come from the editor colors
    uint32_t Color(const std::string& name, bool dark, uint32_t fg, uint32_t bg, uint32_t fallback) const;

    std::map<std::string, std::string> values_;  // "elements.heading1.color" -> "red"
};

}  // namespace settings::theme

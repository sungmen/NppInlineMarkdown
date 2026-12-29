// SPDX-License-Identifier: GPL-3.0-or-later
#include "markdown_tools.h"

#include <gtest/gtest.h>

#include <algorithm>

#include "markdown/entity.h"
#include "markdown/paragraph.h"
#include "markdown/references.h"

namespace markdown_tools {

using namespace markdown;

std::vector<Styled> StyleAll(const std::vector<std::string>& lines, int prev, int number, bool raw,
                             const References& references) {
    std::vector<Styled> out(lines.size());
    const Source source{number + static_cast<int>(lines.size()),
                        [&](int l) { return lines[static_cast<size_t>(l - number)]; },
                        [&](int) { return prev; }};
    if (prev & Paragraph) {
        // Put a line of text above, so that the first line continues its paragraph.
        std::vector<std::string> all{"text"};
        all.insert(all.end(), lines.begin(), lines.end());
        out = StyleAll(all, 0, number - 1, raw, references);
        out.erase(out.begin());
        return out;
    }
    // Styling starts one line above the first line asked for.
    paragraph::StyleLines(source, number + 1, number + static_cast<int>(lines.size()) - 1, [&](int) { return raw; }, references,
               [&](int l, const std::string& styles, int state) { out[static_cast<size_t>(l - number)] = {styles, state}; });
    return out;
}

std::string Visible(const std::string& line, const std::string& styles, bool raw) {
    EXPECT_EQ(styles.size(), line.size()) << line;
    std::string out;
    int last = -1;
    for (size_t i = 0; i < line.size() && i < styles.size(); ++i) {
        const int s = static_cast<unsigned char>(styles[i]);
        const bool icon = s == LinkIcon || s == ImageIcon || (s >= Bullet1 && s <= Bullet4) ||
            (s >= Unchecked && s <= TableRight) || (s >= HeadingIcon1 && s < HeadingSpace1) || (s >= CalloutIcon1 && s < StyleEnd);
        if (const entity::Entity* entity = entity::EntityOf(s)) {
            // Like Scintilla, show only the first character, and only once for bytes of the same style next to each other.
            const auto next = std::find_if(entity->glyph.begin() + 1, entity->glyph.end(), [](char c) { return (c & 0xC0) != 0x80; });
            if (s != last) out.append(entity->glyph.begin(), next);
        }
        else if (raw || !(s == Hidden || s == CodeHidden || (s >= HeadingSpace1 && s < Callout1) || icon)) out += line[i];
        else if (icon && s != last) out += '@';
        last = s;
    }
    return out;
}

std::string Render(const std::string& line, int prev, int number, bool raw, int* next,
                   const std::string& below) {
    const Styled st = StyleAll({line, below}, prev, number, raw)[0];
    if (next) *next = st.state;
    return Visible(line, st.styles, raw);
}

int StateAfter(const std::string& line, int prev, int number) {
    int state = 0;
    Render(line, prev, number, false, &state);
    return state;
}

std::string RenderAll(const std::vector<std::string>& lines) {
    std::string document = "\n", out;  // the first line has the number 1
    for (const std::string& line : lines) document += line + "\n";
    const auto styled = StyleAll(lines, 0, 1, false, references::FindReferences(document));
    for (size_t i = 0; i < lines.size(); ++i) out += Visible(lines[i], styled[i].styles) + "\n";
    return out;
}

bool LastIsCode(const std::vector<std::string>& lines) {
    const std::string st = StyleAll(lines, 0, 1).back().styles;
    return !st.empty() && st.back() == static_cast<char>(Code);
}

int Level(const std::string& line, int prev) { return HeadingLevel(StateAfter(line, prev)); }

}  // namespace markdown_tools

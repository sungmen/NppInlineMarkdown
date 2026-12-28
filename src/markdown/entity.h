// SPDX-License-Identifier: GPL-3.0-or-later
// Character references such as &amp; and &#169;. Each pair of a character and the style around it gets a style of its own.
#pragma once
#include <string>
#include <string_view>
#include <vector>

#include "markdown/markdown.h"

namespace markdown::entity {

// A character reference such as &amp; is replaced with its character, which keeps the look of the text around it.
struct Entity {
    int base = 0;       // style of the text around it
    std::string glyph;  // UTF-8
};
// What the styles from StyleEnd on stand for. New ones are added at the end as they are used.
const std::vector<Entity>& Entities();
const Entity* EntityOf(int style);  // null for other styles

// End of the character reference at p, or npos if there is none or it cannot be shown
Pos EntityEnd(std::string_view s, Pos p, Pos e, bool unicode, std::string& glyph);
// Style that shows glyph with the look of base, or 0 if there are too many
int EntityStyle(int base, const std::string& glyph);

}  // namespace markdown::entity

// SPDX-License-Identifier: GPL-3.0-or-later
// Items, symbol choices and color names shown in the settings window
#pragma once
#include <span>
#include <string>
#include <vector>

namespace settings::items {

enum class Kind { Plain, Bullet, Heading, Link, Image, Unchecked, Checked, Quote, Rule, Callout };

// An element of the settings, with its names in the two languages
struct Item {
    const char* element;
    Kind kind;
    const wchar_t *en, *ko;
};

struct Color {
    const char* color;
    const wchar_t *en, *ko;
};

// All items in the order of the window
std::span<const Item> Items();
// The symbols to choose from for an item
std::vector<std::wstring> Candidates(const Item& item);
// The colors with a name in the settings file, with the names shown for them
std::span<const Color> Colors();

}  // namespace settings::items

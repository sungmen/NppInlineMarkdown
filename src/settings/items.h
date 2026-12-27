// SPDX-License-Identifier: GPL-3.0-or-later
// Items, symbol choices and color names shown in the settings window
#pragma once
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace settings::items {

enum class Kind { Plain, Bullet, Heading, Link, Image, Unchecked, Checked, Quote, Rule, Callout };

struct Item {
    const char* element;
    Kind kind;
    const wchar_t *en, *ko;
};

std::span<const Item> Items();
std::vector<std::wstring> Candidates(const Item& item);
// Korean names of the colors
std::span<const std::pair<const char*, const wchar_t*>> ColorNames();

}  // namespace settings::items

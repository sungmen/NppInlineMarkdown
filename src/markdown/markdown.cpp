// SPDX-License-Identifier: GPL-3.0-or-later
#include "markdown/markdown.h"

#include <algorithm>

namespace markdown {

bool References::LooksLike(const References& other) const {
    return unicode == other.unicode && size() == other.size() &&
           std::all_of(begin(), end(), [&](const auto& definition) { return other.contains(definition.first); }) &&
           footnotes.size() == other.footnotes.size() && std::all_of(footnotes.begin(), footnotes.end(), [&](const auto& note) {
               const auto same = other.footnotes.find(note.first);
               return same != other.footnotes.end() && same->second.number == note.second.number;
           });
}

}  // namespace markdown

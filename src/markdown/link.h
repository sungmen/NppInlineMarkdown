// SPDX-License-Identifier: GPL-3.0-or-later
// The parts of links: addresses, titles, labels and reference definitions
#pragma once
#include <string>
#include <string_view>
#include <vector>

#include "markdown/markdown.h"

namespace markdown::link {

// A link, image or footnote, including its marks
struct LinkSpan {
    enum Kind { Address, FootnoteReference, FootnoteDefinition };
    Pos begin = 0, end = 0;
    std::string address;  // as written, or the label of the footnote
    Kind kind = Address;
};
using Links = std::vector<LinkSpan>;

constexpr Pos kMaxLabel = 999;
// End of the [label] at p, or npos
Pos LabelEnd(std::string_view s, Pos p);
// Labels are compared without regard to spaces and the case of A to Z.
std::string NormalizeLabel(std::string_view label);
// End of the (address "title") at p, or npos
Pos TargetEnd(std::string_view s, Pos p, std::string_view& address);
// End of the line with the reference definition at p ([label]: address "title"), or npos
Pos DefinitionEnd(std::string_view s, Pos p, std::string& label, std::string_view& address);
// An address without its <>, escapes and character references
std::string PlainAddress(std::string_view address, bool unicode);
// Position after the reference definitions at the start of a paragraph. Adds them to found if it is given.
Pos SkipDefinitions(std::string_view paragraph, References* found = nullptr);
// Whether the paragraph has nothing but reference definitions
bool OnlyDefinitions(std::string_view paragraph);

}  // namespace markdown::link

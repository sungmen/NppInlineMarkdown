// SPDX-License-Identifier: GPL-3.0-or-later
// What has to be known of the whole document before its lines are styled
#pragma once
#include <string_view>

#include "markdown/markdown.h"

namespace markdown::references {

// Collects the reference definitions and the footnotes of a document.
References FindReferences(std::string_view document);

}  // namespace markdown::references

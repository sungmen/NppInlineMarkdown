// SPDX-License-Identifier: GPL-3.0-or-later
// Lines that have only images
#pragma once
#include <string>
#include <vector>

#include "markdown/markdown.h"

namespace markdown::image {

// An image on a line that has only images, which can be in links
struct Image {
    int line = 0, column = 0;   // where it starts, in bytes
    std::string address, text;
    bool space = false;         // whether there is space before it
    bool newRow = false;        // whether the line before it ends with a line break
};
// Lines that have only images and follow each other in the same paragraph
struct ImageLines {
    int first = -1, last = -1;  // -1 if there are none
    std::vector<int> columns;   // where the text of each line starts, in bytes
    std::vector<Image> images;
};
// Those with this line. The lines above must already be styled.
ImageLines FindImages(const Source& source, int line, const References& references);

}  // namespace markdown::image

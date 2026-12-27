// SPDX-License-Identifier: GPL-3.0-or-later
// The selected text, and the line with the caret
#pragma once
#include <windows.h>

#include "overlay/canvas.h"
#include "overlay/text.h"

namespace overlay::selection {

// Positions in the document
struct Range {
    Sci_Position begin = 0, end = 0;
    bool operator==(const Range&) const = default;
};

// Whether any of these lines has the caret or selected text
bool Touches(const editor::Editor& e, Sci_Position first, Sci_Position last);
// Whether the only caret, or all of the selected text, is in this line. from and to receive its columns.
bool IsInside(const editor::Editor& e, Sci_Position line, size_t& from, size_t& to);
// Whether the editor has the keyboard
bool HasFocus(const editor::Editor& e);
// Whether the editor marks the line with the caret now
bool MarksLine(const editor::Editor& e);
// Background of the line with the caret
COLORREF LineBack(const editor::Editor& e);
// Marks the selected part of a text. start: where its line starts in the document
void Draw(canvas::Canvas& canvas, const text::Content& content, Sci_Position start);

}  // namespace overlay::selection

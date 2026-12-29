// SPDX-License-Identifier: GPL-3.0-or-later
// Text in the overlay: builds styled text, draws it, and converts coordinates to source positions
#pragma once
#include <windows.h>
#include <dwrite.h>

#include <string>
#include <vector>

#include "markdown/table.h"
#include "overlay/canvas.h"

namespace overlay::text {

struct Run {
    int style = 0;
    UINT32 begin = 0, length = 0;
};
// The text of a heading or cell as it is shown. src is the byte position in the source line for each of its characters.
struct Content {
    markdown::table::Cell source;
    std::wstring text;
    std::vector<size_t> src;
    std::vector<Run> runs;                     // runs of the same style
    canvas::ComPtr<IDWriteTextLayout> layout;  // null if there is no text
    int width = 0;
};
// Where a text is on the screen. scale is its size compared to that in the editor.
struct Placement {
    float x = 0, y = 0, scale = 1;
};
// Vertical range where a text is actually painted, in the coordinates of its layout
struct Ink {
    float top = 0, bottom = 0;
};

// Text in the default font, or null
canvas::ComPtr<IDWriteTextLayout> MakeLayout(const canvas::Canvas& canvas, const std::wstring& text);
// Gives a part of the text the look of a style, except its colors.
void SetFont(const canvas::Canvas& canvas, IDWriteTextLayout* layout, int style, bool header, DWRITE_TEXT_RANGE range);
// Gives every line of the text the height and baseline of a line in the editor.
void SetLines(const canvas::Canvas& canvas, IDWriteTextLayout* layout);
// Builds the text of a part of a line. styles holds one style per byte, starting at part.begin.
// tableCell: whether a '\' before a '|' is left out
Content Build(const canvas::Canvas& canvas, const std::string& line, const markdown::table::Cell& part, const std::string& styles, bool header, bool tableCell);
// Finds out where the text is painted, without its underline.
Ink MeasureInk(IDWriteTextLayout* layout);
// The bottom of the lowest underline in the coordinates of the layout, or 0
float UnderlineBottom(IDWriteTextLayout* layout);
// back: the background there already. start: where the line starts in the document if its selected text is to be marked
void Draw(canvas::Canvas& canvas, const Content& content, const Placement& at, const D2D1_RECT_F& clip, COLORREF back, Sci_Position start = -1);
// Byte position in the source line at this point. on: that of the character there, or -1 beside the text
Sci_Position PositionAt(const Content& content, const Placement& at, POINT pt, Sci_Position& on);

}  // namespace overlay::text

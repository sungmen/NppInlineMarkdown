// SPDX-License-Identifier: GPL-3.0-or-later
// State of one editor view, and the functions that apply Markdown to it
#pragma once
#include <windows.h>

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "editor/editor.h"
#include "markdown/markdown.h"
#include "settings/theme.h"

namespace view {

// An editor and what the plugin knows about it
struct View : editor::Editor {
    size_t entities = 0;       // how many of markdown::Entities() have a style in this view
    bool active = false;       // whether Markdown is rendered in this view
    sptr_t annotations = ANNOTATION_HIDDEN;  // how annotations were shown before the plugin changed it
    std::array<bool, 6> headingSpace{};      // whether each heading level needs space below
    // Rows needed below a line for a diagram or image while the lines from the second to the third show their source, or -1 if not known yet
    std::function<int(Sci_Position, Sci_Position, Sci_Position)> pictureSpace;
    std::function<Sci_Position(Sci_Position)> pictureEnd;  // last line of the diagram or images with a line
    Sci_Position caretLine = -1;
    size_t from = 0, to = 0;  // columns of the caret, or of the selected text if it is in one line, in bytes
    Sci_Position codeFirst = -1, codeLast = -1;  // the fenced code block with the caret, whose marks are shown, or -1
    Sci_Position underline = -1;                 // the underline, also shown, of the heading with the caret in its text, or -1
    Sci_Position tableHeader = -1;               // the header of a table if it or the delimiter row below it is shown as source, or -1
    // Lines with the caret or selected text when the space below headings, formulas and images was last updated
    Sci_Position compactFirst = 0, compactLast = -1;
    std::shared_ptr<const markdown::References> references = std::make_shared<markdown::References>();
    bool referencesOld = true;               // whether the text may have changed since they were collected
    bool several = false;                    // whether there is more than one caret or selection
    Sci_Position selFirst = 0, selLast = -1;  // lines touched by the selection; if there is none, selLast < selFirst
};

// Settings for both views
struct Options {
    bool enabled = true;
    bool revealCaret = true;
    settings::theme::Theme theme;
    std::array<int, 6> headingScales{};  // text size (%) for each heading level
};
extern Options g_options;

// Reads where the caret and the selected text are. Call when they may have moved.
void ReadSelection(View& v);
// Whether the line has the caret, if its source is to be shown, or selected text
bool IsRaw(const View& v, Sci_Position line);
// Which marks of the line are shown
markdown::Reveal RevealOf(const View& v, Sci_Position line);
// Lines from the first to the last one with the caret or selected text
std::pair<Sci_Position, Sci_Position> CompactLines(const View& v);

}  // namespace view

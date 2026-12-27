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

#include "Scintilla.h"
#include "markdown.h"
#include "theme.h"

namespace view {

struct View {
    size_t entities = 0;       // how many of markdown::Entities() have a style in this view
    HWND hwnd = nullptr;
    SciFnDirect fn = nullptr;
    sptr_t ptr = 0;
    bool active = false;       // Markdown redering active for this view 
    sptr_t annotations = ANNOTATION_HIDDEN;  // how annotations were shown before the plugin changed it
    std::array<bool, 6> headingSpace{};      // whether each heading level needs space below
    // Rows needed below a line for a diagram or image while the lines from the second to the third show their source, or -1 if not known yet
    std::function<int(Sci_Position, Sci_Position, Sci_Position)> pictureSpace;
    std::function<Sci_Position(Sci_Position)> pictureEnd;  // last line of the diagram or images with a line
    Sci_Position caretLine = -1;
    size_t from = 0, to = 0;  // columns of the caret, or of the selected text if it is in one line, in bytes
    Sci_Position codeFirst = -1, codeLast = -1;  // the fenced code block with the caret, whose marks are shown, or -1
    // Lines with the caret or selected text when the space below headings, formulas and images was last updated
    Sci_Position compactFirst = 0, compactLast = -1;
    std::shared_ptr<const markdown::References> references = std::make_shared<markdown::References>();
    bool referencesOld = true;               // whether the text may have changed since they were collected
    bool several = false;                    // whether there is more than one caret or selection
    Sci_Position selFirst = 0, selLast = -1;  // lines touched by the selection; if there is none, selLast < selFirst

    sptr_t operator()(unsigned msg, uptr_t w = 0, sptr_t l = 0) const { return fn(ptr, msg, w, l); }
};

// Folded headings of a document and the first row on screen, to put them back
struct Folds {
    std::vector<Sci_Position> lines;
    sptr_t top = 0;
};

struct Options {
    bool enabled = true;
    bool revealCaret = true;
    theme::Theme theme;
    std::array<int, 6> headingScales{};  // text size (%) for each heading level
};
extern Options g_options;

// --- view.cpp ---
void ReadSelection(View& v);
// Whether the line has the caret, if its source is to be shown, or selected text
bool IsRaw(const View& v, Sci_Position line);
// Which marks of the line are shown
markdown::Reveal RevealOf(const View& v, Sci_Position line);
// Lines from the first to the last one with the caret or selected text
std::pair<Sci_Position, Sci_Position> CompactLines(const View& v);

// --- view_text.cpp ---
bool IsDark(COLORREF bg);
UINT CodePage(const View& v);
std::string Encode(const std::string& glyph, const std::string& fallback, UINT codepage);
void DefineStyles(View& v);
// Makes the styles for character references used since the last call. Must not be called while Scintilla paints.
void DefineEntities(View& v);
// Collects the reference definitions again if the text has changed. Returns true if they are different now.
bool UpdateReferences(View& v);
markdown::Source SourceOf(const View& v);
// Styles these lines and the paragraphs they are in.
void StyleLines(const View& v, Sci_Position first, Sci_Position last);

// --- view_space.cpp ---
void UpdateSpace(const View& v, Sci_Position first, Sci_Position last);
void UpdateVisibleSpace(View& v);

// --- view_fold.cpp ---
// Sets which of these lines can be folded and which lines belong to them.
void UpdateFolds(const View& v, Sci_Position first, Sci_Position last);
void ClearFolds(const View& v);
Folds ReadFolds(const View& v);
void RestoreFolds(const View& v, const Folds& folds);

// --- view_rule.cpp ---
void UpdateRules(const View& v);

}  // namespace view

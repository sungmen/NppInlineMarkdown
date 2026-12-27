// SPDX-License-Identifier: GPL-3.0-or-later
// Text styles: sets colors, font styles and symbols, and styles each line
#pragma once
#include <string>

#include "view/view.h"

namespace view::text {

// A symbol in the encoding of the document. fallback is used if it does not have the symbol.
std::string Encode(const std::string& glyph, const std::string& fallback, UINT codepage);
// Sets the look of all styles from the settings.
void DefineStyles(View& v);
// Makes the styles for character references used since the last call. Must not be called while Scintilla paints.
void DefineEntities(View& v);
// Collects the reference definitions again if the text has changed. Returns true if they are different now.
bool UpdateReferences(View& v);
// The document for the functions of markdown
markdown::Source SourceOf(const View& v);
// Styles these lines and the paragraphs they are in.
void StyleLines(const View& v, Sci_Position first, Sci_Position last);

}  // namespace view::text

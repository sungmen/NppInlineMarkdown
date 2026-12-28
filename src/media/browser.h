// SPDX-License-Identifier: GPL-3.0-or-later
// Pictures made by a hidden browser: Mermaid diagrams, formulas and SVG images
#pragma once
#include <windows.h>

#include <functional>
#include <string>

#include "media/picture.h"

namespace media::browser {

// instance: the DLL, which contains the page, Mermaid and MathJax. folder: where the browser may keep its files.
void Init(HINSTANCE instance, const std::wstring& folder);
// The source of a diagram is its code.
extern picture::Store g_diagrams;
// The source of a formula is its LaTeX code. At 100 %, its text has 16 pixels.
extern picture::Store g_formulas;
// Draws the content of an SVG file and calls done later from the message loop.
void DrawSvg(const std::string& svg, const picture::Look& look, std::function<void(const picture::Drawing&)> done);
// Ends the browser. Must be called before the DLL is unloaded.
void Close();

}  // namespace media::browser

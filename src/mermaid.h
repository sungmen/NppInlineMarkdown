// SPDX-License-Identifier: GPL-3.0-or-later
// Mermaid diagrams as pictures
#pragma once
#include <windows.h>

#include <string>

#include "picture.h"

namespace mermaid {

// instance: the DLL, which contains Mermaid. folder: where the browser may keep its files.
void Init(HINSTANCE instance, const std::wstring& folder);
// The source of a diagram is its code.
extern picture::Store g_diagrams;
// Ends the browser. Must be called before the DLL is unloaded.
void Close();

}  // namespace mermaid

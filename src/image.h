// SPDX-License-Identifier: GPL-3.0-or-later
// Picture files. They are read by another thread, so a large file does not stop the editor.
#pragma once
#include <string>

#include "picture.h"

namespace image {

void Init(HINSTANCE instance);
// The source of an image comes from Source.
extern picture::Store g_images;
// Name of this version of the file, or an empty string if there is no such file
std::wstring Source(const std::wstring& path);
// Must be called before the DLL is unloaded.
void Close();

}  // namespace image

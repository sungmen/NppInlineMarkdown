// SPDX-License-Identifier: GPL-3.0-or-later
// Images from files or the web. They are read by another thread, so a large one does not stop the editor.
#pragma once
#include <string>

#include "media/picture.h"

namespace media::image {

// changed is called from the message loop when an image is ready or has failed.
void Init(HINSTANCE instance, void (*changed)());
// place: path of a file, or web address if fromWeb. make: whether to start loading it if it is not there yet
picture::Result Find(const std::wstring& place, bool fromWeb, const picture::Look& look, bool make);
// Must be called before the DLL is unloaded, after that of the browser.
void Close();

}  // namespace media::image

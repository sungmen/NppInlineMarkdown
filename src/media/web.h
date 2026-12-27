// SPDX-License-Identifier: GPL-3.0-or-later
// Downloads images from the web into memory. Nothing calls it unless the user has turned web images on.
#pragma once
#include <windows.h>

#include <memory>
#include <string>

namespace media::web {

constexpr size_t kMaxSize = 10'000'000;  // of one image

enum class State { Unknown, Ready, Failed };
struct File {
    State state = State::Unknown;
    int number = 0;                      // another one for each download
    std::shared_ptr<const std::string> data;
};

// changed is called from the message loop when a download has ended.
void Init(HINSTANCE instance, void (*changed)());
// load: whether to start downloading it if it is not there yet
File Find(const std::wstring& address, bool load);
// Stops all downloads and forgets the images.
void Clear();
// Must be called before the DLL is unloaded.
void Close();

}  // namespace media::web

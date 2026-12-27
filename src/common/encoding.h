// SPDX-License-Identifier: GPL-3.0-or-later
// Converts text between UTF-16, which Windows uses, and the encoding of a document
#pragma once
#include <windows.h>

#include <string>
#include <string_view>

namespace common::encoding {

// flags: those of MultiByteToWideChar. With MB_ERR_INVALID_CHARS, the result is empty if the text is not valid.
std::wstring ToWide(std::string_view text, UINT codepage = CP_UTF8, DWORD flags = 0);
// The same text in UTF-8
std::string ToUtf8(std::wstring_view text);

}  // namespace common::encoding

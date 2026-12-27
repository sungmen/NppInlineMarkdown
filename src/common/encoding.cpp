// SPDX-License-Identifier: GPL-3.0-or-later
#include "common/encoding.h"

#include <algorithm>

namespace common::encoding {

std::wstring ToWide(std::string_view text, UINT codepage, DWORD flags) {
    // No character takes more UTF-16 units than it has bytes.
    std::wstring out(text.size(), L'\0');
    const int length = MultiByteToWideChar(codepage, flags, text.data(), static_cast<int>(text.size()), out.data(), static_cast<int>(out.size()));
    out.resize(static_cast<size_t>(std::max(0, length)));
    return out;
}

std::string ToUtf8(std::wstring_view text) {
    std::string out(text.size() * 3, '\0');
    const int length = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), static_cast<int>(out.size()), nullptr, nullptr);
    out.resize(static_cast<size_t>(std::max(0, length)));
    return out;
}

}  // namespace common::encoding

// SPDX-License-Identifier: GPL-3.0-or-later
// Where the address of a link leads. Does not depend on Notepad++, so it can be tested on its own.
#pragma once
#include <string>
#include <vector>

namespace link::address {

enum class Kind {
    None,     // not opened, such as an unknown scheme or a network path
    Web,      // opened by the program Windows uses for it (http, https, mailto)
    File,     // relative to the folder of the document
    Heading   // in the document itself
};
struct Target {
    Kind kind = Kind::None;
    std::wstring address;  // web address or file path
    std::wstring heading;  // what follows the '#', for a file or the document itself
};

// Tells what kind of address it is, and separates the heading from it.
Target Parse(const std::wstring& address);
// Whether an image with this address can be loaded: only a web address with https
bool IsSecure(const Target& target);
// Whether a file is shown by the program Windows uses for it instead of Notepad++. Only pictures and PDF, which cannot run anything.
bool IsPicture(const std::wstring& path);
// Index of the heading that GitHub gives this name, or -1. A repeated heading gets -1, -2 and so on at the end.
int FindHeading(const std::vector<std::wstring>& headings, const std::wstring& name);

}  // namespace link::address

// SPDX-License-Identifier: GPL-3.0-or-later
#include "link.h"

#include <algorithm>
#include <map>

namespace link {
namespace {

std::wstring Lower(std::wstring s) {
    if (!s.empty()) CharLowerBuffW(s.data(), static_cast<DWORD>(s.size()));
    return s;
}

// Replaces %20 and the like. Returns an empty string if the result is not UTF-8.
std::wstring Decode(const std::wstring& s) {
    if (s.find(L'%') == std::wstring::npos) return s;
    const int length = WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr);
    std::string bytes(static_cast<size_t>(length), '\0'), out;
    WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), bytes.data(), length, nullptr, nullptr);
    const auto digit = [&](size_t i) {
        const char c = i < bytes.size() ? bytes[i] : '\0';
        return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
    };
    for (size_t i = 0; i < bytes.size(); ++i) {
        if (bytes[i] == '%' && digit(i + 1) >= 0 && digit(i + 2) >= 0) {
            out += static_cast<char>(digit(i + 1) * 16 + digit(i + 2));
            i += 2;
        } else {
            out += bytes[i];
        }
    }
    const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, out.data(), static_cast<int>(out.size()), nullptr, 0);
    std::wstring wide(static_cast<size_t>(count), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, out.data(), static_cast<int>(out.size()), wide.data(), count);
    return wide;
}

// Characters that could end the address early on the command line of the browser
std::wstring Encode(const std::wstring& s) {
    std::wstring out;
    for (const wchar_t c : s) {
        if (c > L' ' && c != 0x7F && std::wstring_view(L"\"<>\\^`{|}").find(c) == std::wstring_view::npos) {
            out += c;
            continue;
        }
        wchar_t code[8] = {};
        swprintf_s(code, L"%%%02X", static_cast<unsigned>(c));
        out += code;
    }
    return out;
}

// Length of the scheme before the ':', or 0. As in CommonMark, it has at least two characters.
size_t SchemeLength(const std::wstring& s) {
    const auto letter = [](wchar_t c) { return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z'); };
    size_t n = 0;
    while (n < s.size() && (letter(s[n]) || (n && ((s[n] >= L'0' && s[n] <= L'9') || s[n] == L'+' || s[n] == L'.' || s[n] == L'-')))) ++n;
    return n >= 2 && n < s.size() && s[n] == L':' ? n : 0;
}

// Name that GitHub gives a heading: small letters, without punctuation, and with '-' for each space
std::wstring NameOf(const std::wstring& heading) {
    const std::wstring lower = Lower(heading);
    std::vector<WORD> type(lower.size()), mark(lower.size());
    if (!lower.empty()) {
        GetStringTypeW(CT_CTYPE1, lower.data(), static_cast<int>(lower.size()), type.data());
        GetStringTypeW(CT_CTYPE3, lower.data(), static_cast<int>(lower.size()), mark.data());
    }
    std::wstring out;
    for (size_t i = 0; i < lower.size(); ++i) {
        const wchar_t c = lower[i];
        if (c == L' ') out += L'-';
        else if (c == L'-' || c == L'_' || (type[i] & (C1_ALPHA | C1_DIGIT)) || (mark[i] & (C3_NONSPACING | C3_IDEOGRAPH))) out += c;
    }
    return out;
}

}  // namespace

Target Parse(const std::wstring& address) {
    if (address.empty()) return {};
    if (const size_t n = SchemeLength(address)) {
        const std::wstring scheme = Lower(address.substr(0, n));
        if (scheme != L"http" && scheme != L"https" && scheme != L"mailto") return {};
        return {Kind::Web, Encode(address), {}};
    }
    if (address.starts_with(L"//")) return {Kind::Web, L"https:" + Encode(address), {}};
    const size_t hash = std::min(address.find(L'#'), address.size());
    Target target{Kind::File, Decode(address.substr(0, std::min(hash, address.find(L'?')))), {}};
    if (hash < address.size()) target.heading = Decode(address.substr(hash + 1));
    if (hash == 0) return {Kind::Heading, {}, target.heading};
    // Only paths below or next to the document: no drive, no network path, no device and no other stream of a file.
    const std::wstring& path = target.address;
    if (path.empty() || path[0] == L'/' || path[0] == L'\\' ||
        std::any_of(path.begin(), path.end(), [](wchar_t c) { return c < L' ' || std::wstring_view(L":*?\"<>|").find(c) != std::wstring_view::npos; }))
        return {};
    return target;
}

bool IsSecure(const Target& target) { return target.kind == Kind::Web && Lower(target.address.substr(0, 8)) == L"https://"; }

bool IsPicture(const std::wstring& path) {
    const size_t dot = path.find_last_of(L"./\\");
    if (dot == std::wstring::npos || path[dot] != L'.') return false;
    const std::wstring type = Lower(path.substr(dot + 1));
    for (const wchar_t* known : {L"png", L"jpg", L"jpeg", L"gif", L"bmp", L"webp", L"ico", L"tif", L"tiff", L"pdf"})
        if (type == known) return true;
    return false;
}

int FindHeading(const std::vector<std::wstring>& headings, const std::wstring& name) {
    const std::wstring wanted = Lower(name);
    std::map<std::wstring, int> seen;
    for (size_t i = 0; i < headings.size(); ++i) {
        std::wstring own = NameOf(headings[i]);
        if (const int before = seen[own]++) own += L"-" + std::to_wstring(before);
        if (own == wanted) return static_cast<int>(i);
    }
    return -1;
}

}  // namespace link

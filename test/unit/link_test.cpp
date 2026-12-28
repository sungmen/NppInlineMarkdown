// SPDX-License-Identifier: GPL-3.0-or-later
// Unit tests for the addresses of links. The number at the start of a name is the rule number in docs/BEHAVIOR.md.

#include <gtest/gtest.h>

#include "link/address.h"

using namespace link::address;

TEST(Link, T15_WebAddresses) {
    for (const wchar_t* address : {L"https://a.b/c?d=e#f", L"HTTP://a.b", L"mailto:a@b.c"}) {
        EXPECT_EQ(Parse(address).kind, Kind::Web) << address;
        EXPECT_EQ(Parse(address).address, address);
    }
    EXPECT_EQ(Parse(L"//a.b").address, L"https://a.b");
    // Nothing can get out of the address into the command line of the browser.
    EXPECT_EQ(Parse(L"https://a\" --b \\c").address, L"https://a%22%20--b%20%5Cc");
}

TEST(Link, T15_Files) {
    const Target file = Parse(L"docs/a%20b.md?x=1#c");
    EXPECT_EQ(file.kind, Kind::File);
    EXPECT_EQ(file.address, L"docs/a b.md");
    EXPECT_EQ(file.heading, L"c");
    EXPECT_EQ(Parse(L"../%EA%B0%80.md").address, L"../\xAC00.md");
    EXPECT_TRUE(IsPicture(L"a.b/c.PNG"));
    for (const wchar_t* other : {L"a.md", L"a.exe", L"a.svg", L"a.html", L"png", L"a.png/b"}) EXPECT_FALSE(IsPicture(other)) << other;
}

TEST(Link, T15_NeverOpened) {
    for (const wchar_t* address : {L"", L"javascript:alert(1)", L"file:///C:/a.exe", L"ms-settings:x", L"vscode://a", L"C:/a.exe", L"C:\\a.exe",
                                   L"/a.md", L"\\\\server\\a", L"%5C%5Cserver/a", L"%2F%2Fserver/a", L"/\\server/a", L"\\\\?\\C:\\a", L"%43:/a.exe", L"a.md:b", L"a%00.md",
                                   L"%FF.md"})
        EXPECT_EQ(Parse(address).kind, Kind::None) << address;
}

TEST(Link, I09_OnlySecureImages) {
    for (const wchar_t* address : {L"https://a.b/c.png", L"HTTPS://a.b/c", L"//a.b/c"}) EXPECT_TRUE(IsSecure(Parse(address))) << address;
    for (const wchar_t* address : {L"http://a.b/c.png", L"mailto:a@b.c", L"data:image/png;base64,AA", L"file:///c:/a.png", L"a.png", L"https:a", L"#https://a", L""})
        EXPECT_FALSE(IsSecure(Parse(address))) << address;
}

TEST(Link, T16_NamesOfHeadings) {
    EXPECT_EQ(Parse(L"#a%20b").kind, Kind::Heading);
    EXPECT_EQ(Parse(L"#a%20b").heading, L"a b");
    const std::vector<std::wstring> headings{L"Hello, World!", L"a_b - c", L"\xC81C\xBAA9 (H)", L"Hello World", L"C++ & D", L"\x00C9t\x00E9 2.0", L"hello world"};
    const wchar_t* names[] = {L"hello-world", L"a_b---c", L"\xC81C\xBAA9-h", L"hello-world-1", L"c--d", L"\x00E9t\x00E9-20", L"hello-world-2"};
    for (int i = 0; i < 7; ++i) EXPECT_EQ(FindHeading(headings, names[i]), i) << names[i];
    EXPECT_EQ(FindHeading(headings, L"Hello-World"), 0) << "large letters in the address";
    EXPECT_EQ(FindHeading(headings, L"hello"), -1);
    EXPECT_EQ(FindHeading({}, L"a"), -1);
}

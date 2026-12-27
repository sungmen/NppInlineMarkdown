// SPDX-License-Identifier: GPL-3.0-or-later
// Images, in a real Notepad++. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include "real.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace notepad;
using namespace real;

namespace {

// A picture file of one color
std::string Bitmap(int width, int height, COLORREF color) {
    const DWORD size = static_cast<DWORD>(width * height * 4);
    BITMAPFILEHEADER file{0x4D42, sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + size, 0, 0, sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER)};
    BITMAPINFOHEADER info{sizeof info, width, height, 1, 32, BI_RGB, size, 0, 0, 0, 0};
    std::string out(reinterpret_cast<const char*>(&file), sizeof file);
    out.append(reinterpret_cast<const char*>(&info), sizeof info);
    const char pixel[] = {static_cast<char>(GetBValue(color)), static_cast<char>(GetGValue(color)), static_cast<char>(GetRValue(color)), 0};
    for (int i = 0; i < width * height; ++i) out.append(pixel, 4);
    return out;
}

class RealImage : public RealPicture {
protected:
    static void SetUpTestSuite() {
        npp_ = std::make_unique<Notepad>(Options{.text = "a\n", .others = {{"green.bmp", Bitmap(120, 90, kGreen)}, {"wide.bmp", Bitmap(3000, 300, kGreen)}, {"orange.bmp", Bitmap(60, 30, kOrange)},
                                                                           {"broken.png", "no picture"}, {"other.md", "# other\n"}}});
    }
};

}  // namespace

TEST_F(RealImage, I01_ShownOnItsLine) {
    for (const char* text : {"a\n\n![x](green.bmp)\n\nb\n", "a\n\n> ![x](./green.bmp)\n\nb\n", "a\n\n- [![x](green.bmp)](other.md)\n\nb\n"}) {
        Show(text);
        ASSERT_TRUE(Shows(kGreen)) << text;
        const RECT area = Area(kGreen);
        EXPECT_EQ(MulDiv(area.right - area.left, 90, 120), area.bottom - area.top) << text;
        EXPECT_GE(area.top, e.LineTop(2)) << text;
        EXPECT_LE(area.bottom, e.LineTop(3)) << text;
        Show("a\n");
        ASSERT_TRUE(Eventually([&] { return Area(kGreen).right == 0; }));
    }
    Show("a\n\ntext ![x](green.bmp)\n\n# ![x](green.bmp)\n");
    Sleep(700);
    EXPECT_EQ(Area(kGreen).right, 0);
}

TEST_F(RealImage, I01_AfterACheckbox) {
    Show("a\n\n- [ ] x\n- [ ] ![x](green.bmp)\n\nb\n");
    ASSERT_TRUE(Shows(kGreen));
    const auto box = [&](sptr_t line) {  // its pixels
        const Image image = e.Picture();
        const int left = static_cast<int>(e(SCI_POINTXFROMPOSITION, 0, e(SCI_POSITIONFROMLINE, line) + 2)), top = e.LineTop(line);
        std::vector<COLORREF> pixels;
        for (int y = 0; y < e.LineHeight(); ++y)
            for (int x = 0; x < e.LineHeight() * 7 / 10; ++x) pixels.push_back(image.At(left + x, top + y));
        return pixels;
    };
    const auto without = box(2);
    EXPECT_NE(std::set<COLORREF>(without.begin(), without.end()).size(), 1u);
    EXPECT_EQ(box(3), without) << "the checkbox is missing";
    // It still works.
    const int x = static_cast<int>(e(SCI_POINTXFROMPOSITION, 0, e(SCI_POSITIONFROMLINE, 3) + 2)) + e.LineHeight() / 3;
    e.Click(x, e.LineTop(3) + e.LineHeight() / 2);
    EXPECT_TRUE(Eventually([&] { return e.Text().find("- [x] ![x]") != std::string::npos; })) << e.Text();
    EXPECT_TRUE(Shows(kGreen));
}

TEST_F(RealImage, I02_BelowItsSourceOnTheCaretLine) {
    const std::string text = "a\n\n![x](green.bmp)\nb\n\nc\n";
    Show(text);
    ASSERT_TRUE(Shows(kGreen));
    const int rows = e.ExtraRows(2);
    EXPECT_GT(rows, 2);
    const RECT before = Area(kGreen);
    const auto below = [&] {
        return Eventually([&] {
            const RECT area = Area(kGreen);
            return e.ExtraRows(2) == rows + 1 && e.IsSource(2) && area.right - area.left == before.right - before.left &&
                   area.bottom - area.top == before.bottom - before.top && area.top >= e.LineTop(2) + e.LineHeight() && area.bottom <= e.LineTop(3);
        });
    };
    const auto image = [&] {
        return Eventually([&] {
            const RECT area = Area(kGreen);
            return e.ExtraRows(2) == rows && EqualRect(&area, &before);
        });
    };
    e.GoTo(2);
    EXPECT_TRUE(below());
    e.GoTo(3);
    EXPECT_TRUE(image()) << "the caret has left";
    // From above and below with the keyboard, and with the mouse
    e.Key(VK_UP);
    EXPECT_TRUE(below()) << "up";
    e.Key(VK_UP);
    EXPECT_TRUE(image()) << "up again";
    Sleep(DoubleClickTime() + 100);
    e.Click(before.left + 20, before.bottom - 20);
    EXPECT_TRUE(below()) << "click";
    e.GoTo(0);
    EXPECT_TRUE(image());
    // Nothing moves while the button is down.
    Sleep(DoubleClickTime() + 100);
    e.MouseDown(before.left + 20, before.bottom - 20);
    Sleep(300);
    EXPECT_EQ(e.CaretLine(), 2);
    EXPECT_TRUE(image()) << "while the button is down";
    e.MouseUp(before.left + 20, before.bottom - 20);
    EXPECT_TRUE(below()) << "released";
    // A click on the image below leaves the caret there.
    Sleep(DoubleClickTime() + 100);
    const RECT lower = Area(kGreen);
    e.Click(lower.left + 20, lower.bottom - 20);
    Sleep(200);
    EXPECT_EQ(e.CaretLine(), 2);
    EXPECT_TRUE(below());
    e.GoTo(0);
    EXPECT_TRUE(image());
    // The same when it is selected
    e(SCI_SETSEL, 0, e(SCI_POSITIONFROMLINE, 5));
    EXPECT_TRUE(below()) << "selected";
    e.GoTo(0);
    EXPECT_TRUE(image());
    EXPECT_EQ(e.Text(), text);
    // Nothing stays when rendering is turned off.
    npp_->Check(kRender, false);
    EXPECT_EQ(e.ExtraRows(2), 0);
    npp_->Check(kRender, true);
    EXPECT_TRUE(Eventually([&] { return e.ExtraRows(2) == rows; }));
    // The space goes with the image.
    e(SCI_DELETERANGE, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, 2)), 1);
    e.GoTo(0);
    EXPECT_TRUE(Eventually([&] { return e.ExtraRows(2) == 0 && Area(kGreen).right == 0; }));
}

TEST_F(RealImage, I03_WhatIsNotShown) {
    const Listener server;
    ASSERT_NE(server.port, 0);
    const std::string port = std::to_string(server.port);
    const std::string absolute = (npp_->Folder() / "green.bmp").generic_string();
    Show("a\n\n![x](http://127.0.0.1:" + port + "/a.png)\n\n![x](missing.png)\n\n![x](broken.png)\n\n![x](<" + absolute + ">)\n\n![x](//127.0.0.1/a/b.png)\n\n![x](other.md)\n");
    EXPECT_FALSE(server.Called(1)) << "something was requested";
    for (const sptr_t line : {2, 4, 6, 8, 10, 12}) {
        EXPECT_EQ(e.ExtraRows(line), 0) << line;
        EXPECT_FALSE(e.IsSource(line)) << line;
    }
    EXPECT_EQ(Area(kGreen).right, 0);
}

TEST_F(RealImage, I04_FitsTheWindow) {
    Show("a\n\n![x](wide.bmp)\n\nb\n");
    ASSERT_TRUE(Shows(kGreen));
    for (const int size : {900, 600, 1100}) {
        npp_->Resize(size, 900);
        const auto fits = [&] {
            RECT rc{};
            GetClientRect(e.Handle(), &rc);
            const RECT area = Area(kGreen);
            const LONG width = area.right - area.left, room = rc.right - e.TextLeft();
            return width > room * 9 / 10 && area.right < rc.right && std::abs((area.bottom - area.top) * 10 - width) <= 10 && area.bottom <= e.LineTop(3);
        };
        EXPECT_TRUE(Eventually(fits)) << size << ": " << Area(kGreen).left << "-" << Area(kGreen).right;
    }
}

TEST_F(RealImage, I05_ClickingAnImage) {
    Show("a\n\n[![x](green.bmp)](other.md)\n\nb\n");
    ASSERT_TRUE(Shows(kGreen));
    const RECT area = Area(kGreen);
    const int x = (area.left + area.right) / 2, y = (area.top + area.bottom) / 2;
    e.Click(x, y);
    EXPECT_TRUE(Eventually([&] { return e.CaretLine() == 2; }));
    e.GoTo(0);
    Sleep(DoubleClickTime() + 100);
    e.Clicks(x, y, 2);
    EXPECT_TRUE(Eventually([&] { return npp_->Title().find("other.md") != std::string::npos; })) << npp_->Title();
}

TEST_F(RealImage, I06_ChangedFile) {
    std::ofstream(npp_->Folder() / "changing.bmp", std::ios::binary) << Bitmap(120, 90, kGreen);
    Show("a\n\n![x](changing.bmp)\n\nb\n");
    ASSERT_TRUE(Shows(kGreen));
    const int rows = e.ExtraRows(2);
    std::ofstream(npp_->Folder() / "changing.bmp", std::ios::binary) << Bitmap(120, 180, kOrange);
    e.GoTo(1);
    EXPECT_TRUE(Shows(kOrange));
    EXPECT_EQ(Area(kGreen).right, 0);
    EXPECT_TRUE(Eventually([&] { return e.ExtraRows(2) > rows; }));
}

TEST_F(RealImage, I07_Svg) {
    const Listener server;
    ASSERT_NE(server.port, 0);
    const std::string url = "http://127.0.0.1:" + std::to_string(server.port) + "/a";
    const auto write = [&](const char* name, const std::string& content) { std::ofstream(npp_->Folder() / name, std::ios::binary) << content; };
    const std::string start = "<?xml version=\"1.0\"?>\n<svg xmlns=\"http://www.w3.org/2000/svg\" ", green = "<rect id=\"r\" width=\"80\" height=\"40\" fill=\"rgb(10,200,30)\"/>";
    write("a.svg", start + "width=\"80\" height=\"40\">" + green + "</svg>");
    // Neither the script nor the addresses are used.
    write("b.svg", start + "width=\"80\" height=\"40\" onload=\"document.getElementById('r').setAttribute('fill','rgb(250,120,10)')\"><style>@import url(" + url +
                       ");</style>" + green + "<image href=\"" + url + "\" width=\"9\" height=\"9\"/><script href=\"" + url + "\"/><script>document.getElementById('r')"
                       ".setAttribute('fill','rgb(250,120,10)'); fetch('" + url + "')</script></svg>");
    write("c.svg", start + "viewBox=\"0 0 80 8\"><rect width=\"80\" height=\"8\" fill=\"rgb(10,200,30)\"/></svg>");
    write("d.svg", start + "width=\"80\"><rect></svg>");
    LONG width = 0;
    for (const char* name : {"a.svg", "b.svg"}) {
        Show(std::string("a\n\n![x](") + name + ")\n\nb\n");
        ASSERT_TRUE(Eventually([&] { return Area(kGreen).right > 0; }, 20000)) << name;
        const RECT area = Area(kGreen);
        width = area.right - area.left;
        EXPECT_NEAR(width, 2 * (area.bottom - area.top), 2) << name;
        EXPECT_EQ(Area(kOrange).right, 0) << "the script has run";
        EXPECT_LE(area.bottom, e.LineTop(3)) << name;
        Show("a\n");
        ASSERT_TRUE(Eventually([&] { return Area(kGreen).right == 0; }));
    }
    EXPECT_FALSE(server.Called(1)) << "something was requested";
    // Without a size of its own, it is as wide as the window, as in a web page.
    Show("a\n\n![x](c.svg)\n\nb\n");
    for (const int size : {900, 600}) {
        npp_->Resize(size, 900);
        EXPECT_TRUE(Eventually([&] {
            RECT rc{};
            GetClientRect(e.Handle(), &rc);
            const RECT area = Area(kGreen);
            return area.right - area.left > (rc.right - e.TextLeft()) * 9 / 10 && area.right < rc.right;
        }, 10000)) << size;
    }
    Show("a\n\n![x](d.svg)\n\nb\n");
    Sleep(700);
    EXPECT_EQ(e.ExtraRows(2), 0) << "not valid";
}

TEST_F(RealImage, I08_SideBySide) {
    // On one line, and on the next line of the paragraph
    for (const char* text : {"a\n\n![x](green.bmp) [![x](orange.bmp)](other.md)\n\nb\n", "a\n\n![x](green.bmp)\n[![x](orange.bmp)](other.md)\n\nb\n"}) {
        Show(text);
        ASSERT_TRUE(Shows(kGreen) && Shows(kOrange)) << text;
        const sptr_t last = e(SCI_GETLINECOUNT) - 4;
        const RECT green = Area(kGreen), orange = Area(kOrange);
        EXPECT_GT(orange.left, green.right) << text;
        EXPECT_LT(orange.left, green.right + e.LineHeight()) << text;
        EXPECT_EQ(orange.bottom, green.bottom) << text;
        EXPECT_LE(green.bottom, e.LineTop(last + 1)) << text;
        // The caret on any of the lines moves all below the last one.
        for (sptr_t line = 2; line <= last; ++line) {
            e.GoTo(line);
            EXPECT_TRUE(Eventually([&] {
                const int top = e.LineTop(last) + e.LineHeight();
                const RECT first = Area(kGreen), second = Area(kOrange);
                return first.right && second.right && first.top >= top && second.top >= top && first.bottom <= e.LineTop(last + 1);
            })) << text;
            e.GoTo(0);
            EXPECT_TRUE(Eventually([&] { return Area(kGreen).bottom == green.bottom; })) << text;
        }
    }
    // Each image has its own link.
    e.GoTo(0);
    Sleep(DoubleClickTime() + 100);
    ASSERT_TRUE(Shows(kOrange));
    const RECT orange = Area(kOrange);
    e.Click((orange.left + orange.right) / 2, (orange.top + orange.bottom) / 2);
    EXPECT_TRUE(Eventually([&] { return e.CaretLine() == 3; }));
    e.GoTo(0);
    Sleep(DoubleClickTime() + 100);
    e.Clicks((orange.left + orange.right) / 2, (orange.top + orange.bottom) / 2, 2);
    EXPECT_TRUE(Eventually([&] { return npp_->Title().find("other.md") != std::string::npos; })) << npp_->Title();
}

TEST_F(RealImage, I08_RowsAndMissingImages) {
    const auto below = [&](const std::string& text) {
        Show(text);
        EXPECT_TRUE(Shows(kGreen) && Shows(kOrange)) << text;
        return Area(kOrange).top >= Area(kGreen).bottom && Area(kOrange).bottom <= e.LineTop(e(SCI_GETLINECOUNT) - 3);
    };
    EXPECT_TRUE(below("a\n\n![x](green.bmp)  \n![x](orange.bmp)\n\nb\n")) << "line break";
    EXPECT_FALSE(below("a\n\n![x](green.bmp)\n![x](orange.bmp)\n\nb\n"));
    EXPECT_TRUE(below("a\n\n![x](wide.bmp) ![x](orange.bmp)\n\nb\n")) << "no more space";
    // A missing image does not hide the others, and its text takes its place.
    Show("a\n\n![x](green.bmp)![x](orange.bmp)\n\nb\n");
    ASSERT_TRUE(Shows(kOrange));
    const LONG left = Area(kOrange).left;
    Show("a\n\n![x](green.bmp)![missing image](no.png)![x](orange.bmp)\n\nb\n");
    ASSERT_TRUE(Shows(kGreen) && Shows(kOrange));
    EXPECT_GT(Area(kOrange).left, left + e.LineHeight() * 2);
}

TEST_F(RealImage, I09_WebImages) {
    constexpr wchar_t kWeb[] = L"Load web images";
    EXPECT_FALSE(npp_->IsChecked(kWeb)) << "on at the start";
    const Listener plain, off, server, again;
    const auto image = [](const char* scheme, const Listener& l) { return std::string("![x](") + scheme + "://127.0.0.1:" + std::to_string(l.port) + "/a.png)\n\n"; };
    Show("a\n\n" + image("https", off) + image("http", plain));
    EXPECT_FALSE(off.Called(1)) << "requested without being turned on";
    npp_->Check(kWeb, true);
    Show("a\n\n" + image("https", server) + image("http", plain));
    ASSERT_TRUE(server.Called(5)) << "not requested";
    const SOCKET connection = server.Accept();
    char first = 0;
    EXPECT_EQ(recv(connection, &first, 1, 0), 1);
    EXPECT_EQ(first, 0x16) << "not encrypted";
    closesocket(connection);
    EXPECT_FALSE(plain.Called(1)) << "http was requested";
    EXPECT_EQ(e.ExtraRows(2), 0);
    EXPECT_FALSE(e.IsSource(2));
    // Files are shown as before.
    Show("a\n\n![x](green.bmp)\n\nb\n");
    EXPECT_TRUE(Shows(kGreen));
    npp_->Check(kWeb, false);
    EXPECT_FALSE(npp_->IsChecked(kWeb));
    Show("a\n\n" + image("https", again));
    EXPECT_FALSE(again.Called(1)) << "requested after being turned off";
}

// SPDX-License-Identifier: GPL-3.0-or-later
#include "real.h"

#include <algorithm>
#include <filesystem>
#include <fstream>

#include "markdown/markdown.h"

namespace real {

using namespace notepad;

std::string Document() {
    std::string text =
        "first line\n\n# Heading 1\ntext **bold** *italic* ~~old~~ [link](https://example.com)\n"
        "## Heading 2 with **bold**\ntext\n### Heading 3\n#### Heading 4\n##### Heading 5\n###### Heading 6\n\n"
        "- item\n- [x] done\n\n| a | b |\n|---|---|\n| 1 | 2 |\n| 3 | 4 |\n\n---\n\n```cpp\nint x;\n```\n";
    // Add enough lines to allow scrolling.
    for (int i = 24; i <= Last; ++i) text += i % 10 ? "line " + std::to_string(i) + "\n" : "# Heading at " + std::to_string(i) + "\n";
    return text;
}

int DoubleClickTime() { return static_cast<int>(GetDoubleClickTime()); }

void SaveFailure(const Notepad& npp) {
    const auto* info = testing::UnitTest::GetInstance()->current_test_info();
    const std::filesystem::path dir = TEST_OUTPUT;
    std::filesystem::create_directories(dir);
    const std::string name = std::string(info->test_suite_name()) + "." + info->name();
    std::ofstream state(dir / (name + ".txt"));
    for (int i = 0; i < info->result()->total_part_count(); ++i) {
        const auto& part = info->result()->GetTestPartResult(i);
        if (part.failed()) state << (part.file_name() ? part.file_name() : "") << ":" << part.line_number() << "\n" << part.message() << "\n\n";
    }
    int number = 0;
    for (const Editor& e : npp.Editors()) {
        // Draw with GDI instead of Direct2D for a moment so that the body is captured too.
        const auto technology = e(SCI_GETTECHNOLOGY);
        e(SCI_SETTECHNOLOGY, SC_TECHNOLOGY_DEFAULT);
        RedrawWindow(e.Handle(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        Sleep(200);
        e.Picture().Save(dir / (name + "." + std::to_string(number) + ".bmp"));
        e(SCI_SETTECHNOLOGY, technology);
        state << "editor " << number++ << ": caret line " << e.CaretLine() + 1 << ", first row " << e(SCI_GETFIRSTVISIBLELINE)
              << ", line height " << e.LineHeight() << ", zoom " << e(SCI_GETZOOM) << "\n  extra rows under lines:";
        for (sptr_t l = 0, n = e(SCI_GETLINECOUNT); l < n; ++l)
            if (e.ExtraRows(l)) state << " " << l + 1;
        state << "\n";
    }
}

void Real::SetUpTestSuite() { npp_ = std::make_unique<Notepad>(Options{.text = Document()}); }

void Real::TearDownTestSuite() { npp_.reset(); }

void Real::SetUp() {
    ASSERT_TRUE(npp_ && npp_->Started()) << "Notepad++ did not start";
    ASSERT_EQ(npp_->Editors().size(), 1u);
    e = npp_->Editors()[0];
    npp_->Check(kRender, true);
    npp_->Check(kReveal, true);
    npp_->Resize(900, 900);
    e(SCI_GOTOPOS, 0);
    e(SCI_SETFIRSTVISIBLELINE, 0);
    Sleep(DoubleClickTime() + 100);  // keeps the previous test's click from becoming a double-click
    ASSERT_TRUE(Eventually([&] { return e.ExtraRows(Heading1) == 1 && e.ExtraRows(Heading2) == 1; })) << "headings are not rendered";
}

void Real::TearDown() {
    if (npp_ && npp_->Started() && HasFailure()) SaveFailure(*npp_);
}

int Real::LongestLine(const Image& image, int y) const {
    const auto color = static_cast<COLORREF>(e(SCI_STYLEGETFORE, markdown::TableLineA));
    int best = 0, run = 0;
    for (int x = e.TextLeft(); x < image.width; ++x) best = std::max(best, run = image.At(x, y) == color ? run + 1 : 0);
    return best;
}

bool Real::HasTableLine(sptr_t line) const {
    const Image image = e.Picture();
    for (int y = e.LineTop(line), end = y + e.LineHeight(); y < end; ++y)
        if (LongestLine(image, y) > 40) return true;
    return false;
}

int Real::Bars(sptr_t line, bool bottom) const {
    const auto color = static_cast<COLORREF>(e(SCI_STYLEGETFORE, markdown::TableLineA));
    const Image image = e.Picture();
    const int y = e.LineTop(line) + (bottom ? e.LineHeight() - 3 : 2);
    int bars = 0;
    for (int x = e.TextLeft(); x < image.width; ++x) bars += image.At(x, y) == color && image.At(x - 1, y) != color;
    return bars;
}

void RealTextEdit::Show(const std::string& text) {
    e(SCI_DELETERANGE, 0, e(SCI_GETLENGTH));
    for (const char c : text) {
        if (c == '\n') e(SCI_NEWLINE);
        else SendMessageW(e.Handle(), WM_CHAR, static_cast<WPARAM>(c), 1);
    }
    e(SCI_SETFIRSTVISIBLELINE, 0);
}

void RealTextEdit::TearDown() {
    while (e(SCI_CANUNDO)) e(SCI_UNDO);
    EXPECT_EQ(e.Text(), Document());
    RealText::TearDown();
}

bool RealTextEdit::Hides(Sci_Position line) const {
    const auto start = e(SCI_POSITIONFROMLINE, line);
    return e(SCI_POINTXFROMPOSITION, 0, start) == e(SCI_POINTXFROMPOSITION, 0, start + 1);
}

void RealPicture::SetUpTestSuite() { npp_ = std::make_unique<Notepad>(Options{.text = "a\n"}); }

void RealPicture::TearDownTestSuite() { npp_.reset(); }

void RealPicture::SetUp() {
    ASSERT_TRUE(npp_ && npp_->Started());
    npp_->ShowTab(0);
    e = npp_->Editors()[0];
    npp_->Resize(900, 900);
}

void RealPicture::TearDown() {
    if (npp_ && npp_->Started() && HasFailure()) SaveFailure(*npp_);
}

void RealPicture::Show(const std::string& text) const {
    e(SCI_DELETERANGE, 0, e(SCI_GETLENGTH));
    e.Insert(0, text);
    e.GoTo(0);
    e(SCI_SETFIRSTVISIBLELINE, 0);
    Sleep(DoubleClickTime() + 100);
}

RECT RealPicture::Area(COLORREF color) const {
    const Image image = e.Picture();
    RECT area{image.width, image.height, 0, 0};
    for (LONG y = 0; y < image.height; ++y)
        for (LONG x = e.TextLeft(); x < image.width; ++x)
            if (image.At(x, y) == color) area = {std::min(area.left, x), std::min(area.top, y), std::max(area.right, x + 1), std::max(area.bottom, y + 1)};
    return area;
}

bool RealPicture::Shows(COLORREF color) const {
    return Eventually([&] { const RECT area = Area(color); return area.right > area.left; }, 20000);  // the browser may have to start first
}

Listener::Listener() {
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data)) return;
    server_ = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int size = sizeof address;
    if (bind(server_, reinterpret_cast<sockaddr*>(&address), size) || listen(server_, 5)) return;
    getsockname(server_, reinterpret_cast<sockaddr*>(&address), &size);
    port = ntohs(address.sin_port);
}

Listener::~Listener() {
    closesocket(server_);
    WSACleanup();
}

bool Listener::Called(long seconds) const {
    fd_set waiting;
    FD_ZERO(&waiting);
    FD_SET(server_, &waiting);
    const timeval limit{seconds, 0};
    return select(0, &waiting, nullptr, nullptr, &limit) != 0;
}

}  // namespace real

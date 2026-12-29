// SPDX-License-Identifier: GPL-3.0-or-later
// Mermaid diagrams, in a real Notepad++. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include <winsock2.h>

#include "real.h"

#include <gtest/gtest.h>

#include <tlhelp32.h>

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

using namespace notepad;
using namespace real;

namespace {

// When a process started, or 0 if that cannot be read. Windows uses process ids again, so a process
// can name as its parent an id that now belongs to a newer one.
ULONGLONG Started(DWORD id) {
    FILETIME start{}, end{}, kernel{}, user{};
    if (const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id)) {
        GetProcessTimes(process, &start, &end, &kernel, &user);
        CloseHandle(process);
    }
    return ULARGE_INTEGER{{start.dwLowDateTime, start.dwHighDateTime}}.QuadPart;
}

// Finds the processes that a process has started, and those that they have started.
std::vector<DWORD> Descendants(DWORD parent) {
    std::vector<DWORD> found = {parent};
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    for (size_t i = 0; i < found.size(); ++i) {
        PROCESSENTRY32W entry{sizeof entry};
        for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry))
            if (entry.th32ParentProcessID == found[i] && entry.th32ProcessID != found[i] && Started(entry.th32ProcessID) >= Started(found[i]))
                found.push_back(entry.th32ProcessID);
    }
    CloseHandle(snapshot);
    found.erase(found.begin());
    return found;
}

}  // namespace

namespace {

class RealDiagram : public RealPicture {
protected:
    // How many violet pixels these lines have. The boxes of a diagram have a border in that color.
    // On some desktops the text and the caret are in the picture too, and they have similar colors.
    int Violet(sptr_t first, sptr_t last) const {
        const Image image = e.Picture();
        int count = 0;
        for (int y = std::max(0, e.LineTop(first)), end = e.LineTop(last) + e.LineHeight() * (1 + e.ExtraRows(last)); y < end; ++y)
            for (int x = e.TextLeft(); x < image.width; ++x) {
                const COLORREF c = image.At(x, y);
                count += c != CLR_INVALID && std::abs(GetRValue(c) - 106) < 8 && std::abs(GetGValue(c) - 111) < 8 && std::abs(GetBValue(c) - 220) < 8;
            }
        return count;
    }
    // Right end of what is drawn in these lines
    int Right(sptr_t first, sptr_t last) const {
        const Image image = e.Picture();
        int right = 0;
        for (int y = e.LineTop(first), end = e.LineTop(last) + e.LineHeight() * (1 + e.ExtraRows(last)); y < end; ++y)
            for (int x = image.width - 1; x > right; --x)
                if (const COLORREF c = image.At(x, y); c != CLR_INVALID && GetBValue(c) > GetRValue(c) + 30) right = x;
        return right;
    }
    bool Drawn(sptr_t first, sptr_t last) const { return Eventually([&] { return Violet(first, last) > 100; }, 20000); }
};

const std::string kDiagram = "a\n\n```mermaid\ngraph TD\n  A --> B\n```\nafter\n";  // lines 2 to 5

}  // namespace

TEST_F(RealDiagram, D01_ShownInPlaceOfItsCode) {
    Show(kDiagram);
    EXPECT_TRUE(Drawn(2, 5));
    Show("a\n\n> ```mermaid\n> graph TD\n>   A --> B\n> ```\n\n- ```Mermaid x\n  graph TD\n  A --> B\n  ```\n");
    EXPECT_TRUE(Drawn(2, 5)) << "in a quote";
    EXPECT_TRUE(Drawn(7, 10)) << "in a list";
    Show("a\n\n```mermaid\ngraph TD\n  A --> B\n");
    Sleep(1500);
    EXPECT_EQ(Violet(2, 4), 0) << "not closed";
    Show("a\n\n```text\ngraph TD\n  A --> B\n```\n");
    Sleep(1500);
    EXPECT_EQ(Violet(2, 5), 0) << "another language";
}

TEST_F(RealDiagram, D02_SpaceBelowTheCode) {
    Show(kDiagram);
    ASSERT_TRUE(Drawn(2, 5));
    EXPECT_GT(e.ExtraRows(5), 2);
    for (const sptr_t line : {0, 1, 2, 3, 4, 6}) EXPECT_EQ(e.ExtraRows(line), 0) << line;
    EXPECT_EQ(e.Text(), kDiagram);
    // The space goes when the block is no longer a diagram.
    e(SCI_DELETERANGE, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, 2)) + 3, 7);
    EXPECT_TRUE(Eventually([&] { return e.ExtraRows(5) == 0; }));
    // A long code has room enough.
    std::string text = "a\n\n```mermaid\ngraph TD\n  A --> B\n";
    for (int i = 0; i < 25; ++i) text += "%% note\n";
    Show(text + "```\n");
    ASSERT_TRUE(Drawn(2, 30));
    EXPECT_EQ(e.ExtraRows(30), 0);
}

TEST_F(RealDiagram, D03_CodeWhileTheCaretIsInside) {
    Show(kDiagram);
    ASSERT_TRUE(Drawn(2, 5));
    const int rows = e.ExtraRows(5), after = e.LineTop(6);
    for (const sptr_t line : {2, 3, 4, 5}) {
        e.GoTo(line);
        EXPECT_TRUE(Eventually([&] { return Violet(2, 5) == 0; })) << line;
        EXPECT_EQ(e.ExtraRows(5), rows) << line;
        EXPECT_EQ(e.LineTop(6), after) << line;
    }
    // Two more levels make it taller, but only when the caret has left.
    e.Insert(e(SCI_GETLINEENDPOSITION, 4), " --> C --> D");
    Sleep(1000);
    EXPECT_EQ(e.ExtraRows(5), rows);
    e.GoTo(0);
    ASSERT_TRUE(Drawn(2, 5));
    EXPECT_TRUE(Eventually([&] { return e.ExtraRows(5) > rows + 4; })) << e.ExtraRows(5);
    // Selected
    e(SCI_SETSEL, 0, e(SCI_POSITIONFROMLINE, 4));
    EXPECT_TRUE(Eventually([&] { return Violet(2, 5) == 0; }));
}

TEST_F(RealDiagram, D04_ClickingADiagram) {
    Show(kDiagram);
    ASSERT_TRUE(Drawn(2, 5));
    const int x = e.TextLeft() + 40, height = e.LineHeight();
    for (const auto& [y, line] : {std::pair{e.LineTop(3) + height / 2, 3}, std::pair{e.LineTop(5) + height * 3, 5}}) {
        e.Click(x, y);
        EXPECT_TRUE(Eventually([&] { return e.CaretLine() == line; })) << e.CaretLine();
        EXPECT_TRUE(Eventually([&] { return Violet(2, 5) == 0; }));
        e.GoTo(0);
        ASSERT_TRUE(Drawn(2, 5));
        Sleep(DoubleClickTime() + 100);
    }
}

TEST_F(RealDiagram, D05_InvalidDiagramStaysCode) {
    Show("a\n\n```mermaid\ngraph TD\n  A --> ]]]\n```\n\n```mermaid\ngraph TD\n  X --> Y\n```\n");
    ASSERT_TRUE(Drawn(7, 10)) << "the diagram after it";
    EXPECT_EQ(Violet(2, 5), 0);
    EXPECT_EQ(e.ExtraRows(5), 0);
}

TEST_F(RealDiagram, D06_FitsTheWindow) {
    std::string text = "a\n\n```mermaid\ngraph LR\n";
    for (int i = 0; i < 12; ++i) text += "  N" + std::to_string(i) + "[Number " + std::to_string(i) + "] --> N" + std::to_string(i + 1) + "\n";
    Show(text + "```\n");
    const auto width = [&] {
        RECT rc{};
        GetClientRect(e.Handle(), &rc);
        return static_cast<int>(rc.right);
    };
    // The border of a diagram made smaller does not have its exact color, so wait for the width.
    ASSERT_TRUE(Eventually([&] { return Right(2, 16) > width() * 8 / 10; }, 20000));
    for (const int size : {900, 600, 1100}) {
        npp_->Resize(size, 900);
        EXPECT_TRUE(Eventually([&] { const int right = Right(2, 16); return right > width() * 8 / 10 && right < width(); }, 5000))
            << size << ": " << Right(2, 16) << " of " << width();
    }
}

TEST_F(RealDiagram, D07_NothingIsLoaded) {
    const Listener server;
    ASSERT_NE(server.port, 0);
    const std::string url = "http://127.0.0.1:" + std::to_string(server.port) + "/a.png";
    Show("a\n\n```mermaid\n%%{init: {\"securityLevel\": \"loose\", \"themeCSS\": \"rect { background: url(" + url + ") } @import url(" + url + ");\"}}%%\n"
         "graph TD\n  A[\"<img src='" + url + "' onerror='fetch(&quot;" + url + "&quot;)'>x\"] --> B@{ img: \"" + url + "\", w: 60, h: 60 }\n"
         "  click A \"" + url + "\"\n```\n\n```mermaid\ngraph TD\n  X --> Y\n```\n");
    ASSERT_TRUE(Drawn(9, 12)) << "the diagram after it";
    EXPECT_FALSE(server.Called(2)) << "something was requested";
}

TEST(RealDiagramBrowser, D08_StartsWithTheFirstDiagram) {
    Notepad npp({.text = "a\n\n" + std::string(100, '\n') + "```mermaid\ngraph TD\n  A --> B\n```\n"});
    ASSERT_TRUE(npp.Started());
    const Editor e = npp.Editors()[0];
    DWORD process = 0;
    GetWindowThreadProcessId(npp.Main(), &process);
    Sleep(2000);
    EXPECT_TRUE(Descendants(process).empty()) << "started before a diagram was visible";
    e(SCI_SETFIRSTVISIBLELINE, 90);
    ASSERT_TRUE(Eventually([&] { return e.ExtraRows(105) > 0; }, 20000));
    const std::vector<DWORD> browsers = Descendants(process);
    EXPECT_FALSE(browsers.empty());
    std::vector<HANDLE> handles;
    for (const DWORD id : browsers)
        if (const HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, id)) handles.push_back(h);
    const ULONGLONG closing = GetTickCount64();
    EXPECT_TRUE(npp.Close());
    EXPECT_LT(GetTickCount64() - closing, 3000u) << "Notepad++ waited for the browser";
    for (const HANDLE h : handles) {
        EXPECT_EQ(WaitForSingleObject(h, 10000), WAIT_OBJECT_0) << "a browser process is still there";
        CloseHandle(h);
    }
}

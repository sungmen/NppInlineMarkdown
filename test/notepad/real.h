// SPDX-License-Identifier: GPL-3.0-or-later
// What the tests with a real Notepad++ have in common: the document, the menu items and the test classes with a shared Notepad++
#pragma once
#include <winsock2.h>
#include <windows.h>

#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "notepad.h"

namespace real {

// Items of the plugin menu, languages and commands of Notepad++
constexpr wchar_t kRender[] = L"Render Markdown inline", kReveal[] = L"Show source on caret line";
constexpr wchar_t kMarkdown[] = L"Markdown (preinstalled)", kNormalText[] = L"None (Normal Text)";

// Line numbers in Document() (from 0)
enum Line { First, Blank, Heading1, Body, Heading2, Heading3 = 6, Heading4, Heading5, Heading6, Item = 11,
            Header = 14, Delimiter, Row1, Row2, AfterTable, Last = 18 + 80 };
// A document with a little of everything, long enough to be scrolled
std::string Document();
// Milliseconds within which two clicks are a double-click
int DoubleClickTime();
// Leaves the screen and the state of the editors in the TEST_OUTPUT folder.
void SaveFailure(const notepad::Notepad& npp);

// The whole group shares one Notepad++ with Document(), and every test puts it back in its initial state.
class Real : public testing::Test {
protected:
    static void SetUpTestSuite();
    static void TearDownTestSuite();
    void SetUp() override;
    void TearDown() override;

    // Length of the longest run of the table line color at height y
    int LongestLine(const notepad::Image& image, int y) const;
    // Whether this line has a horizontal table line
    bool HasTableLine(sptr_t line) const;
    // How many vertical table lines cross this line, near its top or its bottom, where there is no text
    int Bars(sptr_t line, bool bottom = false) const;

    inline static std::unique_ptr<notepad::Notepad> npp_;
    notepad::Editor e;
};
class RealText : public Real {};

// Tests that write their own document and undo it at the end
class RealTextEdit : public RealText {
protected:
    // Types the document, and leaves the caret on the last line.
    void Show(const std::string& text);
    void TearDown() override;
    // Whether the first character of a line is hidden
    bool Hides(Sci_Position line) const;
};

// Tests of what is drawn in place of its source. The group shares one Notepad++, and every test shows its own document.
class RealPicture : public testing::Test {
protected:
    static constexpr COLORREF kGreen = RGB(10, 200, 30), kOrange = RGB(250, 120, 10);
    static void SetUpTestSuite();
    static void TearDownTestSuite();
    void SetUp() override;
    void TearDown() override;

    // Replaces the document, and puts the caret on the first line.
    void Show(const std::string& text) const;
    // Where this color is on screen
    RECT Area(COLORREF color) const;
    // Waits until this color is on screen.
    bool Shows(COLORREF color) const;

    inline static std::unique_ptr<notepad::Notepad> npp_;
    notepad::Editor e;
};

// Waits for connections, to see whether anything is requested
class Listener {
public:
    Listener();
    ~Listener();
    Listener(const Listener&) = delete;
    Listener& operator=(const Listener&) = delete;
    // Waits for a connection.
    bool Called(long seconds) const;
    // Takes the connection, which the caller must close.
    SOCKET Accept() const { return accept(server_, nullptr, nullptr); }

    int port = 0;

private:
    SOCKET server_ = INVALID_SOCKET;
};

}  // namespace real

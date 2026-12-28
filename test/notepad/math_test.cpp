// SPDX-License-Identifier: GPL-3.0-or-later
// Formulas, in a real Notepad++. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include "real.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace notepad;
using namespace real;

namespace {

class RealMath : public RealPicture {
protected:
    // A formula that is a box in this color. The size is in em, the size of the text.
    static std::string Box(const char* size = "{9em}{6em}", const char* color = "10,200,30") {
        return "\\color[RGB]{" + std::string(color) + "}{\\rule" + size + "}";
    }
    int Width() const {
        RECT rc{};
        GetClientRect(e.Handle(), &rc);
        return static_cast<int>(rc.right);
    }
};

const std::string kFormulaAfter = "$$\\color[RGB]{250,120,10}{\\rule{5em}{5em}}$$\n";  // shows that the formula before it was handled

}  // namespace

TEST_F(RealMath, M01_ShownInPlaceOfItsSource) {
    const std::string box = Box();
    for (const std::string& text : {"a\n\n$$" + box + "$$\n\nb\n", "a\n\n$$\n" + box + "\n$$\n\nb\n", "a\n\n> $$" + box + "$$\n\nb\n",
                                    "a\n\n```math\n" + box + "\n```\n\nb\n", "a\n\n- $$" + box + "$$\n\nb\n", "a\n\n1. x\n\n   $$\n   " + box + "\n   $$\n\nb\n",
                                    "a\n\n- ```math\n  " + box + "\n  ```\n\nb\n"}) {
        Show(text);
        ASSERT_TRUE(Shows(kGreen)) << text;
        const RECT area = Area(kGreen);
        const sptr_t after = e(SCI_GETLINECOUNT) - 2;
        EXPECT_GE(area.top, e.LineTop(2)) << text;
        EXPECT_LE(area.bottom, e.LineTop(after)) << text;
        EXPECT_NEAR(static_cast<double>(area.right - area.left) / (area.bottom - area.top), 1.5, 0.1) << text;
        EXPECT_EQ(e.Text(), text);
        Show("a\n");
        ASSERT_TRUE(Eventually([&] { return Area(kGreen).right == 0; }));
    }
    for (const std::string& text : {"$$" + box + "$$ x $$" + box + "$$\n", "x $$" + box + "$$\n", "x $`" + box + "`$\n"}) {
        Show("a\n\n" + text + "\n" + kFormulaAfter);
        ASSERT_TRUE(Shows(kOrange)) << text;
        EXPECT_EQ(Area(kGreen).right, 0) << text;
        EXPECT_EQ(e.ExtraRows(2), 0) << text;
    }
}

TEST_F(RealMath, M01_SeveralInAParagraph) {
    const std::string green = "$$" + Box() + "$$", orange = "$$" + Box("{3em}{2em}", "250,120,10") + "$$";
    for (const std::string& between : {" ", "\n"}) {
        Show("a\n\n" + green + between + orange + "\n\nb\n");
        ASSERT_TRUE(Shows(kGreen) && Shows(kOrange)) << between;
        const RECT first = Area(kGreen), second = Area(kOrange);
        const sptr_t last = between == " " ? 2 : 3;
        EXPECT_GE(first.top, e.LineTop(2));
        EXPECT_GE(second.top, first.bottom);
        EXPECT_LE(second.bottom, e.LineTop(last + 2));
        EXPECT_NEAR((first.left + first.right) / 2, (second.left + second.right) / 2, 2);
        EXPECT_NEAR(static_cast<double>(second.right - second.left) / (first.right - first.left), 1. / 3, 0.03);
        for (sptr_t line = 2; line <= last; ++line) {
            e.GoTo(line);
            EXPECT_TRUE(Eventually([&] {
                const RECT upper = Area(kGreen), lower = Area(kOrange);
                return upper.right && lower.right && upper.top >= e.LineTop(last) + e.LineHeight() && lower.bottom <= e.LineTop(last + 1);
            })) << line;
            e.GoTo(0);
            EXPECT_TRUE(Eventually([&] { const RECT now = Area(kOrange); return EqualRect(&now, &second); })) << line;
        }
        // One that is not valid
        Show("a\n\n" + green + between + "$$\\nosuchcommand$$\n\n" + kFormulaAfter);
        ASSERT_TRUE(Shows(kOrange));
        EXPECT_EQ(Area(kGreen).right, 0) << between;
        EXPECT_EQ(e.ExtraRows(last), 0) << between;
    }
}

TEST_F(RealMath, M02_AtTheTextOfAListItem) {
    const std::string box = Box();
    for (const auto& [text, line, column] : {std::tuple{"a\n\n- $$" + box + "$$\n\nb\n", 2, 2}, {"a\n\n- x\n\n  $$\n  " + box + "\n  $$\n\nb\n", 4, 2},
                                             {"a\n\n- x\n  - $$" + box + "$$\n\nb\n", 3, 4}, {"a\n\n- ```math\n  " + box + "\n  ```\n\nb\n", 2, 2}}) {
        Show(text);
        ASSERT_TRUE(Shows(kGreen)) << text;
        const auto left = static_cast<double>(e(SCI_POINTXFROMPOSITION, 0, e(SCI_POSITIONFROMLINE, line) + column));
        EXPECT_NEAR(static_cast<double>(Area(kGreen).left), left, 5) << text;
    }
}

TEST_F(RealMath, M02_CenteredInTheSizeOfTheText) {
    Show("a\n\n$$" + Box() + "$$\n\nb\n");
    ASSERT_TRUE(Shows(kGreen));
    const RECT area = Area(kGreen);
    EXPECT_NEAR((area.left + area.right) / 2, (e.TextLeft() + Width()) / 2, 12);
    const double em = static_cast<double>(e(SCI_STYLEGETSIZE, STYLE_DEFAULT)) * GetDpiForWindow(e.Handle()) / 72;
    EXPECT_NEAR(area.right - area.left, em * 9, 4);
    // Larger text
    e(SCI_SETZOOM, 6);
    EXPECT_TRUE(Eventually([&] { const RECT now = Area(kGreen); return now.right - now.left > (area.right - area.left) * 13 / 10; }));
    e(SCI_SETZOOM, 0);
    EXPECT_TRUE(Eventually([&] { const RECT now = Area(kGreen); return EqualRect(&now, &area); }));
    // The color of the text
    const sptr_t color = e(SCI_STYLEGETFORE, STYLE_DEFAULT);
    e(SCI_STYLESETFORE, STYLE_DEFAULT, kOrange);
    Show("a\n\n$$\\Huge\\blacksquare$$\n\nb\n");
    EXPECT_TRUE(Shows(kOrange));
    e(SCI_STYLESETFORE, STYLE_DEFAULT, color);
    // A wide formula and one with a number at the right end, in windows of several sizes
    const std::string tagged = "a\n\n$$x \\tag{" + std::string("$\\color[RGB]{10,200,30}{\\rule{2em}{2em}}$") + "}$$\n\nb\n";
    for (const std::string& text : {"a\n\n$$" + Box("{200em}{20em}") + "$$\n\nb\n", tagged}) {
        npp_->Resize(900, 900);
        Show(text);
        ASSERT_TRUE(Shows(kGreen)) << text;
        for (const int size : {900, 600, 1100}) {
            npp_->Resize(size, 900);
            EXPECT_TRUE(Eventually([&] { const LONG right = Area(kGreen).right; return right > Width() * 9 / 10 && right < Width(); }, 5000))
                << size << ": " << Area(kGreen).right << " of " << Width() << text;
        }
    }
}

TEST_F(RealMath, M03_BelowItsSourceOnTheCaretLines) {
    const std::string box = Box();
    const std::pair<std::string, sptr_t> cases[] = {{"a\n\n$$" + box + "$$\n\nb\n", 2}, {"a\n\n$$\n" + box + "\n$$\n\nb\n", 4}, {"a\n\n```math\n" + box + "\n```\n\nb\n", 4}};
    for (const auto& [text, last] : cases) {
        Show(text);
        ASSERT_TRUE(Shows(kGreen)) << text;
        const int rows = e.ExtraRows(last);
        EXPECT_GT(rows, 0) << text;
        const RECT before = Area(kGreen);
        const auto formula = [&] {
            return Eventually([&] { const RECT area = Area(kGreen); return e.ExtraRows(last) == rows && EqualRect(&area, &before); });
        };
        const int lines = static_cast<int>(last) - 1;  // of the source
        const auto below = [&, last = last] {
            return Eventually([&] {
                const RECT area = Area(kGreen);
                return area.right - area.left == before.right - before.left && area.bottom - area.top == before.bottom - before.top &&
                       e.ExtraRows(last) == rows + lines && area.top >= e.LineTop(last) + e.LineHeight() && area.bottom <= e.LineTop(last + 1);
            });
        };
        for (sptr_t line = 2; line <= last; ++line) {
            e.GoTo(line);
            EXPECT_TRUE(below()) << line << text;
            e.GoTo(0);
            EXPECT_TRUE(formula()) << line << text;
        }
        // With the keyboard from below, and selected
        e.GoTo(last + 1);
        EXPECT_TRUE(formula()) << text;
        e.Key(VK_UP);
        EXPECT_TRUE(below()) << "up" << text;
        e(SCI_SETSEL, 0, e(SCI_POSITIONFROMLINE, last + 1));
        EXPECT_TRUE(below()) << "selected" << text;
        e.GoTo(0);
        EXPECT_TRUE(formula()) << text;
        // While it is not valid, the last one stays.
        const auto at = static_cast<sptr_t>(text.find(box));
        e(SCI_GOTOPOS, static_cast<uptr_t>(at));
        ASSERT_TRUE(below());
        e.Insert(at, "\\nosuch");
        Sleep(1000);
        EXPECT_TRUE(below()) << "not valid" << text;
        e.GoTo(0);
        EXPECT_TRUE(Eventually([&] { return Area(kGreen).right == 0 && e.ExtraRows(last) == 0; })) << text;
        e(SCI_DELETERANGE, static_cast<uptr_t>(at), 7);
        EXPECT_TRUE(formula()) << text;
        // The formula follows what is typed.
        const std::string wider = "\\color[RGB]{250,120,10}{\\rule{5em}{12em}}";
        e(SCI_GOTOPOS, static_cast<uptr_t>(at));
        ASSERT_TRUE(below());
        e.Insert(at, wider);
        EXPECT_TRUE(Eventually([&] { return Area(kOrange).top >= e.LineTop(last) + e.LineHeight() && Area(kOrange).right > 0; })) << text;
        e.GoTo(0);
        EXPECT_TRUE(Eventually([&] { return Area(kOrange).right > 0 && e.ExtraRows(last) > rows; })) << text;
        npp_->Check(kRender, false);
        EXPECT_EQ(e.ExtraRows(last), 0);
        npp_->Check(kRender, true);
    }
}

TEST_F(RealMath, M04_ClickingAFormula) {
    Show("a\n\n$$\n" + Box() + "\n$$\n\nb\n");
    ASSERT_TRUE(Shows(kGreen));
    const RECT area = Area(kGreen);
    for (const auto& [y, line] : {std::pair{e.LineTop(3) + e.LineHeight() / 2, 3}, std::pair{static_cast<int>(area.bottom) - 4, 4}}) {
        e.Click(area.left + 10, y);
        EXPECT_TRUE(Eventually([&] { return e.CaretLine() == line; })) << e.CaretLine();
        EXPECT_TRUE(Eventually([&] { return Area(kGreen).top >= e.LineTop(4) + e.LineHeight(); }));
        e.GoTo(0);
        ASSERT_TRUE(Eventually([&] { const RECT now = Area(kGreen); return EqualRect(&now, &area); }));
        Sleep(DoubleClickTime() + 100);
    }
}

TEST_F(RealMath, M05_InvalidFormulaStaysSource) {
    for (const char* bad : {"{", "\\nosuchcommand", "}", "\\begin{pmatrix}", "\\def\\a{\\a\\a}\\a"}) {
        Show("a\n\n$$" + Box() + bad + "$$\n\n" + kFormulaAfter);
        ASSERT_TRUE(Shows(kOrange)) << bad;
        EXPECT_EQ(Area(kGreen).right, 0) << bad;
        EXPECT_EQ(e.ExtraRows(2), 0) << bad;
    }
}

TEST_F(RealMath, M06_NothingIsLoaded) {
    const Listener server;
    ASSERT_NE(server.port, 0);
    const std::string url = "http://127.0.0.1:" + std::to_string(server.port) + "/a.png";
    for (const std::string& bad : {"\\href{" + url + "}{x}", std::string("\\style{color:red}{x}"), std::string("\\class{a}{x}"), "\\require{" + url + "}",
                                   "\\mmlToken{mi}[style=\"background:url(" + url + ")\"]{x} \\nosuchcommand"}) {
        Show("a\n\n$$" + Box() + bad + "$$\n\n" + kFormulaAfter);
        ASSERT_TRUE(Shows(kOrange)) << bad;
        EXPECT_EQ(Area(kGreen).right, 0) << bad;
    }
    Show("a\n\n$$\\mmlToken{mi}[style=\"background:url(" + url + ")\"]{x}$$\n\n$$\\text{<img src=\"" + url + "\">}$$\n\n" + kFormulaAfter);
    ASSERT_TRUE(Shows(kOrange));
    EXPECT_FALSE(server.Called(2)) << "something was requested";
    // A command of another formula
    Show("a\n\n$$\\newcommand{\\mine}{" + Box("{2em}{2em}", "250,120,10") + "}\\mine$$\n");
    ASSERT_TRUE(Shows(kOrange));
    Show("a\n\n$$" + Box() + "\\mine$$\n\n" + kFormulaAfter + "\n");
    ASSERT_TRUE(Shows(kOrange));
    EXPECT_EQ(Area(kGreen).right, 0);
}

TEST_F(RealMath, M08_LinesOfATable) {
    const std::string box = Box("{4em}{4em}"), row = box + " & " + box + " \\\\ ";
    e(SCI_SETZOOM, 10);
    for (const bool dashed : {false, true}) {
        Show("a\n\n$$\\color[RGB]{250,120,10}{\\begin{array}{|c" + std::string(dashed ? ":" : "|") + "c|} \\hline " + row +
             (dashed ? "\\hdashline " : "\\hline ") + row + "\\hline \\end{array}}$$\n\nb\n");
        ASSERT_TRUE(Shows(kOrange)) << dashed;
        ASSERT_TRUE(Shows(kGreen)) << "covered by the frame " << dashed;
        const RECT frame = Area(kOrange), inside = Area(kGreen);
        EXPECT_TRUE(frame.left < inside.left && frame.top < inside.top && frame.right > inside.right && frame.bottom > inside.bottom) << dashed;

        // The line in the middle, between the cells: its longest part without a gap
        const Image image = e.Picture();
        const auto longest = [&](bool down) {
            const LONG middle = down ? (inside.left + inside.right) / 2 : (inside.top + inside.bottom) / 2;
            const LONG from = down ? inside.top : inside.left, to = down ? inside.bottom : inside.right;
            LONG best = 0;
            for (LONG across = middle - 6; across <= middle + 6; ++across)
                for (LONG along = from, run = 0; along < to; ++along) {
                    run = GetBValue(down ? image.At(across, along) : image.At(along, across)) < 180 ? run + 1 : 0;  // the edges of a line are paler
                    best = std::max(best, run);
                }
            return static_cast<double>(best) / (to - from);
        };
        for (const bool down : {false, true}) {
            if (dashed) EXPECT_TRUE(longest(down) > 0 && longest(down) < 0.2) << down << ": " << longest(down);
            else EXPECT_GT(longest(down), 0.95) << down;
        }
    }
    e(SCI_SETZOOM, 0);
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Headings, in a real Notepad++. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include "real.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "markdown/markdown.h"

using namespace notepad;
using namespace real;

namespace {

class RealHeading : public Real {
protected:
    // Heading bands have no color by default.
    static void SetUpTestSuite() {
        std::string settings = "{\"custom\":{";
        for (int i = 1; i <= 6; ++i)
            settings += (i > 1 ? ",\"heading" : "\"heading") + std::to_string(i) + "\":{\"color\":\"red\",\"background\":\"red\",\"tint\":14}";
        npp_ = std::make_unique<Notepad>(Options{.settings = settings + "}}", .text = Document()});
    }
};

// The heading as drawn: everything in its rows that is not in the color of the background at the right end
struct Ink {
    int left = 0, right = 0, top = 0, bottom = 0;
};
Ink InkOf(const Editor& e, sptr_t line) {
    const Image image = e.Picture();
    const int end = image.width - 40, top = e.LineTop(line);
    Ink ink{end, 0, top + 2 * e.LineHeight(), 0};
    for (int y = top; y < top + (1 + e.ExtraRows(line)) * e.LineHeight(); ++y)
        for (int x = e.TextLeft(); x < end; ++x)
            if (image.At(x, y) != image.At(end, y)) ink = {std::min(ink.left, x), std::max(ink.right, x), std::min(ink.top, y), std::max(ink.bottom, y)};
    return ink;
}

}  // namespace

TEST_F(RealHeading, H03_LargeHeadingTakesTwoRows) {
    const auto lines = e(SCI_GETLINECOUNT);
    EXPECT_EQ(e.ExtraRows(Heading1), 1);
    EXPECT_EQ(e.LineTop(Body) - e.LineTop(Heading1), 2 * e.LineHeight());
    EXPECT_EQ(e(SCI_GETLINECOUNT), lines);
    EXPECT_EQ(e.Text(), Document());
}

TEST_F(RealHeading, H04_LowerLevelsNeverTakeMoreRows) {
    const sptr_t lines[] = {Heading1, Heading2, Heading3, Heading4, Heading5, Heading6};
    for (size_t i = 1; i < std::size(lines); ++i) EXPECT_LE(e.ExtraRows(lines[i]), e.ExtraRows(lines[i - 1])) << "level " << i + 1;
    EXPECT_EQ(e.ExtraRows(Heading5), 0);
    EXPECT_EQ(e.ExtraRows(Heading6), 0);
}

TEST_F(RealHeading, H05_BandIsCentered) {
    const Image image = e.Picture();
    const int x = image.width - 40, height = e.LineHeight();
    int level = 1;
    for (const sptr_t line : {Heading1, Heading2, Heading3}) {
        const auto band = static_cast<COLORREF>(e(SCI_STYLEGETBACK, static_cast<uptr_t>(markdown::Heading1 + level - 1)));
        const int top = e.LineTop(line), bottom = top + 2 * height;
        int first = bottom, last = top - 1;
        for (int y = top; y < bottom; ++y)
            if (image.At(x, y) == band) first = std::min(first, y), last = y;
        ASSERT_LT(first, last) << "no band for level " << level;
        EXPECT_GT(last - first + 1, height) << "level " << level;
        EXPECT_LE(std::abs((first - top) - (bottom - 1 - last)), 1)
            << "level " << level << ": " << first - top << " above, " << bottom - 1 - last << " below";
        ++level;
    }
}

TEST_F(RealHeading, H06_CaretHeadingStaysLarge) {
    e(SCI_SETCARETPERIOD, 0);
    ASSERT_TRUE(Eventually([&] { return npp_->HasOverlay(); }));
    const Ink before = InkOf(e, Heading2);
    ASSERT_GT(before.bottom - before.top, e.LineHeight() * 8 / 10);
    const double width = static_cast<double>(e(SCI_POINTXFROMPOSITION, 0, 10) - e.TextLeft()) / 10;
    e.GoTo(Body);
    e.Key(VK_DOWN);
    ASSERT_TRUE(Eventually([&] { return e.CaretLine() == Heading2; }));
    // Only its mark appears, in the size of the text: "## ", where nothing was shown before.
    EXPECT_TRUE(Eventually([&] { return std::abs(InkOf(e, Heading2).right - before.right - 3 * 1.6 * width) < 3; })) << InkOf(e, Heading2).right << " after " << before.right;
    EXPECT_EQ(e.ExtraRows(Heading2), 1);
    EXPECT_EQ(e.LineTop(Heading2 + 1) - e.LineTop(Heading2), 2 * e.LineHeight());
    // A heading keeps the marks inside it hidden.
    e.GoTo(Heading2);
    const auto bold = e(SCI_POSITIONFROMLINE, Heading2) + 18;
    EXPECT_TRUE(Eventually([&] { return !e.IsSource(Heading2) && e(SCI_STYLEGETVISIBLE, static_cast<uptr_t>(e(SCI_GETSTYLEAT, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, Heading2))))); }));
    e(SCI_GOTOPOS, static_cast<uptr_t>(bold));
    EXPECT_TRUE(Eventually([&] { return e.IsSource(Heading2); }));
    e.GoTo(Body);
    EXPECT_TRUE(Eventually([&] { return InkOf(e, Heading2).right == before.right; })) << "the mark is hidden again";
    e(SCI_SETCARETPERIOD, 500);
}

TEST_F(RealHeading, H07_LinesStayWhereTheyAre) {
    const int top = e.LineTop(Heading6);
    for (const sptr_t line : {Heading1, Body, Heading2, Heading3, Blank}) {
        e.GoTo(line);
        Sleep(200);
        EXPECT_EQ(e.LineTop(Heading6), top) << line;
    }
}

TEST_F(RealHeading, H07_WholeHeadingAtTheBottom) {
    npp_->Resize(700, 420);
    Sleep(200);
    e.GoTo(30);
    const auto rows = e(SCI_LINESONSCREEN);
    e(SCI_SETFIRSTVISIBLELINE, static_cast<uptr_t>(e(SCI_VISIBLEFROMDOCLINE, 40) - rows + 1));  // its first row is the last on screen
    e(SCI_GOTOPOS, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, 40)));
    EXPECT_TRUE(Eventually([&] { return e.LineTop(40) + 2 * e.LineHeight() <= rows * e.LineHeight() && e.LineTop(40) >= 0; })) << e.LineTop(40);
}

TEST_F(RealHeading, H08_ClickMovesNothing) {
    const int x = e.TextLeft() + 60, y = e.LineTop(Heading2) + e.LineHeight() / 2, below = e.LineTop(Heading3);
    e.MouseDown(x, y);
    Sleep(200);
    EXPECT_EQ(e.CaretLine(), Heading2);
    EXPECT_EQ(e.LineTop(Heading3), below);
    e.MouseUp(x, y);
    Sleep(DoubleClickTime() + 200);
    EXPECT_EQ(e.LineTop(Heading3), below);
}

TEST_F(RealHeading, H16_CaretAndSelectionInTheEnlargedText) {
    const double width = static_cast<double>(e(SCI_POINTXFROMPOSITION, 0, 10) - e.TextLeft()) / 10;
    const auto start = e(SCI_POSITIONFROMLINE, Heading1);
    ASSERT_TRUE(Eventually([&] { return e(SCI_GETFOCUS) != 0; }));
    e(SCI_SETCARETPERIOD, 0);
    const auto old = e(SCI_GETCARETFORE);
    const COLORREF mine = RGB(200, 20, 220);
    e(SCI_SETCARETFORE, mine);
    // Where this color is in the heading
    const auto area = [&](COLORREF color) {
        const Image image = e.Picture();
        RECT found{image.width, image.height, 0, 0};
        for (LONG y = e.LineTop(Heading1); y < e.LineTop(Body); ++y)
            for (LONG x = e.TextLeft() - 1; x < image.width - 40; ++x)
                if (image.At(x, y) == color) found = {std::min(found.left, x), std::min(found.top, y), std::max(found.right, x + 1), std::max(found.bottom, y + 1)};
        return found;
    };
    for (const int column : {0, 2, 6, 11}) {
        e(SCI_GOTOPOS, static_cast<uptr_t>(start + column));
        EXPECT_TRUE(Eventually([&] {
            const RECT caret = area(mine);
            return caret.right > caret.left && std::abs(caret.left - e.TextLeft() - width * 1.8 * column) < 3 && caret.bottom - caret.top > e.LineHeight() * 3 / 2;
        })) << column << ": " << area(mine).left - e.TextLeft();
    }
    // It blinks.
    e(SCI_SETCARETPERIOD, 300);
    e(SCI_GOTOPOS, static_cast<uptr_t>(start + 6));
    EXPECT_TRUE(Eventually([&] { return area(mine).right == 0; }));
    EXPECT_TRUE(Eventually([&] { return area(mine).right != 0; }));
    e(SCI_SETCARETPERIOD, 0);
    // Selected text
    e(SCI_SETSEL, static_cast<uptr_t>(start + 2), start + 9);
    const auto back = static_cast<COLORREF>(e(SCI_GETELEMENTCOLOUR, SC_ELEMENT_SELECTION_BACK) & 0xFFFFFF);
    EXPECT_TRUE(Eventually([&] {
        const RECT found = area(back);
        return std::abs(found.left - e.TextLeft() - width * 1.8 * 2) < 3 && std::abs(found.right - e.TextLeft() - width * 1.8 * 9) < 4;
    })) << area(back).left - e.TextLeft() << "-" << area(back).right - e.TextLeft();
    EXPECT_EQ(e.ExtraRows(Heading1), 1);
    // Shift with a click extends it. The key state is not sent, so only the message has it.
    SendMessageW(e.Handle(), WM_LBUTTONDOWN, MK_LBUTTON | MK_SHIFT, MAKELPARAM(e.TextLeft() + static_cast<int>(width * 1.8 * 4.2), e.LineTop(Heading1) + e.LineHeight()));
    e.MouseUp(e.TextLeft() + static_cast<int>(width * 1.8 * 4.2), e.LineTop(Heading1) + e.LineHeight());
    EXPECT_EQ(e.Selected(), "He");
    // Typed text
    e(SCI_GOTOPOS, static_cast<uptr_t>(start + 11));
    Sleep(100);
    const int right = InkOf(e, Heading1).right;
    for (const wchar_t c : {L'x', L'\xAC00', L'y'}) SendMessageW(e.Handle(), WM_CHAR, c, 1);
    EXPECT_NE(e.Text().find("# Heading 1x\xEA\xB0\x80y\n"), std::string::npos);
    EXPECT_TRUE(Eventually([&] { return InkOf(e, Heading1).right > right + width * 1.8 * 3; }));
    EXPECT_TRUE(Eventually([&] { return std::abs(area(mine).left - InkOf(e, Heading1).right) < 4; })) << "the caret is after it";
    while (e(SCI_CANUNDO)) e(SCI_UNDO);
    e(SCI_SETCARETFORE, static_cast<uptr_t>(old));
    e(SCI_SETCARETPERIOD, 500);
}

TEST_F(RealHeading, H15_SelectedHeadingsTakeOneRow) {
    const sptr_t headings[] = {Heading1, Heading2, Heading3};
    const auto rows = [&] { int n = 0; for (const sptr_t line : headings) n += e.ExtraRows(line); return n; };
    const int before = rows();
    ASSERT_GE(before, 2);
    e(SCI_SETSEL, 0, e(SCI_POSITIONFROMLINE, Heading4));
    EXPECT_TRUE(Eventually([&] { return rows() == 0; }));
    EXPECT_EQ(e.LineTop(Heading4) - e.LineTop(Heading1), (Heading4 - Heading1) * e.LineHeight());
    e(SCI_SETSEL, 0, e(SCI_POSITIONFROMLINE, Body));
    EXPECT_TRUE(Eventually([&] { return e.ExtraRows(Heading1) == 0 && e.ExtraRows(Heading2) == 1; })) << "no longer selected";
    e(SCI_SELECTALL);
    EXPECT_TRUE(Eventually([&] { return rows() == 0 && e.ExtraRows(90) == 0; })) << "off screen too";
    e(SCI_GOTOPOS, 0);
    EXPECT_TRUE(Eventually([&] { return rows() == before && e.ExtraRows(90) == 1; }));
}

TEST_F(RealHeading, H15_DraggingMovesLinesOnRelease) {
    const int x = e.TextLeft() + 2, y = e.LineTop(First) + e.LineHeight() / 2, to = e.LineTop(Heading3) + e.LineHeight() / 2;
    e.MouseDown(x, y);
    for (int step = y; step < to; step += 5) SendMessageW(e.Handle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(x, step));
    SendMessageW(e.Handle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(x, to));
    Sleep(200);
    EXPECT_EQ(e.CaretLine(), Heading3);
    EXPECT_EQ(e.ExtraRows(Heading1), 1) << "lines moved while the button was down";
    const std::string selected = e.Selected();
    e.MouseUp(x, to);
    EXPECT_TRUE(Eventually([&] { return e.ExtraRows(Heading1) == 0 && e.ExtraRows(Heading2) == 0; }, DoubleClickTime() / 2));
    EXPECT_EQ(e.Selected(), selected);
}

TEST_F(RealHeading, H12_RepeatedClicksInHeading) {
    const int width = static_cast<int>(e(SCI_POINTXFROMPOSITION, 0, 10) - e.TextLeft()) / 10;
    const int x = e.TextLeft() + 6 * width;  // about the middle of "Heading" drawn at 180%
    const auto selected = [&](int count, int dy, int dragTo = 0) {
        e.GoTo(First);
        Sleep(DoubleClickTime() + 100);
        e.Clicks(x, e.LineTop(Heading1) + dy, count, dragTo);
        return e.Selected();
    };
    for (const int dy : {2, 2 * e.LineHeight() - 3}) {
        EXPECT_EQ(selected(2, dy), "Heading") << "clicked " << dy << " pixels below the top";
        EXPECT_EQ(selected(3, dy), "# Heading 1\n") << "clicked " << dy << " pixels below the top";
    }
    // Dragging after a double-click extends the selection word by word.
    EXPECT_EQ(selected(2, 2, e.TextLeft() + 40 * width), "Heading 1");
}

TEST_F(RealHeading, H12_DoubleClickBelowHeadingWithCaret) {
    e.GoTo(Heading1);
    Sleep(DoubleClickTime() + 100);
    const int width = static_cast<int>(e(SCI_POINTXFROMPOSITION, 0, 10) - e.TextLeft()) / 10;
    e.Clicks(e.TextLeft() + 3 * width / 2, e.LineTop(Body) + e.LineHeight() / 2, 2);
    EXPECT_EQ(e.CaretLine(), Body);
    EXPECT_EQ(e.Selected(), "text");
}

TEST_F(RealHeading, H09_CaretStaysOnScreen) {
    npp_->Resize(700, 420);
    Sleep(200);
    ASSERT_LT(e(SCI_LINESONSCREEN), 20);
    for (const WPARAM key : {WPARAM{VK_DOWN}, WPARAM{VK_UP}}) {
        for (int i = 0; i < 50; ++i) {
            const auto before = e.CaretLine();
            e.Key(key);
            ASSERT_TRUE(Eventually([&] { return e.CaretLine() != before; })) << "step " << i;
            Sleep(30);
            const int top = e.LineTop(e.CaretLine());
            ASSERT_GE(top, 0) << "line " << e.CaretLine() + 1;
            ASSERT_LE(top + e.LineHeight(), e(SCI_LINESONSCREEN) * e.LineHeight()) << "line " << e.CaretLine() + 1;
        }
    }
}

TEST_F(RealHeading, H10_ClickAnywhereInHeading) {
    const int height = e.LineHeight();
    for (const int dy : {2, height, 2 * height - 3}) {
        for (const sptr_t line : {Heading1, Heading2}) {
            e.GoTo(First);
            ASSERT_TRUE(Eventually([&] { return e.ExtraRows(line) == 1; }, DoubleClickTime() + 1000));
            Sleep(100);
            e.Click(e.TextLeft() + 60, e.LineTop(line) + dy);
            EXPECT_EQ(e.CaretLine(), line) << "clicked " << dy << " pixels below the top";
            EXPECT_GT(e(SCI_GETCURRENTPOS), e(SCI_POSITIONFROMLINE, line));
            Sleep(DoubleClickTime() + 100);
        }
    }
}

TEST_F(RealHeading, H10_ClickFindsTheEnlargedCharacter) {
    // The default font is monospaced, so text positions can be calculated. The first heading is drawn at the default 180%, without its "# ".
    const double width = static_cast<double>(e(SCI_POINTXFROMPOSITION, 0, 10) - e.TextLeft()) / 10;
    ASSERT_TRUE(Eventually([&] { return npp_->HasOverlay(); }));
    for (const int dy : {2, e.LineHeight(), 2 * e.LineHeight() - 3}) {
        for (const int column : {3, 8}) {
            e.GoTo(First);
            ASSERT_TRUE(Eventually([&] { return e.ExtraRows(Heading1) == 1; }, DoubleClickTime() + 1000));
            Sleep(100);
            e.Click(e.TextLeft() + static_cast<int>(width * 1.8 * (column - 2 + 0.2)), e.LineTop(Heading1) + dy);
            EXPECT_EQ(e(SCI_GETCURRENTPOS) - e(SCI_POSITIONFROMLINE, Heading1), column) << "clicked " << dy << " pixels below the top";
            Sleep(DoubleClickTime() + 100);
        }
    }
}

TEST_F(RealHeading, H11_BodyLineHeightStays) {
    const int on = e.LineHeight();
    npp_->Check(kRender, false);
    EXPECT_EQ(e.LineHeight(), on);
}

TEST_F(RealText, H14_UnderlinedHeadingWhileTyping) {
    const auto type = [&](const char* text) { for (; *text; ++text) SendMessageW(e.Handle(), WM_CHAR, static_cast<WPARAM>(*text), 1); };
    e.GoTo(Blank);  // right below the first line
    type("===");
    e.GoTo(Item);
    e(SCI_SETFIRSTVISIBLELINE, 0);
    EXPECT_TRUE(Eventually([&] { return e.ExtraRows(First) == 1; })) << "the line above did not become a heading";
    e(SCI_DELETERANGE, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, Blank)), 3);
    EXPECT_TRUE(Eventually([&] { return e.ExtraRows(First) == 0; }));
    while (e(SCI_CANUNDO)) e(SCI_UNDO);
    EXPECT_EQ(e.Text(), Document());
}

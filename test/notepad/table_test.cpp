// SPDX-License-Identifier: GPL-3.0-or-later
// Tables, in a real Notepad++. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include "real.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "markdown/markdown.h"

using namespace notepad;
using namespace real;

namespace {

class RealTable : public Real {};

// Every row of the table is "| 1 | 2 |" and starts from there in both tests below.
class RealTableEdit : public RealTable {
protected:
    void SetUp() override {
        RealTable::SetUp();
        ASSERT_TRUE(Eventually([&] { return Bars(Header) == 3 && Bars(Row1) == 3 && Bars(Row2) == 3; }));
        e.GoTo(Last);  // away from the table, so that no row is shown as source
        e(SCI_SETFIRSTVISIBLELINE, 0);
    }
    void TearDown() override {
        RealTable::TearDown();
        while (e(SCI_CANUNDO)) e(SCI_UNDO);
        EXPECT_EQ(e.Text(), Document());
    }
    void Remove(sptr_t line, sptr_t column, sptr_t length = 1) const {
        e(SCI_DELETERANGE, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, line) + column), length);
        Sleep(200);
    }
};

class RealTableInBlocks : public RealTextEdit {
protected:
    // x coordinate of the left border of the table on this line
    int LeftBar(sptr_t line) const {
        const auto color = static_cast<COLORREF>(e(SCI_STYLEGETFORE, markdown::TableLineA));
        const Image image = e.Picture();
        int x = e.TextLeft();
        while (x < image.width && image.At(x, e.LineTop(line) + 2) != color) ++x;
        return x;
    }
};

// The text of the third line, with the caret in its cells. Positions in it: **b** from 2 to 7, [x](y) from 10 to 16, end 18.
class RealTableCaret : public RealTextEdit {
protected:
    static constexpr COLORREF kMine = RGB(200, 20, 220);
    void SetUp() override {
        RealTextEdit::SetUp();
        Show("| name | link |\n|---|---|\n| **b** | [x](y) |\n|  | z |\n\nend");
        ASSERT_TRUE(Eventually([&] { return Bars(2) == 3 && e(SCI_GETFOCUS); }));
        fore_ = e(SCI_GETCARETFORE);
        e(SCI_SETCARETPERIOD, 0);
        e(SCI_SETCARETFORE, kMine);
    }
    void TearDown() override {
        e(SCI_SETCARETFORE, static_cast<uptr_t>(fore_));
        e(SCI_SETCARETPERIOD, 500);
        RealTextEdit::TearDown();
    }
    sptr_t At(sptr_t line, sptr_t column) const { return e(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line)) + column; }
    void Go(sptr_t line, sptr_t column) const { e(SCI_GOTOPOS, static_cast<uptr_t>(At(line, column))); }
    // x coordinates of the vertical lines
    std::vector<int> Lines(sptr_t line) const {
        const auto color = static_cast<COLORREF>(e(SCI_STYLEGETFORE, markdown::TableLineA));
        const Image image = e.Picture();
        std::vector<int> found;
        for (int x = e.TextLeft(), y = e.LineTop(line) + 2; x < image.width; ++x)
            if (image.At(x, y) == color && image.At(x - 1, y) != color) found.push_back(x);
        return found;
    }
    // x coordinate of the caret that the overlay draws in this line, or -1
    int Caret(sptr_t line) const {
        const Image image = e.Picture();
        // The header, on line 0, is in the middle of two lines.
        for (int x = 0, y = e.LineTop(line) + e.LineHeight() / (line == 0 ? 1 : 2); x < image.width; ++x)
            if (image.At(x, y) == kMine) return x;
        return -1;
    }
    std::string Line(sptr_t line) const {
        const std::string text = e.Text();
        const auto start = static_cast<size_t>(At(line, 0));
        return text.substr(start, text.find_first_of("\r\n", start) - start);
    }

private:
    sptr_t fore_ = 0;
};

// The same with the row of the caret in the grid
class RealTableInGrid : public RealTableCaret {
protected:
    void SetUp() override {
        RealTableCaret::SetUp();
        npp_->Check(kReveal, false);
    }
    void TearDown() override {
        npp_->Check(kReveal, true);
        RealTableCaret::TearDown();
    }
};

}  // namespace

TEST_F(RealTable, G03_DelimiterStaysNextToCaret) {
    ASSERT_TRUE(Eventually([&] { return HasTableLine(Delimiter); }));
    e.GoTo(Row1);
    Sleep(200);
    EXPECT_TRUE(Bars(Row1) == 0 && HasTableLine(Delimiter));
}

TEST_F(RealTable, G04_OnlyTheRowWithTheCaretIsSource) {
    ASSERT_TRUE(Eventually([&] { return HasTableLine(Header) && HasTableLine(Delimiter) && HasTableLine(Row2); }));
    e.GoTo(Delimiter);
    EXPECT_TRUE(Eventually([&] { return !HasTableLine(Delimiter); }));
    EXPECT_TRUE(!HasTableLine(Header) && HasTableLine(Row2));
    e(SCI_GOTOPOS, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, Row2) + 2));
    EXPECT_TRUE(Eventually([&] { return HasTableLine(Delimiter); }));
    EXPECT_TRUE(Bars(Header) == 3 && Bars(Row1) == 3 && Bars(Row2) == 0);
    // Selected text in several cells or lines is source too.
    const auto start = e(SCI_POSITIONFROMLINE, Row2);
    e(SCI_SETSEL, static_cast<uptr_t>(start + 2), start + 7);
    EXPECT_TRUE(Eventually([&] { return Bars(Row2) == 0 && Bars(Row1) == 3; }));
    e(SCI_SETSEL, static_cast<uptr_t>(start + 2), start + 3);
    EXPECT_TRUE(Eventually([&] { return Bars(Row2) == 0 && Bars(Row1) == 3; })) << "in one cell";
    e(SCI_SETSEL, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, Header)), start + 3);
    EXPECT_TRUE(Eventually([&] { return Bars(Header) == 0 && Bars(Row1) == 0 && Bars(Row2) == 0; }));
}

TEST_F(RealTable, G04_HeaderAndDelimiterRowTogether) {
    const auto style = [&](sptr_t line) { return e(SCI_GETSTYLEAT, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, line))); };
    ASSERT_TRUE(Eventually([&] { return Bars(Header) == 3 && Bars(Delimiter) == 3; }));
    const auto expect = [&](bool source, const std::string& where) {
        EXPECT_TRUE(Eventually([&] { return (Bars(Header) == 0) == source && (Bars(Delimiter) == 0) == source && Bars(Row2) == 3; })) << where;
        for (const sptr_t line : {Header, Delimiter}) EXPECT_EQ(style(line) == markdown::Dim, source) << where << ", mark of line " << line + 1;
    };
    for (const sptr_t line : {Header, Delimiter}) {
        e.GoTo(line);
        expect(true, "caret on line " + std::to_string(line + 1));
        e.GoTo(AfterTable);
        expect(false, "caret below");
        const auto start = e(SCI_POSITIONFROMLINE, line);
        e(SCI_SETSEL, static_cast<uptr_t>(start + 2), start + 3);
        expect(true, "selected on line " + std::to_string(line + 1));
        e.GoTo(First);
        expect(false, "caret above");
    }
}

TEST_F(RealTable, G05_ClickingBorders) {
    const struct {
        sptr_t below;  // click the line directly above this line
        sptr_t target;
    } borders[] = {{Header, Header}, {Row1, Row1}, {Row2, Row2}, {AfterTable, AfterTable}};
    for (const auto& border : borders) {
        e.GoTo(First);
        ASSERT_TRUE(Eventually([&] { return HasTableLine(Header) && HasTableLine(Row2); }));
        e.Click(e.TextLeft() + 12, e.LineTop(border.below) - 1);
        EXPECT_EQ(e.CaretLine(), border.target);
        Sleep(DoubleClickTime() + 100);
    }
}

TEST_F(RealTable, G06_BackspaceAfterTable) {
    const auto lines = e(SCI_GETLINECOUNT);
    e.GoTo(AfterTable);
    ASSERT_TRUE(Eventually([&] { return HasTableLine(Row2); }));
    e.Key(VK_BACK);
    EXPECT_TRUE(Eventually([&] { return e(SCI_GETMODIFY) != 0; }));
    Sleep(200);
    EXPECT_EQ(e(SCI_GETLINECOUNT), lines) << "lines were joined";
    std::string want = Document();
    const std::string row = "| 3 | 4 |";
    want.erase(want.find(row) + row.size() - 1, 1);
    EXPECT_EQ(e.Text(), want);
    e(SCI_UNDO);
    EXPECT_EQ(e.Text(), Document());
    EXPECT_EQ(e(SCI_GETMODIFY), 0);
}

TEST_F(RealTableEdit, G14_HeaderBackgroundReachesTheLine) {
    const auto back = static_cast<COLORREF>(e(SCI_STYLEGETBACK, STYLE_DEFAULT));
    const int x = e.TextLeft() + 3, top = e.LineTop(Header), below = e.LineTop(Delimiter), end = e.LineTop(Row1);
    const auto gap = [&] {  // the first y below the top border where the background of the header ends
        const Image image = e.Picture();
        const COLORREF header = image.At(x, top + 2);
        int y = top + 2;
        while (header != back && y < image.height && image.At(x, y) == header) ++y;
        return y;
    };
    EXPECT_TRUE(Eventually([&] { return std::abs(gap() - end) <= 1; })) << gap() << " instead of " << end;
    EXPECT_EQ(e.Picture().At(x, end + 2), back) << "below the line";
    e.GoTo(Row1);
    Sleep(200);
    EXPECT_LE(std::abs(gap() - end), 1) << "with the caret below the line";
    e.GoTo(Header);
    EXPECT_TRUE(Eventually([&] { return Bars(Header) == 0 && e.Picture().At(x, below + 3) == back; })) << "with the header as source";
}

TEST_F(RealTableEdit, G08_MissingBarsAndCells) {
    const int full = LongestLine(e.Picture(), e.LineTop(AfterTable) - 1);
    Remove(Row2, 8);  // "| 3 | 4 "
    EXPECT_EQ(Bars(Row2), 3) << "without the closing bar";
    Remove(Row1, 8);
    Remove(Row1, 4);  // "| 1  2 "
    EXPECT_EQ(Bars(Row1), 3) << "with one cell";
    EXPECT_EQ(Bars(Row2), 3) << "below it";
    EXPECT_GE(LongestLine(e.Picture(), e.LineTop(AfterTable) - 1), full) << "the bottom border";
}

TEST_F(RealTableEdit, G08_ExtraCells) {
    e(SCI_GOTOPOS, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, Row1) + 6));
    SendMessageW(e.Handle(), WM_CHAR, '|', 1);  // "| 1 | |2 |"
    e.GoTo(Last);
    e(SCI_SETFIRSTVISIBLELINE, 0);
    Sleep(200);
    ASSERT_NE(e.Text(), Document());
    for (const sptr_t line : {Header, Row1, Row2}) EXPECT_EQ(Bars(line), 3) << "line " << line + 1;
}

TEST_F(RealTableEdit, G09_LineWithoutBars) {
    Remove(Row1, 8);
    Remove(Row1, 4);
    Remove(Row1, 0);  // " 1  2 "
    EXPECT_EQ(Bars(Row1), 3);
    EXPECT_EQ(Bars(Row2), 3);
}

TEST_F(RealTableEdit, G09_BlankLineEndsTheTable) {
    Remove(Row1, 0, 9);
    EXPECT_EQ(Bars(Header), 3);
    EXPECT_EQ(Bars(Row1), 0);
    EXPECT_EQ(Bars(Row2), 0);
}

TEST_F(RealTableInBlocks, G10_GridInQuotesAndLists) {
    Show("> | a | b |\n> |---|---|\n> | 1 | 2 |\n\n- | c | d |\n  |---|---|\n  | 3 | 4 |\n\nend");
    for (const sptr_t line : {0, 2, 4, 6}) EXPECT_TRUE(Eventually([&] { return Bars(line) == 3; })) << "line " << line + 1;
    const int indent = static_cast<int>(e(SCI_POINTXFROMPOSITION, 0, 2));
    EXPECT_EQ(LeftBar(0), indent) << "after the mark of the quote";
    EXPECT_EQ(LeftBar(2), indent);
    EXPECT_EQ(LeftBar(6), LeftBar(4)) << "all rows start at the same place";
    // A click on the mark stays there, and a click in a cell goes into the cell.
    e.Click(e.TextLeft() + 1, e.LineTop(2) + e.LineHeight() / 2);
    EXPECT_EQ(e(SCI_GETCURRENTPOS), e(SCI_POSITIONFROMLINE, 2));
    EXPECT_TRUE(Eventually([&] { return Bars(2) == 0 && Bars(0) == 3; }));
    e.GoTo(8);
    Sleep(DoubleClickTime() + 100);
    ASSERT_TRUE(Eventually([&] { return Bars(6) == 3; }));
    e.Click(LeftBar(6) + e.LineHeight() / 2, e.LineTop(6) + e.LineHeight() / 2);
    const auto pos = static_cast<uptr_t>(e(SCI_GETCURRENTPOS));
    EXPECT_TRUE(e(SCI_GETCHARAT, pos) == '3' || e(SCI_GETCHARAT, pos - 1) == '3') << "at " << pos;
}

TEST_F(RealTableInBlocks, G15_LinesDoNotCutOffTheText) {
    // "| \uC67C\uCABD | b |", "| \uAD75\uAC8C | 2 |", "| **\uAD75\uAC8C** | 4 |", "| [\uAD75\uAC8C](u) | 5 |", "| 6 | 7 |"
    Show("| \xEC\x99\xBC\xEC\xAA\xBD | b |\n|---|---|\n| \xEA\xB5\xB5\xEA\xB2\x8C | 2 |\n| **\xEA\xB5\xB5\xEA\xB2\x8C** | 4 |\n| [\xEA\xB5\xB5\xEA\xB2\x8C](u) | 5 |\n| 6 | 7 |\n\nend");
    const sptr_t zoom = e(SCI_GETZOOM);
    for (const sptr_t more : {8, 4, 0, -2, -3, -4}) {
        SCOPED_TRACE("zoom " + std::to_string(zoom + more));
        e(SCI_SETZOOM, static_cast<uptr_t>(zoom + more));
        Sleep(200);
        EXPECT_TRUE(Eventually([&] { return Bars(0) == 3 && Bars(2) == 3 && Bars(3) == 3; }));
        const int left = LeftBar(0), end = e.LineTop(2) - 1;
        // The first and last y between these two that have dark pixels in the first cell
        const auto ink = [&](int from, int to) {
            const Image image = e.Picture();
            std::pair<int, int> found{-1, -1};
            for (int y = from; y < to; ++y)
                for (int x = left + 3; x < left + 3 * e.LineHeight() / 2; ++x)
                    if (GetGValue(image.At(x, y)) < 100) {
                        if (found.first < 0) found.first = y;
                        found.second = y;
                        break;
                    }
            return found;
        };
        const auto [top, bottom] = ink(e.LineTop(0) + 1, end);
        EXPECT_GE(top, 0);
        EXPECT_LE(std::abs((top - e.LineTop(0)) - (end - bottom)), 3) << "the header from " << top << " to " << bottom;
        for (const sptr_t line : {2, 3}) {
            if (more < 0) break;  // there is not enough space for all of it
            const auto [first, last] = ink(e.LineTop(line) + 1, e.LineTop(line) + e.LineHeight() - 1);
            EXPECT_GT(first, e.LineTop(line) + 1) << "line " << line + 1;
            EXPECT_LT(last, e.LineTop(line) + e.LineHeight() - 2) << "line " << line + 1;
        }
        const Image image = e.Picture();
        int underline = 0;  // the longest blue line below the text of the link
        for (int y = e.LineTop(4) + e.LineHeight() * 3 / 4; y < e.LineTop(5); ++y)
            for (int x = left + 1, run = 0; x < left + 4 * e.LineHeight(); ++x) {
                const COLORREF c = image.At(x, y);
                underline = std::max(underline, run = GetBValue(c) > GetRValue(c) + 60 ? run + 1 : 0);
            }
        EXPECT_GT(underline, e.LineHeight()) << "the underline of the link";
    }
    e(SCI_SETZOOM, static_cast<uptr_t>(zoom));
    Sleep(200);
    for (const int y : {e.LineTop(0) + 3, e.LineTop(1) + 3, e.LineTop(2) - 6}) {
        e.GoTo(7);
        Sleep(DoubleClickTime() + 100);
        ASSERT_TRUE(Eventually([&] { return Bars(0) == 3; }));
        e.Click(LeftBar(0) + e.LineHeight() / 2, y);
        EXPECT_EQ(e.CaretLine(), 0) << y - e.LineTop(0) << " pixels below the top";
    }
}

TEST_F(RealTableCaret, G04_TheRowComesBackToTheGrid) {
    const auto before = Lines(3);
    for (const sptr_t column : {0, 2, 5, 6, 8}) {
        Go(3, column);
        EXPECT_TRUE(Eventually([&] { return Bars(3) == 0 && Bars(2) == 3 && Bars(0) == 3; })) << column;
        EXPECT_EQ(Lines(2), before) << "no column changes";
        e.GoTo(5);
        EXPECT_TRUE(Eventually([&] { return Lines(3) == before; }));
    }
    npp_->Check(kReveal, false);
    Go(3, 5);
    EXPECT_TRUE(Eventually([&] { return Bars(3) == 3 && Caret(3) >= 0; })) << "with the menu item off";
    npp_->Check(kReveal, true);
    EXPECT_TRUE(Eventually([&] { return Bars(3) == 0; }));
}

TEST_F(RealTableCaret, G11_SourceIsEditedLikeOtherText) {
    Go(3, 0);
    for (sptr_t column = 1; column <= 8; ++column) {
        e.Key(VK_RIGHT);
        ASSERT_EQ(e(SCI_GETCURRENTPOS), At(3, column));
    }
    e.Key(VK_BACK);
    EXPECT_EQ(Line(3), "|  | z ");
    for (int i = 0; i < 3; ++i) e.Key(VK_LEFT);
    e.Key(VK_BACK);
    EXPECT_EQ(Line(3), "|   z ");
    SendMessageW(e.Handle(), WM_CHAR, L'\xAC00', 1);
    EXPECT_EQ(Line(3), "|  \xEA\xB0\x80 z ");
}

TEST_F(RealTableInGrid, G12_ArrowKeysMoveFromCellToCell) {
    const auto end = e(SCI_GETLINEENDPOSITION, 2) - At(2, 0);
    ASSERT_EQ(end, 18);
    std::vector<sptr_t> want;
    for (sptr_t p = 2; p <= 7; ++p) want.push_back(At(2, p));
    for (sptr_t p = 10; p <= 16; ++p) want.push_back(At(2, p));
    for (const sptr_t p : {At(2, 18), At(3, 0), At(3, 2), At(3, 5), At(3, 6), At(3, 8)}) want.push_back(p);
    Go(2, 2);
    for (size_t i = 1; i < want.size(); ++i) {
        e.Key(VK_RIGHT);
        ASSERT_EQ(e(SCI_GETCURRENTPOS), want[i]) << "right " << i;
    }
    for (size_t i = want.size() - 1; i > 0; --i) {
        e.Key(VK_LEFT);
        ASSERT_EQ(e(SCI_GETCURRENTPOS), want[i - 1]) << "left " << i;
    }
    // Up and down stay in the column, also through the delimiter row.
    Go(0, 9);
    for (const sptr_t line : {1, 2, 3, 2, 1, 0}) {
        e.Key(e.CaretLine() < line ? VK_DOWN : VK_UP);
        ASSERT_EQ(e.CaretLine(), line);
        const auto column = e(SCI_GETCURRENTPOS) - At(line, 0);
        EXPECT_TRUE(line == 1 ? column >= 5 : line == 2 ? column >= 10 && column <= 16 : line == 3 ? column >= 5 && column <= 6 : column >= 9) << line << ": " << column;
        Sleep(50);
    }
    e.Key(VK_UP);
    Go(3, 6);
    e.Key(VK_DOWN);
    EXPECT_EQ(e.CaretLine(), 4) << "out of the table";
}

TEST_F(RealTableCaret, G11_UpAndDownKeepThePlaceInTheText) {
    Show("| abcdefgh |\n|---|\n| abcdefgh |\n| abcdefgh |\n| abcdefgh |\n| abcdefgh |\n\nend");
    ASSERT_TRUE(Eventually([&] { return Bars(5) == 2; }));
    Go(5, 5);
    for (const auto& [line, key] : {std::pair{4, VK_UP}, {3, VK_UP}, {2, VK_UP}, {3, VK_DOWN}, {4, VK_DOWN}, {5, VK_DOWN}}) {
        e.Key(static_cast<WPARAM>(key));
        ASSERT_EQ(e(SCI_GETCURRENTPOS), At(line, 5));
        Sleep(50);
    }
}

TEST_F(RealTableInGrid, G12_NoHiddenBarIsDeleted) {
    const std::string before = e.Text();
    for (const auto& [line, column, key] : {std::tuple{2, 10, VK_BACK}, {2, 9, VK_BACK}, {2, 2, VK_BACK}, {2, 7, VK_DELETE}, {2, 16, VK_DELETE}, {3, 2, VK_BACK}, {3, 2, VK_DELETE}}) {
        Go(line, column);
        e.Key(static_cast<WPARAM>(key));
        EXPECT_EQ(e.Text(), before) << line << " " << column;
    }
    Go(2, 11);
    e.Key(VK_BACK);
    EXPECT_EQ(Line(2), "| **b** | x](y) |");
    e(SCI_UNDO);
    EXPECT_EQ(e.Text(), before);
}

TEST_F(RealTableInGrid, G13_CaretAndTypingInTheGrid) {
    const auto inCell = [&](sptr_t line, size_t cell) {
        const auto bars = Lines(line);
        const int x = Caret(line);
        return bars.size() == 3 && x > bars[cell] && x < bars[cell + 1];
    };
    Go(2, 7);
    EXPECT_TRUE(Eventually([&] { return inCell(2, 0); }));
    int last = Caret(2);
    for (const wchar_t c : {L'q', L' ', L'\xAC00'}) {
        SendMessageW(e.Handle(), WM_CHAR, c, 1);
        EXPECT_TRUE(Eventually([&] { return inCell(2, 0) && Caret(2) > last; })) << static_cast<int>(c);
        last = Caret(2);
    }
    EXPECT_EQ(Line(2), "| **b**q \xEA\xB0\x80 | [x](y) |");
    // An empty cell, the header, and the ends of a row
    Go(3, 2);
    EXPECT_TRUE(Eventually([&] { return inCell(3, 0); }));
    SendMessageW(e.Handle(), WM_CHAR, L'k', 1);
    EXPECT_EQ(Line(3), "| k | z |");
    EXPECT_TRUE(Eventually([&] { return inCell(3, 0); }));
    Go(0, 9);
    EXPECT_TRUE(Eventually([&] { return inCell(0, 1); }));
    e(SCI_LINEEND);
    EXPECT_TRUE(Eventually([&] { const auto bars = Lines(0); return bars.size() == 3 && Caret(0) > bars[2]; }));
    Go(0, 0);
    EXPECT_TRUE(Eventually([&] { const int x = Caret(0); return x >= 0 && x <= Lines(0)[0]; }));
    // A click between the characters
    e.GoTo(5);
    Sleep(DoubleClickTime() + 100);
    const auto bars = Lines(3);
    e.Click(bars[2] - 2, e.LineTop(3) + e.LineHeight() / 2);
    EXPECT_EQ(e(SCI_GETCURRENTPOS), At(3, 7)) << "after the z";
}

TEST_F(RealTableInGrid, G13_CaretBeforeARowInAQuote) {
    Show("> | ab | c |\n> |---|---|\n> | 1 | 2 |\n\nend");
    ASSERT_TRUE(Eventually([&] { return Bars(2) == 3; }));
    Go(2, 2);
    EXPECT_TRUE(Eventually([&] { const int x = Caret(2); return x >= 0 && x < Lines(2)[0]; }));
}

TEST_F(RealTableInGrid, G13_CaretStaysOnScreen) {
    Go(2, 14);
    for (int i = 0; i < 300; ++i) SendMessageW(e.Handle(), WM_CHAR, L'a', 1);
    Go(2, 4);
    EXPECT_TRUE(Eventually([&] { return Caret(2) >= 0; }));
    e.GoTo(5);
    Go(3, 5);
    EXPECT_TRUE(Eventually([&] { return Caret(3) >= 0; }));
    // The caret at the end of the source of a link, wider than the window
    Go(2, 316);
    EXPECT_TRUE(Eventually([&] { return Caret(2) >= 0; }));
    e(SCI_SETXOFFSET, 0);
}

TEST_F(RealTableInBlocks, G10_FollowsEdits) {
    Show("> | a | b |\n> |---|---|\n> | 1 | 2 |\n\nend");
    ASSERT_TRUE(Eventually([&] { return Bars(2) == 3; }));
    const auto second = e(SCI_POSITIONFROMLINE, 1);
    e(SCI_DELETERANGE, static_cast<uptr_t>(second), 1);
    EXPECT_TRUE(Eventually([&] { return Bars(0) == 0 && Bars(2) == 0; })) << "the delimiter row left the quote";
    e(SCI_UNDO);
    EXPECT_TRUE(Eventually([&] { return Bars(0) == 3 && Bars(2) == 3; }));
}

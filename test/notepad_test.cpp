// SPDX-License-Identifier: GPL-3.0-or-later
// Behavior tests with a real Notepad++. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
// On failure, the screen and state at that moment are left in the TEST_OUTPUT folder.
#include <winsock2.h>

#include "notepad.h"

#include <tlhelp32.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <fstream>
#include <memory>

#include "markdown.h"

using namespace notepad;

namespace {

constexpr wchar_t kRender[] = L"Render Markdown inline", kReveal[] = L"Show source on caret line";
constexpr wchar_t kMarkdown[] = L"Markdown (preinstalled)", kNormalText[] = L"None (Normal Text)";
constexpr UINT kMoveToOtherView = 10001, kCloneToOtherView = 10002;

// Line numbers in the document (from 0)
enum Line { First, Blank, Heading1, Body, Heading2, Heading3 = 6, Heading4, Heading5, Heading6, Item = 11,
            Header = 14, Delimiter, Row1, Row2, AfterTable, Last = 18 + 80 };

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

// The whole group shares one Notepad++, and every test puts it back in its initial state.
class Real : public testing::Test {
protected:
    static void SetUpTestSuite() { npp_ = std::make_unique<Notepad>(Options{.text = Document()}); }
    static void TearDownTestSuite() { npp_.reset(); }

    void SetUp() override {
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
    void TearDown() override {
        if (npp_ && npp_->Started() && HasFailure()) SaveFailure(*npp_);
    }

    // Length of the longest run of the table line color at height y
    int LongestLine(const Image& image, int y) const {
        const auto color = static_cast<COLORREF>(e(SCI_STYLEGETFORE, markdown::TableLineA));
        int best = 0, run = 0;
        for (int x = e.TextLeft(); x < image.width; ++x) best = std::max(best, run = image.At(x, y) == color ? run + 1 : 0);
        return best;
    }
    // Whether this line has a horizontal table line
    bool HasTableLine(sptr_t line) const {
        const Image image = e.Picture();
        for (int y = e.LineTop(line), end = y + e.LineHeight(); y < end; ++y)
            if (LongestLine(image, y) > 40) return true;
        return false;
    }

    // How many vertical table lines cross this line, near its top or its bottom, where there is no text
    int Bars(sptr_t line, bool bottom = false) const {
        const auto color = static_cast<COLORREF>(e(SCI_STYLEGETFORE, markdown::TableLineA));
        const Image image = e.Picture();
        const int y = e.LineTop(line) + (bottom ? e.LineHeight() - 3 : 2);
        int bars = 0;
        for (int x = e.TextLeft(); x < image.width; ++x) bars += image.At(x, y) == color && image.At(x - 1, y) != color;
        return bars;
    }

    static std::unique_ptr<Notepad> npp_;
    Editor e;
};
std::unique_ptr<Notepad> Real::npp_;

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
class RealTable : public Real {};
class RealText : public Real {};

}  // namespace

// --- Folding ---

namespace {

constexpr UINT kFoldAll = 44010, kUnfoldAll = 44029, kFoldCurrent = 44030, kUnfoldCurrent = 44031, kFoldLevel1 = 44051, kUnfoldLevel1 = 44061;
constexpr UINT kSave = 41006;

class RealFold : public testing::Test {
protected:
    enum Line { Top, One, OneText, Two, TwoText, Three, ThreeText, TwoAgain, TwoAgainText, BlankLine, Under, UnderSecond, Underline, UnderText,
                Empty, Code, CodeOpen, CodeHeading, CodeClose, Quote, Item, End, Long, LongText };
    static std::string Text() {
        std::string text = "top\n# One\ntext\n## Two\ntext\n### Three\ntext\n## Two again\ntext\n\nUnder\nline\n===\ntext\n"
                           "# Empty\n# Code\n```\n# code\n```\n> # quote\n- # item\nend\n# Long\n";
        for (int i = 0; i < 100; ++i) text += "line " + std::to_string(i) + "\n";
        return text;
    }
    void SetUp() override {
        npp_ = std::make_unique<Notepad>(Options{.files = {"a.md", "b.md"}, .text = Text()});
        ASSERT_TRUE(npp_->Started());
        npp_->ShowTab(0);
        e = npp_->Editors()[0];
        ASSERT_TRUE(Eventually([&] { return e.ExtraRows(One) == 1; })) << "headings are not rendered";
    }
    void TearDown() override {
        if (npp_ && npp_->Started() && HasFailure()) SaveFailure(*npp_);
        npp_.reset();
    }
    bool HasButton(sptr_t line) const { return (e(SCI_GETFOLDLEVEL, line) & SC_FOLDLEVELHEADERFLAG) != 0; }
    std::vector<sptr_t> Buttons() const {
        std::vector<sptr_t> lines;
        for (sptr_t l = 0; l < e(SCI_GETLINECOUNT); ++l)
            if (HasButton(l)) lines.push_back(l);
        return lines;
    }
    // Hidden lines before Long
    std::vector<sptr_t> Hidden() const {
        std::vector<sptr_t> lines;
        for (sptr_t l = 0; l <= Long; ++l)
            if (!e(SCI_GETLINEVISIBLE, l)) lines.push_back(l);
        return lines;
    }
    static std::vector<sptr_t> Range(sptr_t first, sptr_t last) {
        std::vector<sptr_t> lines;
        for (; first <= last; ++first) lines.push_back(first);
        return lines;
    }
    void ClickButton(sptr_t line) const {
        sptr_t x = e(SCI_GETMARGINWIDTHN, 3) / 2;
        for (uptr_t margin = 0; margin < 3; ++margin) x += e(SCI_GETMARGINWIDTHN, margin);
        e.Click(static_cast<int>(x), e.LineTop(line) + e.LineHeight() / 2);
        Sleep(DoubleClickTime() + 100);
    }
    std::unique_ptr<Notepad> npp_;
    Editor e;
};

}  // namespace

TEST_F(RealFold, F01_HidesTheWholeSection) {
    EXPECT_EQ(Buttons(), (std::vector<sptr_t>{One, Two, Three, TwoAgain, Under, Code, Long}));
    const std::pair<sptr_t, sptr_t> sections[] = {{One, BlankLine}, {Two, ThreeText}, {Three, ThreeText}, {TwoAgain, BlankLine}, {Code, End}};
    for (const auto& [heading, last] : sections) {
        ClickButton(heading);
        EXPECT_EQ(Hidden(), Range(heading + 1, last)) << "folded line " << heading + 1;
        ClickButton(heading);
        EXPECT_EQ(Hidden(), Range(1, 0)) << "unfolded line " << heading + 1;
    }
    // A section folded inside another one stays folded.
    ClickButton(Two);
    ClickButton(One);
    EXPECT_EQ(Hidden(), Range(OneText, BlankLine));
    ClickButton(One);
    EXPECT_EQ(Hidden(), Range(TwoText, ThreeText));
}

TEST_F(RealFold, F02_NotepadCommandsAndButtons) {
    const Notepad plain(Options{.plugin = false, .files = {"a.md"}, .text = Text()});
    ASSERT_TRUE(plain.Started());
    const Editor other = plain.Editors()[0];
    for (const uptr_t marker : {SC_MARKNUM_FOLDER, SC_MARKNUM_FOLDEROPEN, SC_MARKNUM_FOLDERSUB, SC_MARKNUM_FOLDERTAIL,
                                SC_MARKNUM_FOLDEREND, SC_MARKNUM_FOLDEROPENMID, SC_MARKNUM_FOLDERMIDTAIL})
        EXPECT_EQ(e(SCI_MARKERSYMBOLDEFINED, marker), other(SCI_MARKERSYMBOLDEFINED, marker)) << "marker " << marker;
    EXPECT_EQ(e(SCI_GETMARGINWIDTHN, 3), other(SCI_GETMARGINWIDTHN, 3));
    EXPECT_GT(e(SCI_GETMARGINWIDTHN, 3), 0);

    npp_->Command(kFoldAll);
    for (const sptr_t line : Buttons()) EXPECT_FALSE(e(SCI_GETFOLDEXPANDED, line)) << line + 1;
    EXPECT_EQ(e(SCI_GETLINEVISIBLE, Long + 1), 0);
    npp_->Command(kUnfoldAll);
    EXPECT_TRUE(e(SCI_GETALLLINESVISIBLE));
    npp_->Command(kFoldLevel1 + 1);
    std::vector<sptr_t> second = Range(TwoText, ThreeText);
    second.insert(second.end(), {TwoAgainText, BlankLine});
    EXPECT_EQ(Hidden(), second) << "level 2";
    npp_->Command(kUnfoldLevel1 + 1);
    EXPECT_TRUE(e(SCI_GETALLLINESVISIBLE));
    e.GoTo(ThreeText);
    npp_->Command(kFoldCurrent);
    EXPECT_EQ(Hidden(), Range(ThreeText, ThreeText));
    npp_->Command(kUnfoldCurrent);
    EXPECT_TRUE(e(SCI_GETALLLINESVISIBLE));
}

TEST_F(RealFold, F03_UnderlineIsHiddenWithTheContent) {
    ClickButton(Under);
    EXPECT_EQ(Hidden(), Range(UnderSecond, UnderText));
}

TEST_F(RealFold, F04_NoButton) {
    ASSERT_TRUE(HasButton(Code));
    for (const sptr_t line : {Empty, CodeHeading, Quote, Item, UnderSecond, Underline, Top}) EXPECT_FALSE(HasButton(line)) << line + 1;
}

TEST_F(RealFold, F05_FollowsEdits) {
    const auto at = [&](sptr_t line) { return e(SCI_POSITIONFROMLINE, line); };
    ClickButton(Two);
    ASSERT_EQ(Hidden(), Range(TwoText, ThreeText));
    e(SCI_DELETERANGE, at(Two), 2);  // "## Two" becomes " Two"
    EXPECT_TRUE(Eventually([&] { return !HasButton(Two) && e(SCI_GETALLLINESVISIBLE); })) << "a folded heading was removed";
    e(SCI_UNDO);
    EXPECT_TRUE(Eventually([&] { return HasButton(Two); }));
    // "## Two again" becomes "# Two again", so the first section ends before it.
    e(SCI_DELETERANGE, at(TwoAgain), 1);
    Sleep(200);
    ClickButton(One);
    EXPECT_EQ(Hidden(), Range(OneText, ThreeText));
    ClickButton(One);
    e(SCI_UNDO);
    // Text between two headings gives the first one a button, and removing it takes the button away.
    e(SCI_GOTOPOS, e(SCI_GETLINEENDPOSITION, Empty));
    e(SCI_NEWLINE);
    EXPECT_TRUE(Eventually([&] { return HasButton(Empty); }));
    e(SCI_UNDO);
    EXPECT_TRUE(Eventually([&] { return !HasButton(Empty); }));
    // Removing the heading below a folded section joins the two sections.
    ClickButton(Code);
    e(SCI_DELETERANGE, at(Long), 2);
    EXPECT_TRUE(Eventually([&] { return !HasButton(Long); }));
    EXPECT_TRUE(e(SCI_GETFOLDEXPANDED, Code) ? e(SCI_GETALLLINESVISIBLE) != 0 : HasButton(Code));
}

TEST_F(RealFold, F06_StaysFolded) {
    ClickButton(Two);
    ClickButton(Under);
    e.GoTo(Long + 60);
    e(SCI_SETFIRSTVISIBLELINE, 40);
    Sleep(300);
    const auto hidden = Hidden();
    ASSERT_FALSE(hidden.empty());
    const auto top = e(SCI_GETFIRSTVISIBLELINE);
    npp_->ShowTab(1);
    EXPECT_TRUE(e(SCI_GETALLLINESVISIBLE)) << "the other document is not folded";
    npp_->ShowTab(0);
    EXPECT_EQ(Hidden(), hidden) << "after switching tabs";
    EXPECT_EQ(e(SCI_GETFIRSTVISIBLELINE), top);
    e.GoTo(Long + 60);
    e(SCI_NEWLINE);
    Sleep(200);
    npp_->Command(kSave);
    EXPECT_TRUE(Eventually([&] { return !e(SCI_GETMODIFY); }));
    EXPECT_EQ(Hidden(), hidden) << "after saving";
    npp_->Command(kUnfoldAll);
    Sleep(200);
    npp_->ShowTab(1);
    npp_->ShowTab(0);
    EXPECT_TRUE(e(SCI_GETALLLINESVISIBLE)) << "unfolded sections stay unfolded";
}

TEST_F(RealFold, F07_NothingStaysWhenOff) {
    npp_->ShowTab(1);
    ClickButton(One);
    npp_->ShowTab(0);
    ClickButton(One);
    npp_->Check(kRender, false);
    EXPECT_TRUE(e(SCI_GETALLLINESVISIBLE));
    EXPECT_TRUE(Buttons().empty());
    npp_->ShowTab(1);
    EXPECT_TRUE(e(SCI_GETALLLINESVISIBLE)) << "hidden tab";
    EXPECT_TRUE(Buttons().empty()) << "hidden tab";
    npp_->Check(kRender, true);
    EXPECT_FALSE(Buttons().empty());
    ClickButton(One);
    npp_->Choose(kNormalText);
    EXPECT_TRUE(e(SCI_GETALLLINESVISIBLE)) << "another language";
    EXPECT_TRUE(Buttons().empty()) << "another language";
}

TEST_F(RealFold, F08_LineBelowFoldedHeading) {
    const auto lineBelow = [&] {
        const Image image = e.Picture();
        const int y = e.LineTop(One) + 2 * e.LineHeight() - 1;
        const auto color = static_cast<COLORREF>(e(SCI_STYLEGETFORE, STYLE_DEFAULT));
        return image.At(image.width - 60, y) == color && image.At(image.width - 60, y - 2) != color;
    };
    EXPECT_FALSE(lineBelow());
    ClickButton(One);
    ASSERT_EQ(e.ExtraRows(One), 1);
    EXPECT_TRUE(Eventually(lineBelow));
    EXPECT_EQ(e.Text(), Text());
    EXPECT_EQ(e(SCI_GETMODIFY), 0);
}

// --- Headings ---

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

TEST_F(RealHeading, H06_CaretHeadingStaysLarge) {
    e(SCI_SETCARETPERIOD, 0);
    ASSERT_TRUE(Eventually([&] { return npp_->HasOverlay(); }));
    const Ink before = InkOf(e, Heading2);
    ASSERT_GT(before.bottom - before.top, e.LineHeight() * 8 / 10);
    const double width = static_cast<double>(e(SCI_POINTXFROMPOSITION, 0, 10) - e.TextLeft()) / 10;
    e.GoTo(Body);
    e.Key(VK_DOWN);
    ASSERT_TRUE(Eventually([&] { return e.CaretLine() == Heading2; }));
    // Only its mark appears, in the size of the text: "##" instead of the default symbol "#".
    EXPECT_TRUE(Eventually([&] { return std::abs(InkOf(e, Heading2).right - before.right - 1.6 * width) < 3; })) << InkOf(e, Heading2).right << " after " << before.right;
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
    // The default font is monospaced, so text positions can be calculated. The first heading is drawn at the default 180%.
    const double width = static_cast<double>(e(SCI_POINTXFROMPOSITION, 0, 10) - e.TextLeft()) / 10;
    ASSERT_TRUE(Eventually([&] { return npp_->HasOverlay(); }));
    for (const int dy : {2, e.LineHeight(), 2 * e.LineHeight() - 3}) {
        for (const int column : {3, 8}) {
            e.GoTo(First);
            ASSERT_TRUE(Eventually([&] { return e.ExtraRows(Heading1) == 1; }, DoubleClickTime() + 1000));
            Sleep(100);
            e.Click(e.TextLeft() + static_cast<int>(width * 1.8 * (column + 0.2)), e.LineTop(Heading1) + dy);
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

// --- Body text ---

class RealTextEdit : public RealText {
protected:
    // Replaces the document, and puts the caret on the last line.
    void Show(const std::string& text) {
        e(SCI_DELETERANGE, 0, e(SCI_GETLENGTH));
        for (const char c : text) {
            if (c == '\n') e(SCI_NEWLINE);
            else SendMessageW(e.Handle(), WM_CHAR, static_cast<WPARAM>(c), 1);
        }
        e(SCI_SETFIRSTVISIBLELINE, 0);
    }
    void TearDown() override {
        while (e(SCI_CANUNDO)) e(SCI_UNDO);
        EXPECT_EQ(e.Text(), Document());
        RealText::TearDown();
    }
    // Whether the first character of a line is hidden
    bool Hides(Sci_Position line) {
        const auto start = e(SCI_POSITIONFROMLINE, line);
        return e(SCI_POINTXFROMPOSITION, 0, start) == e(SCI_POINTXFROMPOSITION, 0, start + 1);
    }
};

TEST_F(RealTextEdit, T08_LinesAboveFollowWhatIsTyped) {
    Show("**one\ntwo\nthree**");
    EXPECT_TRUE(Eventually([&] { return !Hides(0); })) << "the caret is after the closing mark";
    e.GoTo(0);
    e.Key(VK_RIGHT);
    EXPECT_FALSE(Hides(0));
    e.GoTo(2);
    e(SCI_LINEEND);
    SendMessageW(e.Handle(), WM_CHAR, ' ', 1);
    EXPECT_TRUE(Eventually([&] { return Hides(0); })) << "the closing mark is two lines below";
    e(SCI_DELETERANGE, static_cast<uptr_t>(e(SCI_GETLENGTH) - 2), 1);
    EXPECT_TRUE(Eventually([&] { return !Hides(0); }));
}

TEST_F(RealTextEdit, B12_BothMarksWithTheCaretInTheBlock) {
    Show("a\n\n```c\nx\n\ny\n```\n\n> ~~~\n> z\n> ~~~\n\nb");
    const auto shown = [&](bool first, bool second) {
        return Eventually([&] {
            return e.IsSource(2) == first && e.IsSource(6) == first && Hides(8) == false && e(SCI_STYLEGETVISIBLE, static_cast<uptr_t>(e(SCI_GETSTYLEAT, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, 8) + 2)))) == sptr_t{second} &&
                   e(SCI_STYLEGETVISIBLE, static_cast<uptr_t>(e(SCI_GETSTYLEAT, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, 10) + 2)))) == sptr_t{second};
        });
    };
    e.GoTo(0);
    ASSERT_TRUE(shown(false, false));
    for (sptr_t line = 1; line <= 12; ++line) {
        e.Key(VK_DOWN);
        ASSERT_TRUE(Eventually([&] { return e.CaretLine() == line; })) << line;
        EXPECT_TRUE(shown(line >= 2 && line <= 6, line >= 8 && line <= 10)) << line;
    }
    for (const sptr_t line : {4, 9, 0, 6, 10, 2, 12}) {
        e.GoTo(line);
        EXPECT_TRUE(shown(line >= 2 && line <= 6, line >= 8 && line <= 10)) << "to " << line;
    }
    // The option turns it off for the caret, but not for selected text.
    e.GoTo(3);
    npp_->Check(kReveal, false);
    EXPECT_TRUE(shown(false, false));
    e(SCI_SETSEL, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, 3)), e(SCI_POSITIONFROMLINE, 3) + 1);
    EXPECT_TRUE(shown(true, false));
    npp_->Check(kReveal, true);
    // Lines typed in the block move its end, and a mark typed in it closes it there.
    e.GoTo(3);
    e.Insert(e(SCI_GETCURRENTPOS), "1\n2\n");
    EXPECT_TRUE(Eventually([&] { return e.IsSource(2) && e.IsSource(8); }));
    e(SCI_UNDO);
    e.GoTo(3);
    EXPECT_TRUE(shown(true, false));
    e.Insert(e(SCI_POSITIONFROMLINE, 5), "```\n");
    EXPECT_TRUE(Eventually([&] { return e.IsSource(2) && e.IsSource(5); }));
    e.GoTo(0);
    EXPECT_TRUE(Eventually([&] { return !e.IsSource(2) && !e.IsSource(5); }));
}

TEST_F(RealTextEdit, B07_Checkboxes) {
    Show("- [ ] a\n- [x] b\n> 1. [x] c\n\nd");
    // Number of pixels in the color of the checkbox on this line
    const auto pixels = [&](sptr_t line, int style) {
        const auto color = static_cast<COLORREF>(e(SCI_STYLEGETFORE, static_cast<uptr_t>(style)));
        const Image image = e.Picture();
        int count = 0;
        for (int y = e.LineTop(line), end = y + e.LineHeight(); y < end; ++y)
            for (int x = e.TextLeft(); x < e.TextLeft() + 80; ++x) count += image.At(x, y) == color;
        return count;
    };
    const int size = e.LineHeight() * 7 / 10;
    EXPECT_TRUE(Eventually([&] { return pixels(0, markdown::Unchecked) >= size; })) << "outline";
    EXPECT_LT(pixels(0, markdown::Unchecked), 4 * size) << "empty inside";
    EXPECT_GT(pixels(1, markdown::Checked), size * size / 3) << "filled";
    EXPECT_GT(pixels(2, markdown::Checked), size * size / 3) << "in a quote";
    // The box does not cover the text after it.
    const auto text = e(SCI_POINTXFROMPOSITION, 0, 6), box = e(SCI_POINTXFROMPOSITION, 0, 2);
    EXPECT_GE(text - box, size);
    EXPECT_LE(text - box, 2 * e.LineHeight());
    e.GoTo(1);
    EXPECT_TRUE(Eventually([&] { return e.IsSource(1) && pixels(1, markdown::Checked) == 0; })) << "the caret line is source";
    npp_->Check(kReveal, false);
    EXPECT_TRUE(Eventually([&] { return pixels(1, markdown::Checked) > size * size / 3; })) << "rendered on the caret line";
}

TEST_F(RealTextEdit, B11_BarOfACallout) {
    Show("> [!TIP]\n> a\n\n> b\n\nc");
    const auto bar = [&](sptr_t line) { return static_cast<int>(e(SCI_GETSTYLEAT, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line)))) & 0xFF); };
    ASSERT_TRUE(Eventually([&] { return bar(1) == markdown::CalloutBar1 + 1 && bar(3) == markdown::QuoteBar; })) << bar(1) << " " << bar(3);
    const auto color = [&](int style) { return e(SCI_STYLEGETFORE, static_cast<uptr_t>(style)); };
    EXPECT_EQ(color(bar(1)), color(markdown::Callout1 + 1));
    EXPECT_NE(color(bar(1)), color(bar(3)));
    EXPECT_EQ(e(SCI_STYLEGETVISIBLE, static_cast<uptr_t>(bar(1))), 0) << "shown as the symbol of a bar";
    // The lines below follow when the mark changes.
    e(SCI_DELETERANGE, 5, 1);
    EXPECT_TRUE(Eventually([&] { return bar(1) == markdown::QuoteBar; }));
    e(SCI_UNDO);
    e.GoTo(5);
    EXPECT_TRUE(Eventually([&] { return bar(1) == markdown::CalloutBar1 + 1; }));
}

TEST_F(RealTextEdit, T17_NumbersFollowTheDocument) {
    Show("a[^x]\n\n[^x]: b\n\nc");
    // What is shown for the footnote at the start of the text of line 2
    const auto shown = [&]() -> std::string {
        const auto style = static_cast<uptr_t>(e(SCI_GETSTYLEAT, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, 2))) & 0xFF);
        return e(SCI_STYLEGETVISIBLE, style) ? "" : std::to_string(style);
    };
    ASSERT_TRUE(Eventually([&] { return !shown().empty(); })) << "no number";
    const std::string first = shown();
    // Another footnote before it takes the number 1.
    e(SCI_GOTOPOS, static_cast<uptr_t>(e(SCI_GETLENGTH)));
    e(SCI_NEWLINE);
    e(SCI_NEWLINE);
    for (const char c : std::string("[^y]: d")) SendMessageW(e.Handle(), WM_CHAR, static_cast<WPARAM>(c), 1);
    e(SCI_GOTOPOS, 0);
    for (const char c : std::string("[^y]")) SendMessageW(e.Handle(), WM_CHAR, static_cast<WPARAM>(c), 1);
    EXPECT_TRUE(Eventually([&] { return !shown().empty() && shown() != first; })) << "the number did not change";
}

TEST_F(RealTextEdit, T18_DoubleClickingANumber) {
    Show("a [^note] b\n\n[^note]: text\n\nc");
    ASSERT_TRUE(Eventually([&] { return !e.IsSource(0) && !e.IsSource(2); }));
    const auto click = [&](sptr_t line, sptr_t column) {
        Sleep(DoubleClickTime() + 100);
        const int x = static_cast<int>(e(SCI_POINTXFROMPOSITION, 0, e(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line)) + column)) + 5;
        e.Clicks(x, e.LineTop(line) + e.LineHeight() / 2, 2);
    };
    click(0, 2);
    EXPECT_TRUE(Eventually([&] { return e.CaretLine() == 2; }));
    e.GoTo(4);
    ASSERT_TRUE(Eventually([&] { return !e.IsSource(2); }));
    click(2, 0);
    EXPECT_TRUE(Eventually([&] { return e(SCI_GETCURRENTPOS) == 2; })) << e(SCI_GETCURRENTPOS);
}

TEST_F(RealTextEdit, B10_ClickingACheckbox) {
    const std::string text = "- [ ] a\n- [x] b\n> 1. [X] c\n\nd";
    // The document is typed with Notepad++'s own line endings.
    Show(text);
    const std::string before = e.Text();
    const auto changed = [&](const std::string& from, const std::string& to) {
        std::string want = before;
        return want.replace(want.find(from), from.size(), to);
    };
    const int middle = e.LineHeight() / 2, half = e.LineHeight() * 35 / 100;
    const auto x = [&](sptr_t line, sptr_t column) {
        return static_cast<int>(e(SCI_POINTXFROMPOSITION, 0, e(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line)) + column)) + half;
    };
    ASSERT_TRUE(Eventually([&] { return !e.IsSource(0); }));
    const auto caret = e(SCI_GETCURRENTPOS);
    e.Click(x(0, 2), e.LineTop(0) + middle);
    EXPECT_EQ(e.Text(), changed("[ ]", "[x]"));
    EXPECT_EQ(e(SCI_GETCURRENTPOS), caret);
    e(SCI_UNDO);
    EXPECT_EQ(e.Text(), before) << "one undo";
    e.GoTo(4);
    ASSERT_TRUE(Eventually([&] { return !e.IsSource(0); }));
    e.Click(x(1, 2), e.LineTop(1) + middle);
    EXPECT_EQ(e.Text(), changed("[x]", "[ ]"));
    e.Click(x(1, 2), e.LineTop(1) + middle);
    EXPECT_EQ(e.Text(), before) << "a quick second click";
    e.Click(x(2, 5), e.LineTop(2) + middle);
    EXPECT_EQ(e.Text(), changed("[X]", "[ ]")) << "in a quote";
    e(SCI_UNDO);
    e.GoTo(4);
    ASSERT_TRUE(Eventually([&] { return !e.IsSource(0) && !e.IsSource(2); }));

    e.MouseDown(x(0, 2), e.LineTop(0) + middle);
    EXPECT_EQ(e.Text(), before) << "not before the release";
    e.MouseUp(x(0, 2) + 200, e.LineTop(0) + middle);
    EXPECT_EQ(e.Text(), before) << "released elsewhere";
    e(SCI_SETREADONLY, 1);
    e.Click(x(0, 2), e.LineTop(0) + middle);
    e(SCI_SETREADONLY, 0);
    EXPECT_EQ(e.Text(), before) << "read-only";
    e.GoTo(0);
    ASSERT_TRUE(Eventually([&] { return e.IsSource(0); }));
    e.Click(x(0, 2), e.LineTop(0) + middle);
    EXPECT_EQ(e.Text(), before) << "source line";
}

TEST_F(RealTextEdit, T11_CharacterReferencesAreReplaced) {
    // Whether another character is shown instead of the character reference at this position. Which one is checked by the unit test.
    const auto shown = [&](sptr_t line, sptr_t column) {
        const auto style = static_cast<uptr_t>(e(SCI_GETSTYLEAT, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line)) + column)));
        return style >= markdown::StyleEnd && !e(SCI_STYLEGETVISIBLE, style);
    };
    const auto width = [&](sptr_t line, sptr_t from, sptr_t to) {
        const auto start = e(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line));
        return e(SCI_POINTXFROMPOSITION, 0, start + to) - e(SCI_POINTXFROMPOSITION, 0, start + from);
    };
    Show("&copy; **&lt;**\n\n&copy;&copy;\n\nend");
    EXPECT_TRUE(Eventually([&] { return shown(0, 0); }));
    EXPECT_TRUE(shown(0, 9));
    EXPECT_TRUE(e(SCI_STYLEGETBOLD, static_cast<uptr_t>(e(SCI_GETSTYLEAT, 9)))) << "bold like the text around it";
    EXPECT_FALSE(e(SCI_STYLEGETBOLD, static_cast<uptr_t>(e(SCI_GETSTYLEAT, 0))));
    EXPECT_GT(width(0, 0, 6), 0);
    EXPECT_LT(width(0, 0, 6), e.LineHeight());
    EXPECT_NEAR(static_cast<double>(width(2, 0, 12)), 2.0 * static_cast<double>(width(0, 0, 6)), 1) << "twice";
    // One that has not been used before
    e.GoTo(4);
    for (const char* c = " &Omega;"; *c; ++c) SendMessageW(e.Handle(), WM_CHAR, static_cast<WPARAM>(*c), 1);
    e(SCI_LINEEND);
    e.GoTo(1);
    EXPECT_TRUE(Eventually([&] { return shown(4, 1) && width(4, 1, 8) > 0 && width(4, 1, 8) < e.LineHeight(); }));
    e.GoTo(0);
    EXPECT_TRUE(Eventually([&] { return !shown(0, 0) && shown(0, 9); })) << "only the one next to the caret";
}

TEST_F(RealTextEdit, T09_DefinitionBelowMakesTheLink) {
    Show("[one]\n\ntext\n\n[one]: u");
    EXPECT_TRUE(Eventually([&] { return Hides(0); }));
    e(SCI_DELETERANGE, static_cast<uptr_t>(e(SCI_GETLENGTH) - 3), 3);
    EXPECT_TRUE(Eventually([&] { return !Hides(0); })) << "the definition is gone";
}

TEST_F(RealText, T04_OnlyWhatTheCaretTouchesIsSource) {
    // text **bold** *italic* ~~old~~ [link](https://example.com)
    const auto shown = [&](std::initializer_list<int> columns) {
        const auto start = e(SCI_POSITIONFROMLINE, Body);
        for (const int column : {5, 11, 14, 21, 23, 28, 31, 36})
            if ((e(SCI_STYLEGETVISIBLE, static_cast<uptr_t>(e(SCI_GETSTYLEAT, static_cast<uptr_t>(start + column)))) != 0) !=
                (std::find(columns.begin(), columns.end(), column) != columns.end()))
                return false;
        return true;
    };
    const auto at = [&](sptr_t column) { e(SCI_GOTOPOS, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, Body) + column)); };
    ASSERT_TRUE(Eventually([&] { return shown({}) && !e.IsSource(Item); }));
    at(0);
    Sleep(200);
    EXPECT_TRUE(shown({})) << "in the text before them";
    // With the keyboard, the caret passes every character of the source.
    for (int column = 1; column <= 58; ++column) {
        e.Key(VK_RIGHT);
        ASSERT_TRUE(Eventually([&] { return e(SCI_GETCURRENTPOS) == e(SCI_POSITIONFROMLINE, Body) + column; })) << column;
        const bool right = column < 5     ? Eventually([&] { return shown({}); })
                           : column <= 13 ? Eventually([&] { return shown({5, 11}); })
                           : column <= 22 ? Eventually([&] { return shown({14, 21}); })
                           : column <= 30 ? Eventually([&] { return shown({23, 28}); })
                                          : Eventually([&] { return shown({31, 36}); });
        EXPECT_TRUE(right) << column;
    }
    for (int column = 57; column >= 0; --column) {
        e.Key(VK_LEFT);
        ASSERT_TRUE(Eventually([&] { return e(SCI_GETCURRENTPOS) == e(SCI_POSITIONFROMLINE, Body) + column; })) << "back to " << column;
    }
    EXPECT_TRUE(Eventually([&] { return shown({}); }));
    e.GoTo(Item);
    EXPECT_TRUE(Eventually([&] { return e.IsSource(Item); })) << "at the mark of the list";
    e(SCI_LINEEND);
    EXPECT_TRUE(Eventually([&] { return !e.IsSource(Item); })) << "at the end of the text";
    // Typing and deleting next to hidden marks
    at(18);
    e.Key(VK_BACK);
    EXPECT_TRUE(Eventually([&] { return e.Text().find("*itlic*") != std::string::npos; })) << e.Text().substr(0, 90);
    while (e(SCI_CANUNDO)) e(SCI_UNDO);
}

TEST_F(RealText, T05_SelectedLinesAreSource) {
    e(SCI_SETSEL, e(SCI_POSITIONFROMLINE, Body) + 1, e(SCI_POSITIONFROMLINE, Heading2) + 1);
    EXPECT_TRUE(Eventually([&] { return e.IsSource(Body) && e.IsSource(Heading2); }));
    EXPECT_FALSE(e.IsSource(Item));
    // In one line only what is selected
    const auto start = static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, Body));
    e(SCI_SETSEL, start + 7, static_cast<sptr_t>(start) + 17);
    const auto visible = [&](uptr_t column) { return e(SCI_STYLEGETVISIBLE, static_cast<uptr_t>(e(SCI_GETSTYLEAT, start + column))) != 0; };
    EXPECT_TRUE(Eventually([&] { return visible(5) && visible(11) && visible(14) && visible(21) && !visible(23) && !visible(36); }));
    e(SCI_GOTOPOS, 0);
    EXPECT_TRUE(Eventually([&] { return !e.IsSource(Body) && !e.IsSource(Heading2); }));
}

TEST_F(RealText, T06_CaretLineStaysRenderedWhenOptionIsOff) {
    npp_->Check(kReveal, false);
    e(SCI_GOTOPOS, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, Body) + 7));
    Sleep(300);
    EXPECT_FALSE(e.IsSource(Body));
    npp_->Check(kReveal, true);
    EXPECT_TRUE(Eventually([&] { return e(SCI_STYLEGETVISIBLE, static_cast<uptr_t>(e(SCI_GETSTYLEAT, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, Body) + 5)))) != 0; }));
}

TEST_F(RealText, T07_RepeatedClicksSelectWhatWasClicked) {
    const int width = static_cast<int>(e(SCI_POINTXFROMPOSITION, 0, 10) - e.TextLeft()) / 10;
    // The "italic" of "text bold italic". After the first click the hidden marks appear and the text shifts to the right.
    const int x = e.TextLeft() + 25 * width / 2, y = e.LineTop(Body) + e.LineHeight() / 2;
    e.Clicks(x, y, 2);
    EXPECT_EQ(e.Selected(), "italic");
    e.GoTo(First);
    Sleep(DoubleClickTime() + 100);
    e.Clicks(x, y, 3);
    EXPECT_EQ(e.Selected(), "text **bold** *italic* ~~old~~ [link](https://example.com)\n");
}

// Links that lead to other places of the document or to other files. Web addresses are not opened here, because a browser would appear.
class RealTextLinks : public testing::Test {
protected:
    enum { First, Text, HeadingLink, Table = 4, Far = 8, Program = 10, Target = 70 };
    void SetUp() override {
        std::string text = "first\nsee [**this** file](b.md) x\n# To [there](#the-place)\n\n| a |\n|---|\n| [cell](b.md#second-one) |\n\n"
                           "[label][l] and https://example.com\n\n[no](c.exe:x) [none](missing.md)\n\n[l]: b.md\n";
        for (int i = 13; i < Target; ++i) text += "line\n";
        text += "## The *place*\n";
        for (int i = 0; i < 80; ++i) text += "line\n";
        std::string other = "# First one\n";
        for (int i = 0; i < 60; ++i) other += "line\n";
        other += "# Second one\n";
        for (int i = 0; i < 80; ++i) other += "line\n";
        npp_ = std::make_unique<Notepad>(Options{.text = text, .others = {{"b.md", other}}});
        ASSERT_TRUE(npp_->Started());
        e = npp_->Editors()[0];
        ASSERT_TRUE(Eventually([&] { return !e.IsSource(Text) && npp_->HasOverlay(); }));
        text_ = text;
    }
    void TearDown() override {
        if (npp_ && npp_->Started()) {
            if (HasFailure()) SaveFailure(*npp_);
            EXPECT_EQ(e(SCI_GETMODIFY), 0) << "opening a link changed a document";
        }
    }
    int X(sptr_t line, const std::string& part) const {
        const auto start = static_cast<size_t>(e(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line)));
        return static_cast<int>(e(SCI_POINTXFROMPOSITION, 0, static_cast<sptr_t>(text_.find(part, start)))) + 4;
    }
    int Y(sptr_t line) const { return e.LineTop(line) + e.LineHeight() / 2; }
    bool Shows(const char* file) const { return npp_->Title().find(file) != std::string::npos; }

    std::unique_ptr<Notepad> npp_;
    Editor e;
    std::string text_;
};

TEST_F(RealTextLinks, T14_DoubleClickOpens) {
    e.Click(X(Text, "file]"), Y(Text));
    Sleep(DoubleClickTime() + 100);
    EXPECT_TRUE(Shows("a.md")) << "one click only moves the caret";
    EXPECT_EQ(e.CaretLine(), Text);
    e.GoTo(First);
    Sleep(200);
    e.Clicks(X(Text, " x"), Y(Text), 2);
    Sleep(300);
    EXPECT_TRUE(Shows("a.md")) << "beside the link";
    e.GoTo(First);
    Sleep(DoubleClickTime() + 100);
    e.Clicks(X(Text, "file]"), Y(Text), 2, X(Text, "file]") + 60);
    Sleep(300);
    EXPECT_TRUE(Shows("a.md")) << "dragging";
    e.GoTo(First);
    Sleep(DoubleClickTime() + 100);
    e.Clicks(X(Text, "file]"), Y(Text), 2);
    EXPECT_TRUE(Eventually([&] { return Shows("b.md"); }));
}

TEST_F(RealTextLinks, T14_LabelsAndSourceLines) {
    // The mark by which the plugin knows that Notepad++ opens an address itself
    EXPECT_TRUE(Eventually([&] { return e(SCI_INDICATORVALUEAT, 8, static_cast<sptr_t>(text_.find("https://")) + 3) != 0; }));
    EXPECT_EQ(e(SCI_INDICATORVALUEAT, 8, static_cast<sptr_t>(text_.find("label"))), 0);
    e.GoTo(Far);
    ASSERT_TRUE(Eventually([&] { return e.IsSource(Far); }));
    e.Clicks(X(Far, "abel]"), Y(Far), 2);
    EXPECT_TRUE(Eventually([&] { return Shows("b.md"); }));
}

TEST_F(RealTextLinks, T15_WhatIsNotOpened) {
    for (const char* part : {"no]", "none]"}) {
        e.GoTo(First);
        Sleep(DoubleClickTime() + 100);
        e.Clicks(X(Program, part), Y(Program), 2);
        Sleep(300);
        EXPECT_TRUE(Shows("a.md")) << part;
        EXPECT_EQ(e.CaretLine(), Program);
    }
}

TEST_F(RealTextLinks, T16_HeadingInTheDocument) {
    // The heading is enlarged, so the link is further right than in the source.
    const int x = e.TextLeft() + e.LineHeight() * 6, y = e.LineTop(HeadingLink) + e.LineHeight();
    e.Clicks(x, y, 2);
    EXPECT_TRUE(Eventually([&] { return e.CaretLine() == Target; })) << e.CaretLine();
    EXPECT_NEAR(e.LineTop(Target), 0, 2 * e.LineHeight());
}

TEST_F(RealTextLinks, T16_HeadingInAnotherFile) {
    e.Clicks(e.TextLeft() + e.LineHeight(), Y(Table + 2), 2);
    EXPECT_TRUE(Eventually([&] { return Shows("b.md") && e.CaretLine() == 61; })) << e.CaretLine();
}

// --- Tables ---

TEST_F(RealTable, G03_DelimiterStaysNextToCaret) {
    ASSERT_TRUE(Eventually([&] { return HasTableLine(Delimiter); }));
    for (const sptr_t line : {Header, Row1}) {
        e.GoTo(line);
        Sleep(200);
        EXPECT_TRUE(HasTableLine(Delimiter)) << "caret on line " << line + 1;
    }
}

TEST_F(RealTable, G04_GridStaysWithTheCaret) {
    ASSERT_TRUE(Eventually([&] { return HasTableLine(Header) && HasTableLine(Delimiter) && HasTableLine(Row2); }));
    e.GoTo(Delimiter);
    EXPECT_TRUE(Eventually([&] { return !HasTableLine(Delimiter); }));
    EXPECT_TRUE(HasTableLine(Header) && HasTableLine(Row2));
    e(SCI_GOTOPOS, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, Row2) + 2));
    EXPECT_TRUE(Eventually([&] { return HasTableLine(Delimiter); }));
    EXPECT_TRUE(HasTableLine(Header) && HasTableLine(Row2));
    EXPECT_EQ(Bars(Row2), 3);
    // Selected text in several cells or lines is source.
    const auto start = e(SCI_POSITIONFROMLINE, Row2);
    e(SCI_SETSEL, static_cast<uptr_t>(start + 2), start + 7);
    EXPECT_TRUE(Eventually([&] { return Bars(Row2) == 0 && Bars(Row1) == 3; }));
    e(SCI_SETSEL, static_cast<uptr_t>(start + 2), start + 3);
    EXPECT_TRUE(Eventually([&] { return Bars(Row2) == 3; })) << "in one cell";
    e(SCI_SETSEL, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, Header)), start + 3);
    EXPECT_TRUE(Eventually([&] { return Bars(Header) == 0 && Bars(Row1) == 0 && Bars(Row2) == 0; }));
}

TEST_F(RealTable, G05_ClickingBorders) {
    const struct {
        sptr_t below;  // click the line directly above this line
        sptr_t target;
    } borders[] = {{Header, Header}, {Row2, Row2}, {AfterTable, AfterTable}};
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
    EXPECT_TRUE(Eventually([&] { return Bars(2) == 3 && Bars(0) == 3; }));
    e.GoTo(8);
    Sleep(DoubleClickTime() + 100);
    ASSERT_TRUE(Eventually([&] { return Bars(6) == 3; }));
    e.Click(LeftBar(6) + e.LineHeight() / 2, e.LineTop(6) + e.LineHeight() / 2);
    const auto pos = static_cast<uptr_t>(e(SCI_GETCURRENTPOS));
    EXPECT_TRUE(e(SCI_GETCHARAT, pos) == '3' || e(SCI_GETCHARAT, pos - 1) == '3') << "at " << pos;
}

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
        for (int x = 0, y = e.LineTop(line) + e.LineHeight() / 2; x < image.width; ++x)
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

TEST_F(RealTableCaret, G04_OnlyTheCellWithTheCaretIsSource) {
    const auto before = Lines(2);
    ASSERT_EQ(before.size(), 3u);
    const int em = static_cast<int>(e(SCI_POINTXFROMPOSITION, 0, 5) - e(SCI_POINTXFROMPOSITION, 0, 4));
    Go(2, 12);
    EXPECT_TRUE(Eventually([&] {  // "[x](y)" is two characters wider than "link"
        const auto now = Lines(2);
        return now.size() == 3 && now[1] == before[1] && now[2] >= before[2] + 2 * em - 2 && now[2] <= before[2] + 3 * em;
    }));
    EXPECT_EQ(Lines(0), Lines(2)) << "the other rows follow";
    EXPECT_EQ(Lines(3), Lines(2));
    Go(2, 4);
    EXPECT_TRUE(Eventually([&] { const auto now = Lines(2); return now.size() == 3 && now[1] > before[1] && now[2] - now[1] == before[2] - before[1]; }));
    e.GoTo(5);
    EXPECT_TRUE(Eventually([&] { return Lines(2) == before; }));
}

TEST_F(RealTableCaret, G11_ArrowKeysMoveFromCellToCell) {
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

TEST_F(RealTableCaret, G12_NoHiddenBarIsDeleted) {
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

TEST_F(RealTableCaret, G13_CaretAndTypingInTheGrid) {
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

TEST_F(RealTableCaret, G13_CaretStaysOnScreen) {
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

// --- Settings ---

// --- Diagrams ---

namespace {

// Finds the processes that a process has started, and those that they have started.
std::vector<DWORD> Descendants(DWORD parent) {
    std::vector<DWORD> found = {parent};
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    for (size_t i = 0; i < found.size(); ++i) {
        PROCESSENTRY32W entry{sizeof entry};
        for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry))
            if (entry.th32ParentProcessID == found[i] && entry.th32ProcessID != found[i]) found.push_back(entry.th32ProcessID);
    }
    CloseHandle(snapshot);
    found.erase(found.begin());
    return found;
}

// Waits for connections, to see whether anything is requested
struct Listener {
    Listener() {
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data)) return;
        server = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        int size = sizeof address;
        if (bind(server, reinterpret_cast<sockaddr*>(&address), size) || listen(server, 5)) return;
        getsockname(server, reinterpret_cast<sockaddr*>(&address), &size);
        port = ntohs(address.sin_port);
    }
    ~Listener() {
        closesocket(server);
        WSACleanup();
    }
    Listener(const Listener&) = delete;
    Listener& operator=(const Listener&) = delete;
    bool Called(long seconds) const {
        fd_set waiting;
        FD_ZERO(&waiting);
        FD_SET(server, &waiting);
        const timeval limit{seconds, 0};
        return select(0, &waiting, nullptr, nullptr, &limit) != 0;
    }
    SOCKET server = INVALID_SOCKET;
    int port = 0;
};

class RealDiagram : public testing::Test {
protected:
    static void SetUpTestSuite() { npp_ = std::make_unique<Notepad>(Options{.text = "a\n"}); }
    static void TearDownTestSuite() { npp_.reset(); }
    void SetUp() override {
        ASSERT_TRUE(npp_ && npp_->Started());
        e = npp_->Editors()[0];
        npp_->Resize(900, 900);
    }
    void TearDown() override {
        if (npp_ && npp_->Started() && HasFailure()) SaveFailure(*npp_);
    }
    void Show(const std::string& text) const {
        e(SCI_DELETERANGE, 0, e(SCI_GETLENGTH));
        e.Insert(0, text);
        e.GoTo(0);
        e(SCI_SETFIRSTVISIBLELINE, 0);
        Sleep(DoubleClickTime() + 100);
    }
    // How many violet pixels these lines have. The boxes of a diagram have a border in that color.
    int Violet(sptr_t first, sptr_t last) const {
        const Image image = e.Picture();
        int count = 0;
        for (int y = std::max(0, e.LineTop(first)), end = e.LineTop(last) + e.LineHeight() * (1 + e.ExtraRows(last)); y < end; ++y)
            for (int x = e.TextLeft(); x < image.width; ++x) {
                const COLORREF c = image.At(x, y);
                count += c != CLR_INVALID && GetBValue(c) > GetRValue(c) + 30 && GetBValue(c) > GetGValue(c) + 30;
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

    static std::unique_ptr<Notepad> npp_;
    Editor e;
};
std::unique_ptr<Notepad> RealDiagram::npp_;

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
    ASSERT_TRUE(Drawn(2, 16));
    const auto width = [&] {
        RECT rc{};
        GetClientRect(e.Handle(), &rc);
        return static_cast<int>(rc.right);
    };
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

// --- Images ---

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

class RealImage : public testing::Test {
protected:
    static constexpr COLORREF kGreen = RGB(10, 200, 30), kOrange = RGB(250, 120, 10);
    static void SetUpTestSuite() {
        npp_ = std::make_unique<Notepad>(Options{.text = "a\n", .others = {{"green.bmp", Bitmap(120, 90, kGreen)}, {"wide.bmp", Bitmap(3000, 300, kGreen)}, {"orange.bmp", Bitmap(60, 30, kOrange)},
                                                                           {"broken.png", "no picture"}, {"other.md", "# other\n"}}});
    }
    static void TearDownTestSuite() { npp_.reset(); }
    void SetUp() override {
        ASSERT_TRUE(npp_ && npp_->Started());
        npp_->ShowTab(0);
        e = npp_->Editors()[0];
        npp_->Resize(900, 900);
    }
    void TearDown() override {
        if (npp_ && npp_->Started() && HasFailure()) SaveFailure(*npp_);
    }
    void Show(const std::string& text) const {
        e(SCI_DELETERANGE, 0, e(SCI_GETLENGTH));
        e.Insert(0, text);
        e.GoTo(0);
        e(SCI_SETFIRSTVISIBLELINE, 0);
        Sleep(DoubleClickTime() + 100);
    }
    // Where this color is on screen
    RECT Area(COLORREF color) const {
        const Image image = e.Picture();
        RECT area{image.width, image.height, 0, 0};
        for (LONG y = 0; y < image.height; ++y)
            for (LONG x = e.TextLeft(); x < image.width; ++x)
                if (image.At(x, y) == color) area = {std::min(area.left, x), std::min(area.top, y), std::max(area.right, x + 1), std::max(area.bottom, y + 1)};
        return area;
    }
    bool Shows(COLORREF color) const {
        return Eventually([&] { const RECT area = Area(color); return area.right > area.left; });
    }

    static std::unique_ptr<Notepad> npp_;
    Editor e;
};
std::unique_ptr<Notepad> RealImage::npp_;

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
    const SOCKET connection = accept(server.server, nullptr, nullptr);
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

// --- Math ---

namespace {

class RealMath : public RealImage {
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

TEST(RealSettings, S07_InvalidFileShowsDefaults) {
    const Notepad npp(Options{.settings = "{\"custom\": {\"heading1\": {\"scale\": 100}", .text = Document()});
    ASSERT_TRUE(npp.Started());
    const Editor e = npp.Editors()[0];
    EXPECT_TRUE(Eventually([&] { return e.ExtraRows(Heading1) == 1; }));
    EXPECT_FALSE(e.IsSource(Body));
    if (testing::Test::HasFailure()) SaveFailure(npp);
}

TEST(RealSettings, S08_FileIsApplied) {
    const Notepad npp(Options{.settings = "{\"custom\": {\"heading1\": {\"scale\": 100, \"color\": \"#010203\"}}}", .text = Document()});
    ASSERT_TRUE(npp.Started());
    const Editor e = npp.Editors()[0];
    EXPECT_TRUE(Eventually([&] { return e.ExtraRows(Heading2) == 1; }));
    EXPECT_EQ(e.ExtraRows(Heading1), 0);
    EXPECT_EQ(e(SCI_STYLEGETFORE, markdown::Heading1), RGB(1, 2, 3));
    if (testing::Test::HasFailure()) SaveFailure(npp);
}

TEST(RealSettings, B10_CheckboxShownAsACharacter) {
    const Notepad npp(Options{.settings = "{\"custom\": {\"taskUnchecked\": {\"glyph\": \"o\"}}}", .text = "a\n\n- [ ] b\n"});
    ASSERT_TRUE(npp.Started());
    const Editor e = npp.Editors()[0];
    ASSERT_TRUE(Eventually([&] { return !e.IsSource(2); }));
    e.Click(static_cast<int>(e(SCI_POINTXFROMPOSITION, 0, 5)) + 3, e.LineTop(2) + e.LineHeight() / 2);
    EXPECT_EQ(e.Text(), "a\n\n- [x] b\n");
    if (testing::Test::HasFailure()) SaveFailure(npp);
}

// --- Plugin ---

namespace {

// Compares with how things look in a Notepad++ without the plugin.
class RealPlugin : public testing::Test {
protected:
    // Notepad++ opens .md and .markdown in the Markdown language, and .txt and .mkd as normal text.
    enum Tab { Md, Markdown, Txt, Mkd, TabCount };
    static Options Files(bool plugin) { return {.plugin = plugin, .files = {"a.md", "b.markdown", "c.txt", "d.mkd"}, .text = Document()}; }
    static void SetUpTestSuite() {
        const Notepad plain(Files(false));
        if (!plain.Started()) return;
        for (int i = 0; i < TabCount; ++i) {
            plain.ShowTab(i);
            plain_.push_back(plain.Editors()[0].Capture());
        }
    }
    static void TearDownTestSuite() { plain_.clear(); }

    void SetUp() override {
        ASSERT_EQ(plain_.size(), size_t{TabCount}) << "Notepad++ without the plugin did not start";
        npp_ = std::make_unique<Notepad>(Files(true));
        ASSERT_TRUE(npp_->Started());
        e = npp_->Editors()[0];
        npp_->ShowTab(0);
        ASSERT_TRUE(Eventually([&] { return e.ExtraRows(Heading1) == 1; })) << "headings are not rendered";
    }
    void TearDown() override {
        if (npp_ && npp_->Started() && HasFailure()) SaveFailure(*npp_);
        npp_.reset();
    }

    static std::vector<Look> plain_;
    std::unique_ptr<Notepad> npp_;
    Editor e;
};
std::vector<Look> RealPlugin::plain_;

}  // namespace

TEST_F(RealPlugin, P01_OffLooksLikeNoPlugin) {
    ASSERT_NE(Difference(e.Capture(), plain_[0]), "") << "nothing was rendered";
    npp_->Check(kRender, false);
    EXPECT_EQ(Difference(e.Capture(), plain_[0]), "");
    EXPECT_FALSE(npp_->HasOverlay());
    for (const sptr_t line : {Heading1, Body, Row1}) {
        e.GoTo(line);
        Sleep(200);
        EXPECT_EQ(Difference(e.Capture(), plain_[0]), "") << "caret on line " << line + 1;
    }
}

TEST_F(RealPlugin, P02_HiddenTabLooksLikeNoPlugin) {
    npp_->ShowTab(Markdown);
    ASSERT_NE(Difference(e.Capture(), plain_[Markdown]), "") << "nothing was rendered";
    npp_->Check(kRender, false);
    EXPECT_EQ(Difference(e.Capture(), plain_[Markdown]), "") << "visible tab";
    npp_->ShowTab(0);
    EXPECT_EQ(Difference(e.Capture(), plain_[0]), "") << "hidden tab";
}

TEST_F(RealPlugin, P03_OffInBothViews) {
    npp_->Command(kCloneToOtherView);
    ASSERT_TRUE(Eventually([&] { return npp_->Editors().size() == 2; }));
    Sleep(300);
    npp_->Check(kRender, false);
    for (const Editor& editor : npp_->Editors()) EXPECT_EQ(Difference(editor.Capture(), plain_[0]), "");
}

TEST_F(RealPlugin, P04_OnAgainLooksTheSame) {
    const Look on = e.Capture();
    npp_->Check(kRender, false);
    npp_->Check(kRender, true);
    EXPECT_EQ(Difference(e.Capture(), on), "");
    EXPECT_TRUE(Eventually([&] { return npp_->HasOverlay(); }));
}

TEST_F(RealPlugin, P05_OtherFilesAreLeftAlone) {
    for (const int tab : {Txt, Mkd}) {
        npp_->ShowTab(tab);
        EXPECT_EQ(Difference(e.Capture(), plain_[static_cast<size_t>(tab)]), "") << "tab " << tab;
        EXPECT_FALSE(npp_->HasOverlay()) << "tab " << tab;
    }
}

TEST_F(RealPlugin, P06_DocumentIsNeverModified) {
    for (const bool on : {true, false, true}) {
        npp_->Check(kRender, on);
        for (const sptr_t line : {Heading1, Body, Row1, Last}) {
            e.GoTo(line);
            Sleep(100);
        }
        EXPECT_EQ(e(SCI_GETMODIFY), 0);
        EXPECT_EQ(e(SCI_CANUNDO), 0);
        EXPECT_EQ(e.Text(), Document());
    }
}

TEST_F(RealPlugin, P07_ProcessEnds) {
    ASSERT_TRUE(Eventually([&] { return npp_->HasOverlay(); })) << "nothing was drawn, so this would not reproduce the hang";
    EXPECT_TRUE(npp_->Close());
}

TEST_F(RealPlugin, P08_LastUsedViewDecides) {
    npp_->Command(kCloneToOtherView);
    ASSERT_TRUE(Eventually([&] { return npp_->Editors().size() == 2; }));
    Sleep(300);
    const auto editors = npp_->Editors();
    const auto use = [&](const Editor& editor, sptr_t line) {
        editor.Click(editor.TextLeft() + 5, editor.LineTop(line) + editor.LineHeight() / 2);
        Sleep(DoubleClickTime() + 300);
    };
    // Clicks a heading, which gives the view the focus, and selects it with the line below.
    const auto select = [&](const Editor& editor, sptr_t line) {
        use(editor, line);
        editor(SCI_SETSEL, static_cast<uptr_t>(editor(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line))), editor(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line + 1)));
        Sleep(300);
    };
    select(editors[0], Heading1);
    EXPECT_EQ(e.ExtraRows(Heading1), 0);
    select(editors[1], Heading2);
    for (int i = 0; i < 25; ++i) {
        ASSERT_EQ(e.ExtraRows(Heading2), 0) << "sample " << i;
        ASSERT_EQ(e.ExtraRows(Heading1), 1) << "sample " << i;
        Sleep(20);
    }
    select(editors[0], Heading1);
    EXPECT_EQ(e.ExtraRows(Heading1), 0);
    EXPECT_EQ(e.ExtraRows(Heading2), 1);
}

TEST_F(RealPlugin, P09_LanguageTurnsRenderingOff) {
    const Look on = e.Capture();
    npp_->Choose(kNormalText);
    EXPECT_EQ(Difference(e.Capture(), plain_[Txt]), "") << "must look like any normal text file";
    EXPECT_FALSE(npp_->HasOverlay());
    EXPECT_TRUE(npp_->IsChecked(kRender)) << "the plugin option itself stays on";
    // While the language is not Markdown, turning the plugin option off and on does not render either.
    npp_->Check(kRender, false);
    npp_->Check(kRender, true);
    EXPECT_EQ(Difference(e.Capture(), plain_[Txt]), "");
    npp_->Choose(kMarkdown);
    EXPECT_EQ(Difference(e.Capture(), on), "");
}

TEST_F(RealPlugin, P09_OptionOffKeepsLanguageOnly) {
    npp_->ShowTab(Txt);
    npp_->Check(kRender, false);
    npp_->Choose(kMarkdown);
    EXPECT_EQ(Difference(e.Capture(), plain_[Md]), "") << "only Notepad++'s own highlighting";
}

TEST_F(RealPlugin, P09_MarkdownLanguageOnAnyFile) {
    const Look on = e.Capture();
    for (const int tab : {Txt, Mkd}) {
        npp_->ShowTab(tab);
        npp_->Choose(kMarkdown);
        EXPECT_EQ(Difference(e.Capture(), on), "") << "tab " << tab;
    }
    npp_->ShowTab(Md);
    npp_->ShowTab(Txt);
    EXPECT_EQ(Difference(e.Capture(), on), "") << "after switching tabs";
}

TEST_F(RealPlugin, P10_EachViewFollowsItsDocument) {
    npp_->Command(kMoveToOtherView);  // moves a.md; the other tabs stay in the original view
    ASSERT_TRUE(Eventually([&] { return npp_->Editors().size() == 2; }));
    const auto editors = npp_->Editors();
    // b.markdown, c.txt and d.mkd stay in the original view in this order. The render option applies to both views.
    const auto check = [&](int tab, bool markdown) {
        npp_->ShowTab(tab);
        npp_->ShowOtherView();
        npp_->Check(kRender, false);
        npp_->Check(kRender, true);
        int rendered = 0;
        for (const Editor& editor : editors) rendered += editor.ExtraRows(Heading1);
        EXPECT_EQ(rendered, markdown ? 2 : 1) << "tab " << tab;
    };
    check(0, true);
    check(1, false);
    npp_->ShowTab(1);
    npp_->Choose(kMarkdown);  // c.txt is rendered because of its language, not its extension
    check(1, true);
}

// Not a RealPlugin test, because the crash did not happen while another Notepad++ was running, such as the one those tests share.
TEST(RealPluginExit, P11_ForcedExitDoesNotCrash) {
    // Even alone, it happened only about once in three times.
    for (int i = 0; i < 12; ++i) {
        Notepad npp({.text = "text\n\n# Heading\n\n| a | b |\n|---|---|\n| 1 | 2 |\n"});
        ASSERT_TRUE(npp.Started());
        ASSERT_TRUE(Eventually([&] { return npp.HasOverlay(); })) << "nothing was drawn, so this would not reproduce the crash";
        ASSERT_EQ(npp.ForceExit(7), 7u) << "run " << i;
    }
}

int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (!UsePrivateDesktop()) std::puts("note: running on the user's desktop");
    return RUN_ALL_TESTS();
}

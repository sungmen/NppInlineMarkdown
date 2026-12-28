// SPDX-License-Identifier: GPL-3.0-or-later
// Folding by heading, in a real Notepad++. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include "real.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

using namespace notepad;
using namespace real;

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

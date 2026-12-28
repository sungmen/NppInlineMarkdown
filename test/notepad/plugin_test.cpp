// SPDX-License-Identifier: GPL-3.0-or-later
// Turning rendering on and off, languages, two views and the end of the process, in a real Notepad++. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include "real.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

using namespace notepad;
using namespace real;

namespace {

constexpr UINT kMoveToOtherView = 10001, kCloneToOtherView = 10002;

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

    inline static std::vector<Look> plain_;
    std::unique_ptr<Notepad> npp_;
    Editor e;
};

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
TEST_F(RealPlugin, P12_MenuName) { EXPECT_EQ(npp_->MenuOf(kRender), L"Markdown Inline"); }

TEST(RealPluginExit, P11_ForcedExitDoesNotCrash) {
    // Even alone, it happened only about once in three times.
    for (int i = 0; i < 12; ++i) {
        Notepad npp({.text = "text\n\n# Heading\n\n| a | b |\n|---|---|\n| 1 | 2 |\n"});
        ASSERT_TRUE(npp.Started());
        ASSERT_TRUE(Eventually([&] { return npp.HasOverlay(); })) << "nothing was drawn, so this would not reproduce the crash";
        ASSERT_EQ(npp.ForceExit(7), 7u) << "run " << i;
    }
}

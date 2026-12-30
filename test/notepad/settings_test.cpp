// SPDX-License-Identifier: GPL-3.0-or-later
// The settings file, in a real Notepad++. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include "real.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include "markdown/markdown.h"
#include "settings/dialog_ids.h"

using namespace notepad;
using namespace real;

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

TEST(RealSettings, S08_FileBesideTheDllIsNotRead) {
    const Notepad npp(Options{.settingsBesideDll = "{\"custom\": {\"heading1\": {\"scale\": 100}}}", .text = Document()});
    ASSERT_TRUE(npp.Started());
    const Editor e = npp.Editors()[0];
    EXPECT_TRUE(Eventually([&] { return e.ExtraRows(Heading1) == 1; }));
    if (testing::Test::HasFailure()) SaveFailure(npp);
}

TEST(RealSettings, S10_SavedInTheSettingsFolder) {
    const Notepad npp(Options{.text = Document()});
    ASSERT_TRUE(npp.Started());
    const Editor e = npp.Editors()[0];
    ASSERT_TRUE(Eventually([&] { return e.ExtraRows(Heading1) == 1; }));
    EXPECT_FALSE(std::filesystem::exists(npp.SettingsFile()));
    const HWND dialog = npp.OpenDialog(L"Custom...");
    ASSERT_NE(dialog, nullptr);
    SendDlgItemMessageW(dialog, IDC_SCALE, CB_SETCURSEL, 0, 0);  // the smallest size of heading 1
    SendMessageW(dialog, WM_COMMAND, MAKEWPARAM(IDC_SCALE, CBN_SELCHANGE), reinterpret_cast<LPARAM>(GetDlgItem(dialog, IDC_SCALE)));
    SendMessageW(dialog, WM_COMMAND, IDCANCEL, 0);
    EXPECT_TRUE(std::filesystem::exists(npp.SettingsFile()));
    EXPECT_FALSE(std::filesystem::exists(npp.PluginFolder() / "rendercustom.json"));
    EXPECT_TRUE(Eventually([&] { return e.ExtraRows(Heading1) == 0; })) << "not applied";
    if (testing::Test::HasFailure()) SaveFailure(npp);
}

TEST(RealSettings, S09_WindowFollowsTheLanguageOfNotepad) {
    for (const char* language : {"", "korean.xml", "french.xml"}) {
        SCOPED_TRACE(language);
        const bool korean = std::string(language) == "korean.xml";
        const Notepad npp(Options{.language = language});
        ASSERT_TRUE(npp.Started());
        const HWND dialog = npp.OpenDialog(L"Custom...");
        ASSERT_NE(dialog, nullptr);
        const auto text = [&](int id, UINT msg, WPARAM w) {
            wchar_t buffer[256] = {};
            SendMessageW(id ? GetDlgItem(dialog, id) : dialog, msg, w, reinterpret_cast<LPARAM>(buffer));
            return std::wstring(buffer);
        };
        EXPECT_EQ(text(0, WM_GETTEXT, 256), korean ? L"Markdown Inline - 사용자 설정" : L"Markdown Inline - Custom");
        EXPECT_EQ(text(IDC_RESET, WM_GETTEXT, 256), korean ? L"이 항목 초기화(&R)" : L"&Reset this item");
        EXPECT_EQ(text(IDC_ITEMS, LB_GETTEXT, 0), korean ? L"제목 1" : L"Heading 1");
        std::wstring colors;
        const auto count = SendDlgItemMessageW(dialog, IDC_FORE, CB_GETCOUNT, 0, 0);
        for (LRESULT i = 0; i < count; ++i) colors += text(IDC_FORE, CB_GETLBTEXT, static_cast<WPARAM>(i)) + L" ";
        EXPECT_EQ(colors, korean ? L"파랑 초록 주황 보라 빨강 청록 글자색 흐리게 " : L"blue green orange purple red teal default gray ");
        SendMessageW(dialog, WM_COMMAND, IDCANCEL, 0);
    }
}

TEST(RealSettings, H01_SpaceOnlyAfterAChosenSymbol) {
    const Notepad npp(Options{.settings = "{\"custom\": {\"heading2\": {\"glyph\": \">\"}}}", .text = Document()});
    ASSERT_TRUE(npp.Started());
    const Editor e = npp.Editors()[0];
    ASSERT_TRUE(Eventually([&] { return e.ExtraRows(Heading1) == 1 && e.ExtraRows(Heading2) == 1; }));
    const sptr_t first = e(SCI_POSITIONFROMLINE, Heading1), second = e(SCI_POSITIONFROMLINE, Heading2);
    EXPECT_EQ(e(SCI_POINTXFROMPOSITION, 0, first + 2), e.TextLeft()) << "nothing before the text by default";
    // The text after "> " starts where the third character of the body starts.
    const double width = static_cast<double>(e(SCI_POINTXFROMPOSITION, 0, e(SCI_POSITIONFROMLINE, First) + 10) - e.TextLeft()) / 10;
    EXPECT_NEAR(static_cast<double>(e(SCI_POINTXFROMPOSITION, 0, second + 3) - e.TextLeft()), 2 * width, 2);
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

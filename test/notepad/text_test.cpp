// SPDX-License-Identifier: GPL-3.0-or-later
// Text, code blocks and checkboxes, in a real Notepad++. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include "real.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "markdown/markdown.h"

using namespace notepad;
using namespace real;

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

TEST_F(RealTextEdit, H17_UnderlineWithTheCaretInTheHeading) {
    Show("a\n\nb\n===\n\nc\nd\n---\ne\n\n---\nf");
    const auto shown = [&](bool first, bool second) { return Eventually([&] { return e.IsSource(3) == first && e.IsSource(7) == second && !e.IsSource(10); }); };
    e.GoTo(0);
    ASSERT_TRUE(shown(false, false));
    ASSERT_TRUE(Eventually([&] { return e.ExtraRows(2) == 1; }));
    const int top = e.LineTop(11);
    for (const sptr_t line : {1, 2, 3, 4, 5, 6, 7, 8}) {
        e.Key(VK_DOWN);
        ASSERT_TRUE(Eventually([&] { return e.CaretLine() == line; })) << line;
        EXPECT_TRUE(shown(line == 2 || line == 3, line >= 5 && line <= 7)) << line;
        EXPECT_EQ(e.LineTop(11), top) << line;
    }
    for (const sptr_t line : {5, 2, 6, 0}) {
        e.GoTo(line);
        EXPECT_TRUE(shown(line == 2, line == 5 || line == 6)) << "to " << line;
    }
    // The option turns it off for the caret, but not for selected text.
    e.GoTo(2);
    npp_->Check(kReveal, false);
    EXPECT_TRUE(shown(false, false));
    e(SCI_SETSEL, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, 2)), e(SCI_POSITIONFROMLINE, 2) + 1);
    EXPECT_TRUE(shown(true, false));
    npp_->Check(kReveal, true);
    // It follows a line typed into the heading.
    e.GoTo(5);
    e.Insert(e(SCI_POSITIONFROMLINE, 6), "x\n");
    EXPECT_TRUE(Eventually([&] { return e.IsSource(8); }));
    e.GoTo(0);
    EXPECT_TRUE(Eventually([&] { return !e.IsSource(8); }));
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
    // The style that shows the number of the footnote at the start of line 2
    const auto shown = [&]() -> std::string {
        const auto style = static_cast<uptr_t>(e(SCI_GETSTYLEAT, static_cast<uptr_t>(e(SCI_POSITIONFROMLINE, 2) + 1)) & 0xFF);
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

TEST_F(RealTextEdit, T17_OnlyTheFirstTextHasTheNumber) {
    Show("a[^x]\n\n[^x]: b\n\n[^x]: c\n\nd");
    ASSERT_TRUE(Eventually([&] { return !e.IsSource(2); }));
    EXPECT_TRUE(e.IsSource(4)) << "a second text of the footnote";
    // It becomes the first one when the text before it is removed, and stops being it when that comes back.
    const auto from = e(SCI_POSITIONFROMLINE, 2);
    e(SCI_DELETERANGE, static_cast<uptr_t>(from), e(SCI_POSITIONFROMLINE, 4) - from);
    EXPECT_TRUE(Eventually([&] { return !e.IsSource(2); }));
    e(SCI_UNDO);
    e.GoTo(6);
    EXPECT_TRUE(Eventually([&] { return !e.IsSource(2) && e.IsSource(4); }));
    // Another line above moves both.
    e.Insert(0, "z\n");
    e.GoTo(7);
    EXPECT_TRUE(Eventually([&] { return !e.IsSource(3) && e.IsSource(5); }));
}

TEST_F(RealTextEdit, T17_WholeNumberIsShown) {
    // 11 footnotes, each with its text in a line of its own
    std::string references, texts;
    for (int i = 1; i <= 11; ++i) {
        const std::string label = "[^note" + std::to_string(i) + "]";
        references += label + "\n\n";
        texts += label + ": x\n";
    }
    Show(references + texts + "\nc");
    const auto x = [&](sptr_t line, sptr_t column) { return e(SCI_POINTXFROMPOSITION, 0, e(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line)) + column); };
    ASSERT_TRUE(Eventually([&] { return !e.IsSource(0) && !e.IsSource(32); }));
    const auto width = static_cast<double>(x(22, 11) - x(22, 8)) / 3;  // of a character, from ": x"
    // The place after the ']' of the first and the last footnote
    EXPECT_NEAR(static_cast<double>(x(0, 8) - x(0, 0)), 3 * width, 2) << "[1]";
    EXPECT_NEAR(static_cast<double>(x(22, 8) - x(22, 0)), 3 * width, 2) << "[1] at the text";
    EXPECT_NEAR(static_cast<double>(x(20, 9) - x(20, 0)), 4 * width, 2) << "[11]";
    EXPECT_NEAR(static_cast<double>(x(32, 9) - x(32, 0)), 4 * width, 2) << "[11] at the text";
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

TEST_F(RealTextEdit, T19_FootnotesAfterReplaceAll) {
    Show("a[^x]\n\nQQ\n\n[^x]: b\n\nc");
    ASSERT_TRUE(Eventually([&] { return e.IsSource(2) && !e.IsSource(4); }));
    // The new text comes first, so it takes the number (T-17).
    ASSERT_TRUE(npp_->ReplaceAll(L"QQ", L"[^x]: new"));
    ASSERT_EQ(e.Text(), "a[^x]\n\n[^x]: new\n\n[^x]: b\n\nc");
    e.GoTo(6);
    EXPECT_TRUE(Eventually([&] { return !e.IsSource(2) && e.IsSource(4); }));
}

TEST_F(RealTextEdit, T19_TablesAfterReplaceAll) {
    Show("x\n\n| a | b |\n|---|---|\n| QQ | 1 |\n\nc");
    const auto table = [&] {
        const Image image = e.Picture();
        std::vector<COLORREF> pixels;
        for (int y = e.LineTop(2); y < e.LineTop(5); ++y)
            for (int x = e.TextLeft(); x < image.width - 40; ++x) pixels.push_back(image.At(x, y));
        return pixels;
    };
    ASSERT_TRUE(Eventually([&] { return !e.IsSource(2); }));
    Sleep(300);
    const auto before = table();
    ASSERT_TRUE(npp_->ReplaceAll(L"QQ", L"WWWWWWWWWWWWWWWW"));
    ASSERT_NE(e.Text().find("WWWWWWWWWWWWWWWW"), std::string::npos);
    e.GoTo(6);
    EXPECT_TRUE(Eventually([&] { return table() != before; })) << "still the old table";
    Sleep(300);
    const auto after = table();
    e.Insert(e(SCI_GETLENGTH), "z");  // draws everything again
    Sleep(300);
    EXPECT_EQ(table() == after, true) << "another edit changed the table";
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

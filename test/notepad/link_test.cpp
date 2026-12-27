// SPDX-License-Identifier: GPL-3.0-or-later
// Links to other places of the document and to other files, in a real Notepad++. The number at the start of a name is the rule number in docs/BEHAVIOR.md.
#include "real.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>

using namespace notepad;
using namespace real;

namespace {

// Links that lead to other places of the document or to other files. Web addresses are not opened here, because a browser would appear.
class RealLink : public testing::Test {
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

}  // namespace

TEST_F(RealLink, T14_DoubleClickOpens) {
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

TEST_F(RealLink, T14_LabelsAndSourceLines) {
    // The mark by which the plugin knows that Notepad++ opens an address itself
    EXPECT_TRUE(Eventually([&] { return e(SCI_INDICATORVALUEAT, 8, static_cast<sptr_t>(text_.find("https://")) + 3) != 0; }));
    EXPECT_EQ(e(SCI_INDICATORVALUEAT, 8, static_cast<sptr_t>(text_.find("label"))), 0);
    e.GoTo(Far);
    ASSERT_TRUE(Eventually([&] { return e.IsSource(Far); }));
    e.Clicks(X(Far, "abel]"), Y(Far), 2);
    EXPECT_TRUE(Eventually([&] { return Shows("b.md"); }));
}

TEST_F(RealLink, T15_WhatIsNotOpened) {
    for (const char* part : {"no]", "none]"}) {
        e.GoTo(First);
        Sleep(DoubleClickTime() + 100);
        e.Clicks(X(Program, part), Y(Program), 2);
        Sleep(300);
        EXPECT_TRUE(Shows("a.md")) << part;
        EXPECT_EQ(e.CaretLine(), Program);
    }
}

TEST_F(RealLink, T16_HeadingInTheDocument) {
    // The heading is enlarged, so the link is further right than in the source.
    const int x = e.TextLeft() + e.LineHeight() * 6, y = e.LineTop(HeadingLink) + e.LineHeight();
    e.Clicks(x, y, 2);
    EXPECT_TRUE(Eventually([&] { return e.CaretLine() == Target; })) << e.CaretLine();
    EXPECT_NEAR(e.LineTop(Target), 0, 2 * e.LineHeight());
}

TEST_F(RealLink, T16_HeadingInAnotherFile) {
    e.Clicks(e.TextLeft() + e.LineHeight(), Y(Table + 2), 2);
    EXPECT_TRUE(Eventually([&] { return Shows("b.md") && e.CaretLine() == 61; })) << e.CaretLine();
}

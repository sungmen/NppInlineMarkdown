// SPDX-License-Identifier: GPL-3.0-or-later
// Unit tests for settings. The number at the start of a name is the rule number in docs/BEHAVIOR.md.

#include <gtest/gtest.h>

#include <set>

#include "default_theme.h"
#include "markdown/markdown.h"
#include "settings/theme.h"

namespace theme = settings::theme;

namespace {

constexpr uint32_t kFg = 0x000000, kBg = 0xFFFFFF;

class Settings : public testing::Test {
protected:
    void SetUp() override { ASSERT_TRUE(theme_.Load(kDefaultThemeJson)); }
    theme::Theme theme_;
};

std::string HeadingName(int level) { return "heading" + std::to_string(level); }

}  // namespace

TEST_F(Settings, H02_HeadingSizesShrink) {
    for (int i = 1; i < 6; ++i) EXPECT_GT(theme_.Scale(HeadingName(i)), theme_.Scale(HeadingName(i + 1))) << i;
    EXPECT_EQ(theme_.Scale("heading6"), 100);
    EXPECT_EQ(theme_.Scale("link"), 100);
}

TEST_F(Settings, H02_HeadingSizeLimit) {
    std::string json = "{}";
    ASSERT_TRUE(theme::EditCustom(json, "heading1", {{"scale", "150"}}));
    EXPECT_NE(json.find("\"scale\": 150"), std::string::npos);
    ASSERT_TRUE(theme_.Load(json));
    EXPECT_EQ(theme_.Scale("heading1"), 150);
    ASSERT_TRUE(theme_.Load("{\"custom\":{\"heading1\":{\"scale\":900}, \"heading2\":{\"scale\":10}}}"));
    EXPECT_EQ(theme_.Scale("heading1"), 200);
    EXPECT_EQ(theme_.Scale("heading2"), 100);
}

TEST_F(Settings, H13_DefaultHeadingsChangeOnlyInSize) {
    for (int i = 1; i <= 6; ++i) {
        EXPECT_EQ(theme_.Fore(HeadingName(i), false, kFg, kBg), kFg) << i;
        EXPECT_EQ(theme_.Back(HeadingName(i), false, kFg, kBg), kBg) << i;
    }
    ASSERT_TRUE(theme_.Load("{\"custom\":{\"heading1\":{\"color\":\"red\", \"background\":\"red\", \"tint\":14}}}"));
    EXPECT_EQ(theme_.Fore("heading1", false, kFg, kBg), 0x390FD2u);
    EXPECT_EQ(theme_.Back("heading1", false, kFg, kBg), theme::Mix(kBg, 0x390FD2u, 14));
}

TEST_F(Settings, S01_DefaultGlyphsAreAscii) {
    for (const auto& b : theme::Bindings()) {
        if (!b.icons.empty() && !b.element.starts_with("heading")) EXPECT_FALSE(theme_.Glyph(b.element).empty()) << b.element;
        for (const char c : theme_.Glyph(b.element) + theme_.Fallback(b.element)) EXPECT_TRUE(c > ' ' && c < 0x7F) << b.element;
    }
}

TEST_F(Settings, H01_HeadingsHaveNoSymbolByDefault) {
    for (int level = 1; level <= 6; ++level) {
        const std::string element = "heading" + std::to_string(level);
        EXPECT_EQ(theme_.Glyph(element) + theme_.Fallback(element), "") << element;
    }
    ASSERT_TRUE(theme_.Load("{\"custom\":{\"heading1\":{\"glyph\":\">\"}}}"));
    EXPECT_EQ(theme_.Glyph("heading1"), ">") << "chosen in the settings";
}

TEST_F(Settings, B07_CheckboxesAreDrawnByDefault) {
    for (const char* element : {"taskUnchecked", "taskChecked"}) EXPECT_EQ(theme_.Glyph(element), theme::Theme::kBox) << element;
    ASSERT_TRUE(theme_.Load("{\"custom\":{\"taskChecked\":{\"glyph\":\"v\"}}}"));
    EXPECT_EQ(theme_.Glyph("taskChecked"), "v");
}

TEST_F(Settings, S02_EveryStyleHasAnElement) {
    std::set<int> bound;
    for (const auto& b : theme::Bindings()) {
        bound.insert(b.styles.begin(), b.styles.end());
        constexpr uint32_t missing = 0x123456;
        if (b.element != "codeBlock" && !b.element.starts_with("heading"))
            EXPECT_NE(theme_.Fore(b.element, false, missing, kBg), missing) << b.element;
    }
    for (int s = markdown::Dim; s < markdown::StyleEnd; ++s)
        if (s != markdown::Bold && s != markdown::Italic && s != markdown::BoldItalic) EXPECT_EQ(bound.count(s), 1u) << s;
}

TEST_F(Settings, S03_LightAndDarkColors) {
    EXPECT_EQ(theme_.Fore("calloutCaution", false, kFg, kBg), 0x390FD2u) << "stored as BGR";
    EXPECT_EQ(theme_.Fore("calloutCaution", true, kFg, kBg), 0xA88BF3u);
    EXPECT_EQ(theme_.Back("link", false, kFg, kBg), kBg);
    EXPECT_EQ(theme_.Back("codeBlock", false, kFg, kBg), theme::Mix(kBg, kFg, 7));
    ASSERT_EQ(theme_.Palette().size(), 6u);
    EXPECT_EQ(theme_.Palette()[0], "blue");
}

TEST_F(Settings, S04_OnlyWrittenKeysChange) {
    ASSERT_TRUE(theme_.Load("\xEF\xBB\xBF{\"elements\":{\"bullet1\":{\"glyph\":\"\\u25b6\",\"color\":\"#010203\"}}}"));
    EXPECT_EQ(theme_.Glyph("bullet1"), "\xE2\x96\xB6");
    EXPECT_EQ(theme_.Fore("bullet1", false, kFg, kBg), 0x030201u);
    EXPECT_EQ(theme_.Fallback("bullet1"), "*");
    ASSERT_TRUE(theme_.Load("{\"elements\":{\"image\":{\"glyph\":\"\\ud83d\\uddbc\"}}}"));
    EXPECT_EQ(theme_.Glyph("image"), "\xF0\x9F\x96\xBC") << "surrogate pair";
}

TEST_F(Settings, S05_CustomWins) {
    ASSERT_TRUE(theme_.Load("{\"custom\":{\"link\":{\"color\":\"green\"}}, \"elements\":{\"link\":{\"color\":\"red\"}}}"));
    EXPECT_TRUE(theme_.IsCustom("link"));
    EXPECT_FALSE(theme_.IsCustom("image"));
    EXPECT_EQ(theme_.Value("link", "color"), "green");
    EXPECT_EQ(theme_.Base("link", "color"), "red");
    EXPECT_EQ(theme_.Fore("link", false, kFg, kBg), 0x2E8B2Eu);
}

TEST(SettingsFile, S06_FirstCustomEntry) {
    std::string json = "{}";
    ASSERT_TRUE(theme::EditCustom(json, "link", {{"glyph", "\xE2\x86\x92"}, {"tint", "14"}}));
    EXPECT_EQ(json, "{\n  \"custom\": {\n    \"link\": { \"glyph\": \"\xE2\x86\x92\", \"tint\": 14 }\n  }\n}");
}

TEST(SettingsFile, S06_RestOfFileIsKept) {
    const std::string head = "\xEF\xBB\xBF{\r\n  \"elements\": { \"link\": {\"color\":  \"red\"} }";
    std::string json = head + "\r\n}\r\n";
    ASSERT_TRUE(theme::EditCustom(json, "link", {{"color", "\"\\\x01"}}));
    EXPECT_EQ(json, head + ",\r\n  \"custom\": {\r\n    \"link\": { \"color\": \"\\\"\\\\\\u0001\" }\r\n  }\r\n}\r\n");
    ASSERT_TRUE(theme::EditCustom(json, "link", {{"color", "green"}}));
    ASSERT_TRUE(theme::EditCustom(json, "bullet1", {{"color", "blue"}}));

    const size_t at = theme::FindCustom(json, "link");
    ASSERT_NE(at, std::string::npos);
    EXPECT_GT(at, json.find("custom"));
    EXPECT_EQ(json.substr(at, 6), "\"link\"");
    EXPECT_EQ(theme::FindCustom(json, "image"), std::string::npos);

    ASSERT_TRUE(theme::EditCustom(json, "link", {{"color", std::nullopt}}));
    ASSERT_TRUE(theme::EditCustom(json, "bullet1", {}));
    EXPECT_EQ(json, head + ",\r\n  \"custom\": {}\r\n}\r\n");
}

TEST(SettingsFile, S06_CustomInTheMiddle) {
    std::string json = "{\"custom\": {\"a\": {\"note\": \"k\"}}, \"z\": 1}";
    ASSERT_TRUE(theme::EditCustom(json, "b", {{"color", "fg"}}));
    EXPECT_NE(json.find("\"note\": \"k\""), std::string::npos);
    EXPECT_TRUE(json.ends_with(", \"z\": 1}")) << json;
}

TEST_F(Settings, S07_InvalidJsonChangesNothing) {
    ASSERT_TRUE(theme_.Load("{\"elements\":{\"bullet1\":{\"glyph\":\"x\"}}}"));
    for (const char* bad : {"", "[]", "{", "{\"a\":}", "{\"a\":1,}", "{\"a\":x}", "{} x", "{\"a\":\"\\u12\"}",
                            "{\"elements\":{\"bullet1\":{\"glyph\":\"?\"}}"}) {
        EXPECT_FALSE(theme_.Load(bad)) << bad;
        EXPECT_EQ(theme_.Glyph("bullet1"), "x") << bad;
        std::string json = bad;
        EXPECT_FALSE(theme::EditCustom(json, "link", {{"glyph", "y"}})) << bad;
        EXPECT_EQ(json, bad);
    }
}

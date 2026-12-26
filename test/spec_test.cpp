// SPDX-License-Identifier: GPL-3.0-or-later
// Checks that the rules in docs/BEHAVIOR.md and the tests are fully matched with each other.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <regex>
#include <set>
#include <string>

namespace {

namespace fs = std::filesystem;

std::string Read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

struct Rule {
    bool unit = false, real = false;
    bool operator==(const Rule&) const = default;
};

// A row of a rule table: | H-01 | Rule | Unit, Real |. The Korean version has "단위, 실제" in the last cell.
std::map<std::string, Rule> Rules(const char* file = "BEHAVIOR.md", const char* unit = "Unit",
                                  const char* real = "Real") {
    std::map<std::string, Rule> rules;
    const std::string text = Read(fs::path(SOURCE_DIR) / "docs" / file);
    const std::regex row(R"(\| ([A-Z])-(\d\d) \|.*\| ([^|\r\n]*) \|)");
    for (std::sregex_iterator it(text.begin(), text.end(), row), end; it != end; ++it) {
        const std::string id = (*it)[1].str() + (*it)[2].str(), kind = (*it)[3];
        EXPECT_FALSE(rules.contains(id)) << id << " is defined twice";
        rules[id] = {kind.find(unit) != std::string::npos, kind.find(real) != std::string::npos};
    }
    return rules;
}

// Collects rule numbers from TEST(Name, H01_...). real selects the test files that use a real Notepad++.
std::set<std::string> Tested(bool real) {
    std::set<std::string> ids;
    const std::regex test(R"(\nTEST(?:_F|_P)?\(\w+, ([A-Z]\d\d)_\w+\))");
    for (const auto& entry : fs::directory_iterator(fs::path(SOURCE_DIR) / "test")) {
        const std::string name = entry.path().filename().string();
        if (!name.ends_with("_test.cpp") || name.starts_with("notepad") != real) continue;
        const std::string text = Read(entry.path());
        for (std::sregex_iterator it(text.begin(), text.end(), test), end; it != end; ++it) ids.insert((*it)[1]);
    }
    return ids;
}

}  // namespace

TEST(Spec, EveryRuleHasTests) {
    const auto unit = Tested(false), real = Tested(true);
    const auto rules = Rules();
    ASSERT_FALSE(rules.empty());
    for (const auto& [id, rule] : rules) {
        EXPECT_TRUE(rule.unit || rule.real) << id << " does not say how it is checked";
        EXPECT_EQ(rule.unit, unit.contains(id)) << id << ": unit test";
        EXPECT_EQ(rule.real, real.contains(id)) << id << ": Notepad++ test";
    }
}

TEST(Spec, EveryTestHasARule) {
    const auto rules = Rules();
    for (const bool real : {false, true})
        for (const auto& id : Tested(real)) EXPECT_TRUE(rules.contains(id)) << id << " is not in docs/BEHAVIOR.md";
}

TEST(Spec, KoreanVersionHasTheSameRules) {
    const auto english = Rules(), korean = Rules("BEHAVIOR.ko.md", "단위", "실제");
    for (const auto& [id, rule] : english) {
        ASSERT_TRUE(korean.contains(id)) << id << " is not in docs/BEHAVIOR.ko.md";
        EXPECT_TRUE(rule == korean.at(id)) << id << " is checked differently in docs/BEHAVIOR.ko.md";
    }
    for (const auto& [id, rule] : korean) EXPECT_TRUE(english.contains(id)) << id << " is not in docs/BEHAVIOR.md";
}

// Sample documents are Windows files: CRLF line endings, UTF-8 without BOM.
TEST(Spec, SamplesAreWindowsFiles) {
    const fs::path folder = fs::path(SOURCE_DIR) / "test" / "testMDFile";
    int count = 0;
    for (const auto& file : fs::recursive_directory_iterator(folder)) {
        const std::string name = file.path().filename().string();
        if (!name.ends_with(".md") && !name.ends_with(".svg")) continue;
        ++count;
        const std::string text = Read(file.path());
        if (name.ends_with(".md") && !name.ends_with(".ko.md"))
            EXPECT_TRUE(fs::exists(folder / (file.path().stem().string() + ".ko.md"))) << name << " has no Korean version";
        ASSERT_FALSE(text.empty()) << name;
        EXPECT_FALSE(text.starts_with("\xEF\xBB\xBF")) << name << " has a BOM";
        EXPECT_TRUE(text.ends_with("\r\n")) << name;
        for (size_t i = 0; i < text.size(); ++i)
            if (text[i] == '\n' || text[i] == '\r')
                ASSERT_TRUE(text[i] == '\n' ? i > 0 && text[i - 1] == '\r' : text.substr(i, 2) == "\r\n") << name << " at byte " << i;
    }
    EXPECT_GT(count, 20);
}

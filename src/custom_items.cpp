// SPDX-License-Identifier: GPL-3.0-or-later
#include "custom_items.h"

#include <windows.h>

namespace custom {
namespace items {

constexpr Item kItems[] = {
    {"heading1", Kind::Heading, L"Heading 1", L"제목 1"},
    {"heading2", Kind::Heading, L"Heading 2", L"제목 2"},
    {"heading3", Kind::Heading, L"Heading 3", L"제목 3"},
    {"heading4", Kind::Heading, L"Heading 4", L"제목 4"},
    {"heading5", Kind::Heading, L"Heading 5", L"제목 5"},
    {"heading6", Kind::Heading, L"Heading 6", L"제목 6"},
    {"link", Kind::Link, L"Link", L"링크"},
    {"image", Kind::Image, L"Image", L"그림"},
    {"bullet1", Kind::Bullet, L"Bullet level 1", L"글머리 1단계"},
    {"bullet2", Kind::Bullet, L"Bullet level 2", L"글머리 2단계"},
    {"bullet3", Kind::Bullet, L"Bullet level 3", L"글머리 3단계"},
    {"bullet4", Kind::Bullet, L"Bullet level 4", L"글머리 4단계"},
    {"orderedList", Kind::Plain, L"Numbered list", L"번호 목록"},
    {"taskUnchecked", Kind::Unchecked, L"Task: open", L"할 일"},
    {"taskChecked", Kind::Checked, L"Task: done", L"끝난 일"},
    {"quoteBar", Kind::Quote, L"Quote bar", L"인용문 막대"},
    {"calloutNote", Kind::Callout, L"Callout: note", L"콜아웃 NOTE"},
    {"calloutTip", Kind::Callout, L"Callout: tip", L"콜아웃 TIP"},
    {"calloutImportant", Kind::Callout, L"Callout: important", L"콜아웃 IMPORTANT"},
    {"calloutWarning", Kind::Callout, L"Callout: warning", L"콜아웃 WARNING"},
    {"calloutCaution", Kind::Callout, L"Callout: caution", L"콜아웃 CAUTION"},
    {"horizontalRule", Kind::Rule, L"Horizontal rule", L"수평선"},
    {"strikethrough", Kind::Plain, L"Strikethrough", L"취소선"},
    {"inlineCode", Kind::Plain, L"Inline code", L"인라인 코드"},
    {"codeBlock", Kind::Plain, L"Code block", L"코드 블록"},
    {"codeFence", Kind::Plain, L"Code fence", L"코드 블록 기호"},
    {"codeLanguage", Kind::Plain, L"Code language", L"코드 언어 이름"},
    {"tableLine", Kind::Plain, L"Table lines", L"표 선"},
    {"dim", Kind::Plain, L"Markdown marks", L"마크다운 기호"},
};

constexpr std::pair<const char*, const wchar_t*> kColorNames[] = {
    {"red", L"빨강"},   {"orange", L"주황"}, {"green", L"초록"}, {"teal", L"청록"},
    {"blue", L"파랑"},  {"purple", L"보라"}, {"fg", L"글자색"},  {"dim", L"흐리게"},
};

}  // namespace items

std::span<const Item> Items() { return items::kItems; }
std::span<const std::pair<const char*, const wchar_t*>> ColorNames() { return items::kColorNames; }

// ASCII symbols, which show in any font, come first; symbols that a font may lack come after them.
std::vector<std::wstring> Candidates(const Item& item) {
    const wchar_t* list = L"";
    std::vector<std::wstring> out;
    switch (item.kind) {
    case Kind::Plain: return out;
    case Kind::Heading: {
        // Show the symbols containing the level number first.
        const auto level = static_cast<wchar_t>(item.element[7] - '1');
        for (const wchar_t base : {L'1', L'A', L'①', L'❶', L'Ⅰ', L'ⅰ', L'⑴'})
            out.emplace_back(1, static_cast<wchar_t>(base + level));
        out.insert(out.begin(), L"#");
        list = L"*+=->@§■□◆◇●○▶▷►★☆";
        break;
    }
    case Kind::Bullet: list = L"*o+-=>~.@#•–●○◆◇■□▪▫▶▷►➤★☆✦✧◦‣→✓"; break;
    case Kind::Link: list = L">^@*+~#§↗→➜➔⇒⇗⤴↪※⧉"; break;
    case Kind::Image: list = L"#@*%&=▣▦▤◙⊞◩"; break;
    case Kind::Unchecked: list = L"_o-.□☐○◯▢◻◇"; break;
    case Kind::Checked: list = L"vxVX*+√✓✔☑■●◆"; break;
    case Kind::Quote: list = L"|>:»│┃█▋▊▌▍▎▏❝❯"; break;
    case Kind::Rule: list = L"-=_~*.·•─━═┄┅┈╌"; break;
    case Kind::Callout: list = L"!i?*x+#>@●★◆▲■ℹ⚠✎✚☞"; break;
    }
    if (item.kind == Kind::Unchecked || item.kind == Kind::Checked) out.emplace_back(L"box");  // drawn, not a character
    for (const wchar_t* p = list; *p;) {
        const size_t n = IS_HIGH_SURROGATE(*p) ? 2 : 1;
        out.emplace_back(p, n);
        p += n;
    }
    return out;
}

}  // namespace custom

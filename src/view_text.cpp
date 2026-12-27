// SPDX-License-Identifier: GPL-3.0-or-later
// Text styles: sets colors, font styles and symbols, and styles each line.
#include <algorithm>
#include <string>

#include "markdown.h"
#include "view.h"

namespace view {

// Replaces characters that the document code page cannot represent with an ASCII fallback.
// glyph is UTF-8. fallback is used if the document code page cannot represent it.
std::string Encode(const std::string& glyph, const std::string& fallback, UINT codepage) {
    if (codepage == CP_UTF8) return glyph.empty() ? fallback : glyph;
    wchar_t wide[16] = {};
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, glyph.c_str(), -1, wide, 16) <= 1) return fallback;
    char buf[32] = {};
    BOOL lossy = FALSE;
    const int n = WideCharToMultiByte(codepage, WC_NO_BEST_FIT_CHARS, wide, -1, buf, sizeof buf, nullptr, &lossy);
    return n > 1 && !lossy ? buf : fallback;
}

UINT CodePage(const View& v) {
    const auto codepage = static_cast<UINT>(v(SCI_GETCODEPAGE));
    return codepage ? codepage : GetACP();
}

bool IsDark(COLORREF bg) { return GetRValue(bg) * 299 + GetGValue(bg) * 587 + GetBValue(bg) * 114 < 128000; }

// Spaces that, together with the space after the mark, make room for a drawn checkbox
static std::string BoxSpace(const View& v) {
    const auto space = std::max<sptr_t>(v(SCI_TEXTWIDTH, STYLE_DEFAULT, reinterpret_cast<sptr_t>(" ")), 1);
    const auto needed = v(SCI_TEXTHEIGHT, 0) * 9 / 10;
    return std::string(static_cast<size_t>(std::clamp<sptr_t>((needed + space - 1) / space - 1, 1, 4)), ' ');
}

void DefineStyles(View& v) {
    const auto fg = static_cast<COLORREF>(v(SCI_STYLEGETFORE, STYLE_DEFAULT));
    const auto bg = static_cast<COLORREF>(v(SCI_STYLEGETBACK, STYLE_DEFAULT));
    const bool dark = IsDark(bg);
    const UINT cp = CodePage(v);

    const auto set = [&](int style, COLORREF fore, COLORREF back) {
        v(SCI_STYLESETFORE, style, fore);
        v(SCI_STYLESETBACK, style, back);
    };
    const auto conceal = [&](int style, const std::string& rep) {
        v(SCI_STYLESETVISIBLE, style, FALSE);
        v(SCI_STYLESETINVISIBLEREPRESENTATION, style, reinterpret_cast<sptr_t>(rep.c_str()));
    };

    using namespace markdown;
    for (int style = Hidden; style < StyleEnd; ++style) set(style, fg, bg);
    set(Text, fg, bg);
    conceal(Hidden, "");
    conceal(CodeHidden, "");

    for (const auto& binding : theme::Bindings()) {
        const COLORREF fore = g_options.theme.Fore(binding.element, dark, fg, bg);
        const COLORREF back = g_options.theme.Back(binding.element, dark, fg, bg);
        for (const int s : binding.styles) set(s, fore, back);
        const std::string glyph = g_options.theme.Glyph(binding.element);
        const std::string rep = glyph == theme::Theme::kBox ? BoxSpace(v) : Encode(glyph, g_options.theme.Fallback(binding.element), cp);
        for (const int s : binding.icons) conceal(s, rep);
        for (int i = 0; i < 5 && binding.element == "quoteBar"; ++i) conceal(CalloutBar1 + i, rep);
    }

    v(SCI_STYLESETBOLD, Bold, TRUE);
    v(SCI_STYLESETITALIC, Italic, TRUE);
    v(SCI_STYLESETBOLD, BoldItalic, TRUE);
    v(SCI_STYLESETITALIC, BoldItalic, TRUE);
    for (const int s : {Code, CodeMark, CodeHidden, CodeLang}) v(SCI_STYLESETEOLFILLED, s, TRUE);
    v(SCI_STYLESETBOLD, CodeLang, TRUE);
    v(SCI_STYLESETUNDERLINE, Link, TRUE);
    for (int i = 0; i < 6; ++i) {
        for (const int s : {Heading1 + i, HeadingIcon1 + i}) {
            v(SCI_STYLESETBOLD, s, TRUE);
            v(SCI_STYLESETEOLFILLED, s, TRUE);
        }
    }
    for (int i = 0; i < 5; ++i)
        for (const int s : {Callout1 + i, CalloutIcon1 + i}) v(SCI_STYLESETBOLD, s, TRUE);
    v(SCI_EOLANNOTATIONSETVISIBLE, EOLANNOTATION_STANDARD);
    v.entities = 0;
    DefineEntities(v);
}

void DefineEntities(View& v) {
    const auto& entities = markdown::Entities();
    for (; v.entities < entities.size(); ++v.entities) {
        const auto& [base, glyph] = entities[v.entities];
        const auto from = static_cast<uptr_t>(base), to = static_cast<uptr_t>(markdown::StyleEnd) + v.entities;
        constexpr std::pair<unsigned, unsigned> looks[] = {
            {SCI_STYLEGETFORE, SCI_STYLESETFORE}, {SCI_STYLEGETBACK, SCI_STYLESETBACK}, {SCI_STYLEGETWEIGHT, SCI_STYLESETWEIGHT},
            {SCI_STYLEGETITALIC, SCI_STYLESETITALIC}, {SCI_STYLEGETUNDERLINE, SCI_STYLESETUNDERLINE}, {SCI_STYLEGETEOLFILLED, SCI_STYLESETEOLFILLED}};
        for (const auto& [get, set] : looks) v(set, to, v(get, from));
        v(SCI_STYLESETVISIBLE, to, FALSE);
        v(SCI_STYLESETINVISIBLEREPRESENTATION, to, reinterpret_cast<sptr_t>(glyph.c_str()));
    }
}

bool UpdateReferences(View& v) {
    if (!v.referencesOld) return false;
    v.referencesOld = false;
    const auto length = static_cast<size_t>(v(SCI_GETLENGTH));
    const auto* text = reinterpret_cast<const char*>(v(SCI_GETCHARACTERPOINTER));
    auto found = markdown::FindReferences({text, length});
    found.unicode = CodePage(v) == CP_UTF8;
    const bool same = found.LooksLike(*v.references);
    v.references = std::make_shared<markdown::References>(std::move(found));
    return !same;
}

markdown::Source SourceOf(const View& v) {
    markdown::Source source;
    source.count = static_cast<int>(v(SCI_GETLINECOUNT));
    source.line = [&v](int line) {
        std::string text(static_cast<size_t>(v(SCI_LINELENGTH, line)), '\0');
        if (!text.empty()) v(SCI_GETLINE, line, reinterpret_cast<sptr_t>(text.data()));
        return text;
    };
    source.state = [&v](int line) { return static_cast<int>(v(SCI_GETLINESTATE, line)); };
    return source;
}

void StyleLines(const View& v, Sci_Position first, Sci_Position last) {
    const markdown::Source source = SourceOf(v);
    bool started = false;
    Sci_Position from = first, to = first;
    markdown::StyleLines(source, static_cast<int>(first), static_cast<int>(last), [&](int line) { return RevealOf(v, line); }, *v.references,
        [&](int line, const std::string& styles, int state) {
            if (!started) v(SCI_STARTSTYLING, v(SCI_POSITIONFROMLINE, line)), from = line;
            started = true;
            to = line;
            if (!styles.empty()) v(SCI_SETSTYLINGEX, styles.size(), reinterpret_cast<sptr_t>(styles.data()));
            v(SCI_SETLINESTATE, line, state);
        });
    if (started) UpdateFolds(v, from, to);
}

}  // namespace view

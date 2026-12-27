// SPDX-License-Identifier: GPL-3.0-or-later
#include "view/rule.h"

#include <algorithm>
#include <string>

#include "markdown/markdown.h"
#include "view/text.h"

namespace view::rule {

// Draws horizontal rules as end-of-line (EOL) annotations, without changing the document.
void UpdateRules(const View& v) {
    const auto first = v(SCI_DOCLINEFROMVISIBLE, v(SCI_GETFIRSTVISIBLELINE));
    const auto last = std::min<sptr_t>(v(SCI_GETLINECOUNT) - 1,
        v(SCI_DOCLINEFROMVISIBLE, v(SCI_GETFIRSTVISIBLELINE) + v(SCI_LINESONSCREEN) + 1));
    std::string rule;
    for (auto line = first; line <= last; ++line) {
        if (!v(SCI_GETLINEVISIBLE, line)) continue;
        const bool want = (v.LineState(line) & markdown::IsRule) && !IsRaw(v, line);
        const bool have = v(SCI_EOLANNOTATIONGETTEXT, line) > 0;
        if (want == have) continue;
        if (!want) {
            v(SCI_EOLANNOTATIONSETTEXT, line, 0);
            continue;
        }
        if (rule.empty()) {
            const std::string unit =
                text::Encode(g_options.theme.Glyph("horizontalRule"), g_options.theme.Fallback("horizontalRule"), v.CodePage());
            if (unit.empty()) return;
            RECT rc{};
            GetClientRect(v.hwnd, &rc);
            const auto width = std::max<sptr_t>(1, v(SCI_TEXTWIDTH, markdown::Rule, reinterpret_cast<sptr_t>(unit.c_str())));
            const auto count = std::clamp<sptr_t>((rc.right - rc.left) * 8 / 10 / width, 10, 300);
            for (sptr_t i = 0; i < count; ++i) rule += unit;
        }
        v(SCI_EOLANNOTATIONSETTEXT, line, reinterpret_cast<sptr_t>(rule.c_str()));
        v(SCI_EOLANNOTATIONSETSTYLE, line, markdown::Rule);
    }
}

}  // namespace view::rule

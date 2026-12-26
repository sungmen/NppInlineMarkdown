// SPDX-License-Identifier: GPL-3.0-or-later
// Lines of HTML blocks. Their Markdown marks are left as they are, and only tags and comments are dimmed.
#include <algorithm>

#include "html.h"
#include "markdown_internal.h"

namespace markdown {
namespace {

// What is still open at the end of a line
enum Open { Nothing, InComment, InTag, InDoubleQuotes, InSingleQuotes, InInstruction, InCData, InDeclaration };

std::string_view CloserOf(int open) {
    switch (open) {
    case InComment: return "-->";
    case InInstruction: return "?>";
    case InCData: return "]]>";
    case InDeclaration: return ">";
    default: return {};
    }
}

int OpenAt(std::string_view s) {
    const auto closer = html::Closer(s);
    for (const int open : {InComment, InInstruction, InCData, InDeclaration})
        if (!closer.empty() && closer == CloserOf(open)) return open;
    const auto letter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
    const Pos name = s.size() > 1 && s[1] == '/' ? 2 : 1;
    return name < s.size() && letter(s[name]) ? InTag : Nothing;
}

}  // namespace

int StyleHtml(Line& line, std::string_view s, Pos b, Pos e, int above) {
    const auto rest = s.substr(b, e - b);
    const bool starts = !above;
    const int kind = starts ? html::BlockStart(rest) : above & HtmlKindMask;
    if (!kind) return 0;
    int open = starts ? 0 : above >> HtmlOpenShift;
    if (kind == html::Script) {
        line.Fill(b, e, Dim);  // neither scripts nor style sheets are text
    } else {
        for (Pos p = b; p < e;) {
            const Pos from = p;
            if (!open) {
                p = std::min(s.find('<', p), e);
                if (p == e) break;
                open = OpenAt(s.substr(p, e - p));
                if (!open) {
                    ++p;
                    continue;
                }
                // The closing mark of a comment can share the '--' of the opening mark: <!-->
                const Pos skipped = open == InTag ? 1 : 2;
                line.Fill(p, p + skipped, Dim);
                p += skipped;
                continue;
            }
            if (const auto closer = CloserOf(open); !closer.empty()) {
                const Pos close = s.substr(0, e).find(closer, p);
                p = close == npos ? e : close + closer.size();
                if (close != npos) open = Nothing;
            } else {
                for (; p < e && open; ++p) {
                    const char c = s[p];
                    if (open == InTag) open = c == '"' ? InDoubleQuotes : c == '\'' ? InSingleQuotes : c == '>' ? Nothing : InTag;
                    else if (c == (open == InDoubleQuotes ? '"' : '\'')) open = InTag;
                }
            }
            line.Fill(from, p, Dim);
        }
    }
    return html::BlockEnds(static_cast<html::Block>(kind), rest) ? 0 : kind | open << HtmlOpenShift;
}

}  // namespace markdown

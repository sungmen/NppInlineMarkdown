// SPDX-License-Identifier: GPL-3.0-or-later
// Images that are alone on a line
#include "markdown_internal.h"

namespace markdown {

ImageLine ImageAlone(const Source& source, int line, const References& references) {
    const std::string text = source.line(line);
    if (text.find("![") == npos) return {};
    Body body;
    std::string styles;
    StyleBlock(text, line, line ? source.state(line - 1) : 0, false, styles, line + 1 < source.count ? source.line(line + 1) : "", references, body);
    if (!body.text || HeadingLevel(source.state(line))) return {};
    const auto s = std::string_view(text).substr(body.begin, body.end - body.begin);
    const Pos begin = s.find_first_not_of(" \t");
    if (begin == npos) return {};
    const Pos end = s.find_last_not_of(" \t\r\n") + 1;
    Links links;
    styles.assign(s.size(), static_cast<char>(Text));
    Line(s, false, styles, references, &links).Inline(0, s.size());
    for (const LinkSpan& image : links) {
        if (image.kind != LinkSpan::Address || s.substr(image.begin, 2) != "![") continue;
        const bool alone = image.begin == begin && image.end == end;
        bool linked = false;
        for (const LinkSpan& link : links)
            linked = linked || (link.begin == begin && link.end == end && s[begin] == '[' && image.begin == begin + 1 && s.substr(image.end, 1) == "]");
        if (alone || linked) return {static_cast<int>(body.begin + begin), PlainAddress(image.address, references.unicode)};
    }
    return {};
}

}  // namespace markdown

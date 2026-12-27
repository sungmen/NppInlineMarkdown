// SPDX-License-Identifier: GPL-3.0-or-later
#include "markdown/fence.h"

#include "common/ascii.h"
#include "markdown/block.h"

namespace markdown::fence {
namespace {

constexpr int kMaxLines = 2000;

struct Fence {
    enum Part { None, Opens, Inside, Closes } part = None;
    std::string text, styles;
};

// The fence that this line is, if it is one
Fence FenceAt(const Source& source, int number) {
    Fence f;
    const int above = number ? source.state(number - 1) : 0, state = source.state(number);
    if (!InCode(state) && !InCode(above)) return f;
    f.text = source.line(number);
    block::Body body;
    block::StyleBlock(f.text, number, above, false, f.styles, {}, {}, body);
    const bool mark = f.styles.find(static_cast<char>(CodeHidden)) != npos;
    f.part = InCode(state) ? mark ? Fence::Opens : Fence::Inside : mark ? Fence::Closes : Fence::None;
    return f;
}

}  // namespace

CodeBlock FindCodeBlock(const Source& source, int line) {
    CodeBlock block;
    int first = line;
    Fence fence = FenceAt(source, first);
    if (fence.part == Fence::None) return block;
    while (fence.part != Fence::Opens) {
        if (first == 0 || line - first > kMaxLines) return block;
        fence = FenceAt(source, --first);
    }
    // Lines in it can be indented as far as its mark, counted from the quote it is in.
    const Pos mark = fence.styles.find(static_cast<char>(CodeHidden));
    const Pos quote = fence.text.rfind('>', mark);
    const Pos indent = quote == npos ? mark : mark - quote - 1;
    const Pos info = fence.styles.rfind(static_cast<char>(CodeHidden)) + 1;
    const Pos name = fence.text.find_first_not_of(" \t", info), end = fence.text.find_first_of(" \t,\r\n", name);
    if (name != npos) block.language = common::ascii::Lower(std::string_view(fence.text).substr(name, end == npos ? npos : end - name));

    int last = first;
    while (last + 1 < source.count) {
        if (last - first > kMaxLines) return {};
        const Fence next = FenceAt(source, last + 1);
        if (next.part != Fence::Inside && next.part != Fence::Closes) break;
        ++last;
        block.closed = next.part == Fence::Closes;
        if (block.closed) break;
        Pos begin = next.styles.find(static_cast<char>(Code));
        for (Pos i = 0; i < indent && begin < next.text.size() && next.text[begin] == ' '; ++i) ++begin;
        if (begin != npos) block.text += next.text.substr(begin);
    }
    block.first = first;
    block.column = static_cast<int>(mark);
    block.last = last;
    return block;
}

std::pair<int, int> CodeBlockLines(const Source& source, int line) {
    const auto closes = [&](int l) { return l > 0 && l < source.count && InCode(source.state(l - 1)) && !InCode(source.state(l)) && FenceAt(source, l).part == Fence::Closes; };
    if (closes(line)) --line;
    // All lines of a block but the closing one have the same state, except for what is known of the quote around it.
    const auto stateOf = [&](int l) { return static_cast<int>(static_cast<unsigned>(source.state(l)) & ~(7u << OutermostShift)); };
    const int state = stateOf(line);
    if (!InCode(state)) return {-1, -1};
    int first = line, last = line;
    while (first > 0 && stateOf(first - 1) == state) --first;
    while (last + 1 < source.count && stateOf(last + 1) == state) ++last;
    return {first, closes(last + 1) ? last + 1 : last};
}

}  // namespace markdown::fence

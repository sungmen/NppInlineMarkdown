// SPDX-License-Identifier: GPL-3.0-or-later
#include "overlay/heading.h"

#include <algorithm>
#include <string>
#include <utility>

#include "editor/space.h"
#include "markdown/markdown.h"
#include "markdown/paragraph.h"
#include "markdown/table.h"
#include "overlay/selection.h"

namespace overlay::heading {

text::Ink Headings::InkOf(int level) const {
    constexpr wchar_t sample[] = L"제힣lg";  // characters that reach far up and down
    const auto layout = text::MakeLayout(canvas_, sample);
    if (!layout) return {0, static_cast<float>(canvas_.lineHeight)};
    text::SetFont(canvas_, layout.Get(), markdown::Heading1 + level - 1, false, {0, 4});
    text::SetLines(canvas_, layout.Get());
    return text::MeasureInk(layout.Get());
}

bool Headings::NeedsSpace(int level) const {
    const text::Ink ink = InkOf(level);
    // Make no space for a small overflow. Place shrinks the text to fit in one line.
    // This must be less than the default step between levels (15), or the order of the levels would be reversed.
    constexpr int kShrink = 8;
    return (ink.bottom - ink.top) * static_cast<float>(Percent(level) - kShrink) / 100 > static_cast<float>(canvas_.lineHeight);
}

// Empty if there is nothing to draw. edited: whether the caret is in the line. Then the spaces around the text count too.
text::Content Headings::Build(Sci_Position line, const markdown::Reveal& reveal, bool edited) const {
    const std::string text = canvas_.LineText(line);
    std::string styles;
    const markdown::Source source = canvas_.Source();
    markdown::paragraph::StyleLines(source, static_cast<int>(line), static_cast<int>(line), [&](int l) { return l == line ? reveal : markdown::Reveal(); },
                                    *canvas_.references, [&](int l, const std::string& result, int) { if (l == line) styles = result; });
    if (styles.size() != text.size()) return {};
    markdown::table::Cell range;
    range.begin = edited ? 0 : std::min(text.find_first_not_of(" \t"), text.size());
    range.end = text.find_last_not_of(edited ? "\r\n" : " \t\r\n") + 1;
    if (range.begin >= range.end) return {};
    return text::Build(canvas_, text, range, styles.substr(range.begin), false, false);
}

// Sets the size of the text, and where it and its band are. left: where the text starts
void Headings::Place(Drawn& h, int level, int left, bool spaced) const {
    // The horizontal scroll range follows the original text width, so enlarge a long heading only as far as it fits the window.
    const int room = canvas_.size.cx - canvas_.stroke - (left + static_cast<int>(canvas_(SCI_GETXOFFSET)));
    const float scale = static_cast<float>(Percent(level)) / 100;
    h.at.scale = std::max(1.f, std::min(scale, static_cast<float>(room) / static_cast<float>(h.text.width)));
    h.at.x = static_cast<float>(left);
    h.at.y = static_cast<float>(h.top);
    const auto height = static_cast<float>(canvas_.lineHeight);
    if (spaced) {
        // Center the band in the two lines, and the text in the band.
        const text::Ink ink = InkOf(level);
        const float used = (ink.bottom - ink.top) * h.at.scale;
        const int space = h.bottom - h.top;
        const int band = std::min(space, static_cast<int>(std::max(height * h.at.scale, used) + 0.5f));
        h.bandTop = h.top + (space - band) / 2;
        h.bandBottom = h.bandTop + band;
        h.at.y += (static_cast<float>(space) - used) / 2 - ink.top * h.at.scale;
    } else {
        // Enlarge only as far as the text is not cut off within one line, and center it.
        const text::Ink ink = text::MeasureInk(h.text.layout.Get());
        const float used = ink.bottom - ink.top;
        if (used > 0) h.at.scale = std::max(1.f, std::min(h.at.scale, height / used));
        h.at.y += (height - used * h.at.scale) / 2 - ink.top * h.at.scale;
        h.bandTop = h.top;
        h.bandBottom = h.bottom;
    }
}

// Draws large within two lines if there is space below, otherwise within one. Leaves headings split by word wrap alone.
bool Headings::Layout(Sci_Position line) {
    const int level = markdown::HeadingLevel(canvas_.LineState(line));
    if (!level || !IsLarge(level)) return false;
    size_t from = 0, to = 0;
    const bool edited = selection::IsInside(canvas_, line, from, to);
    if ((!edited && selection::Touches(canvas_, line, line)) || !canvas_(SCI_GETLINEVISIBLE, line) || canvas_(SCI_WRAPCOUNT, line) != 1 ||
        !canvas_(SCI_ANNOTATIONGETVISIBLE))
        return false;
    Drawn h;
    h.text = Build(line, edited && canvas_.reveal ? markdown::Reveal(from, to) : markdown::Reveal(), edited);
    if (!h.text.layout || h.text.width <= 0) return false;

    const bool spaced = editor::space::Rows(canvas_, line) == 1;
    const Sci_Position begin = canvas_(SCI_POSITIONFROMLINE, line), start = begin + static_cast<Sci_Position>(h.text.source.begin);
    h.line = line;
    h.edited = edited;
    h.folded = !canvas_(SCI_GETFOLDEXPANDED, line);
    h.top = static_cast<int>(canvas_(SCI_POINTYFROMPOSITION, 0, start));
    h.bottom = h.top + (spaced ? 2 : 1) * canvas_.lineHeight;
    h.back = static_cast<COLORREF>(canvas_(SCI_STYLEGETBACK, static_cast<uptr_t>(markdown::Heading1 + level - 1)));
    Place(h, level, static_cast<int>(canvas_(SCI_POINTXFROMPOSITION, 0, start)), spaced);
    if (edited) caret_.Place(h.text, h.at, static_cast<size_t>(canvas_(SCI_GETCURRENTPOS) - begin));
    drawn_.push_back(std::move(h));
    return true;
}

void Headings::Draw() {
    for (const Drawn& h : drawn_) Draw(h);
}

void Headings::Draw(const Drawn& h) {
    canvas_.Cover(h.top, h.bottom, canvas_.clipLeft);
    const D2D1_RECT_F area = D2D1::RectF(static_cast<float>(canvas_.clipLeft), static_cast<float>(h.top),
                                         static_cast<float>(canvas_.size.cx), static_cast<float>(h.bottom));
    const auto back = static_cast<COLORREF>(canvas_(SCI_STYLEGETBACK, STYLE_DEFAULT));
    canvas_.Fill(area.left, area.top, area.right, area.bottom, h.edited ? selection::LineBack(canvas_) : back);
    // Match the height of the band to the text size so that the levels look different.
    if (!h.edited || h.back != back) canvas_.Fill(area.left, static_cast<float>(h.bandTop), area.right, static_cast<float>(h.bandBottom), h.back);
    text::Draw(canvas_, h.text, h.at, area, h.back, h.edited ? canvas_(SCI_POSITIONFROMLINE, static_cast<uptr_t>(h.line)) : -1);
    if (const auto frame = static_cast<float>(canvas_(SCI_GETCARETLINEFRAME)); h.edited && frame > 0 && selection::MarksLine(canvas_)) {
        const auto color = static_cast<COLORREF>(canvas_(SCI_GETCARETLINEBACK)) & 0xFFFFFF;
        canvas_.Fill(area.left, area.top, area.right, area.top + frame, color);
        canvas_.Fill(area.left, area.bottom - frame, area.right, area.bottom, color);
        canvas_.Fill(area.left, area.top, area.left + frame, area.bottom, color);
        canvas_.Fill(area.right - frame, area.top, area.right, area.bottom, color);
    }
    // The editor's own line below a folded heading is covered, so draw it here.
    if (h.folded) {
        const auto color = canvas_(SCI_GETELEMENTISSET, SC_ELEMENT_FOLD_LINE) ? canvas_(SCI_GETELEMENTCOLOUR, SC_ELEMENT_FOLD_LINE)
                                                                              : canvas_(SCI_STYLEGETFORE, STYLE_DEFAULT);
        canvas_.Fill(area.left, area.bottom - 1, area.right, area.bottom, static_cast<COLORREF>(color) & 0xFFFFFF);
    }
}

bool Headings::HitTest(POINT pt, Sci_Position& pos, Sci_Position& on) const {
    for (const Drawn& h : drawn_) {
        if (pt.y < h.top || pt.y >= h.bottom) continue;
        const Sci_Position start = canvas_(SCI_POSITIONFROMLINE, h.line);
        pos = start + text::PositionAt(h.text, h.at, pt, on);
        if (on >= 0) on += start;
        return true;
    }
    return false;
}

}  // namespace overlay::heading

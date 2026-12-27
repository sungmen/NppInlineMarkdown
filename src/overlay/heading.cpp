// SPDX-License-Identifier: GPL-3.0-or-later
// Headings in the overlay: drawn large, also using the space made below the heading.
#include <algorithm>
#include <string_view>

#include "editor/space.h"
#include "markdown/markdown.h"
#include "markdown/paragraph.h"
#include "markdown/table.h"
#include "overlay/overlay.h"

namespace overlay {

Overlay::Ink Overlay::HeadingInk(int level) const {
    constexpr wchar_t sample[] = L"제힣lg";  // characters that reach far up and down
    const auto layout = MakeLayout(sample);
    if (!layout) return {0, static_cast<float>(lineHeight_)};
    SetFont(layout.Get(), markdown::Heading1 + level - 1, false, {0, 4});
    layout->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM, static_cast<float>(lineHeight_), baseline_);
    return MeasureInk(layout.Get());
}

bool Overlay::NeedsHeadingSpace(int level) {
    const int percent = headingScales_[static_cast<size_t>(level - 1)];
    if (percent <= 100) return false;
    if (!Prepare()) return true;
    const Ink ink = HeadingInk(level);
    // Make no space for a small overflow. LayoutHeading shrinks the text to fit in one line.
    // This must be less than the default step between levels (15), or the order of the levels would be reversed.
    constexpr int kShrink = 8;
    return (ink.bottom - ink.top) * static_cast<float>(percent - kShrink) / 100 > static_cast<float>(lineHeight_);
}

// Empty if there is nothing to draw. edited: whether the caret is in the line. Then the spaces around the text count too.
Overlay::CellText Overlay::BuildHeading(Sci_Position line, const markdown::Reveal& reveal, bool edited) const {
    const std::string text = editor_.LineText(line);
    std::string styles;
    const markdown::Source source{static_cast<int>(editor_(SCI_GETLINECOUNT)), [&](int l) { return editor_.LineText(l); },
                                  [&](int l) { return editor_.LineState(l); }};
    markdown::paragraph::StyleLines(source, static_cast<int>(line), static_cast<int>(line), [&](int l) { return l == line ? reveal : markdown::Reveal(); },
                                    *references_, [&](int l, const std::string& result, int) { if (l == line) styles = result; });
    if (styles.size() != text.size()) return {};
    markdown::table::Cell range;
    range.begin = edited ? 0 : std::min(text.find_first_not_of(" \t"), text.size());
    range.end = text.find_last_not_of(edited ? "\r\n" : " \t\r\n") + 1;
    if (range.begin >= range.end) return {};
    return BuildText(text, range, styles.substr(range.begin), false, false);
}

// Sets the size of the text, and where it and its band are. left: where the text starts
void Overlay::PlaceHeading(DrawnHeading& h, int level, int left, bool spaced) const {
    // The horizontal scroll range follows the original text width, so enlarge a long heading only as far as it fits the window.
    const int room = size_.cx - stroke_ - (left + static_cast<int>(editor_(SCI_GETXOFFSET)));
    const float scale = static_cast<float>(headingScales_[static_cast<size_t>(level - 1)]) / 100;
    h.at.scale = std::max(1.f, std::min(scale, static_cast<float>(room) / static_cast<float>(h.text.width)));
    h.at.x = static_cast<float>(left);
    h.at.y = static_cast<float>(h.top);
    const auto height = static_cast<float>(lineHeight_);
    if (spaced) {
        // Center the band in the two lines, and the text in the band.
        const Ink ink = HeadingInk(level);
        const float used = (ink.bottom - ink.top) * h.at.scale;
        const int space = h.bottom - h.top;
        const int band = std::min(space, static_cast<int>(std::max(height * h.at.scale, used) + 0.5f));
        h.bandTop = h.top + (space - band) / 2;
        h.bandBottom = h.bandTop + band;
        h.at.y += (static_cast<float>(space) - used) / 2 - ink.top * h.at.scale;
    } else {
        // Enlarge only as far as the text is not cut off within one line, and center it.
        const Ink ink = MeasureInk(h.text.layout.Get());
        const float used = ink.bottom - ink.top;
        if (used > 0) h.at.scale = std::max(1.f, std::min(h.at.scale, height / used));
        h.at.y += (height - used * h.at.scale) / 2 - ink.top * h.at.scale;
        h.bandTop = h.top;
        h.bandBottom = h.bottom;
    }
}

// Draws large within two lines if there is space below, otherwise within one. Leaves headings split by word wrap alone.
bool Overlay::LayoutHeading(Sci_Position line) {
    const int level = markdown::HeadingLevel(editor_.LineState(line));
    if (!level || headingScales_[static_cast<size_t>(level - 1)] <= 100) return false;
    size_t from = 0, to = 0;
    const bool edited = IsEdited(line, from, to);
    if ((!edited && IsSource(line)) || !editor_(SCI_GETLINEVISIBLE, line) || editor_(SCI_WRAPCOUNT, line) != 1 ||
        !editor_(SCI_ANNOTATIONGETVISIBLE))
        return false;
    DrawnHeading h;
    h.text = BuildHeading(line, edited && reveal_ ? markdown::Reveal(from, to) : markdown::Reveal(), edited);
    if (!h.text.layout || h.text.width <= 0) return false;

    const bool spaced = editor::space::Rows(editor_, line) == 1;
    const Sci_Position begin = editor_(SCI_POSITIONFROMLINE, line), start = begin + static_cast<Sci_Position>(h.text.source.begin);
    h.line = line;
    h.edited = edited;
    h.folded = !editor_(SCI_GETFOLDEXPANDED, line);
    h.top = static_cast<int>(editor_(SCI_POINTYFROMPOSITION, 0, start));
    h.bottom = h.top + (spaced ? 2 : 1) * lineHeight_;
    h.back = static_cast<COLORREF>(editor_(SCI_STYLEGETBACK, static_cast<uptr_t>(markdown::Heading1 + level - 1)));
    PlaceHeading(h, level, static_cast<int>(editor_(SCI_POINTXFROMPOSITION, 0, start)), spaced);
    if (edited) LayoutCaret(h.text, h.at, static_cast<size_t>(editor_(SCI_GETCURRENTPOS) - begin));
    headings_.push_back(std::move(h));
    return true;
}

void Overlay::DrawHeading(const DrawnHeading& h) {
    const D2D1_RECT_F area = D2D1::RectF(static_cast<float>(clipLeft_), static_cast<float>(h.top),
                                         static_cast<float>(size_.cx), static_cast<float>(h.bottom));
    const auto back = static_cast<COLORREF>(editor_(SCI_STYLEGETBACK, STYLE_DEFAULT));
    Fill(area.left, area.top, area.right, area.bottom, h.edited ? LineBack() : back);
    // Match the height of the band to the text size so that the levels look different.
    if (!h.edited || h.back != back) Fill(area.left, static_cast<float>(h.bandTop), area.right, static_cast<float>(h.bandBottom), h.back);
    DrawContent(h.text, h.at, area, h.back, h.edited ? editor_(SCI_POSITIONFROMLINE, static_cast<uptr_t>(h.line)) : -1);
    if (const auto frame = static_cast<float>(editor_(SCI_GETCARETLINEFRAME)); h.edited && frame > 0 && editor_(SCI_GETCARETLINEVISIBLE) && (HasFocus() || editor_(SCI_GETCARETLINEVISIBLEALWAYS))) {
        const auto color = static_cast<COLORREF>(editor_(SCI_GETCARETLINEBACK)) & 0xFFFFFF;
        Fill(area.left, area.top, area.right, area.top + frame, color);
        Fill(area.left, area.bottom - frame, area.right, area.bottom, color);
        Fill(area.left, area.top, area.left + frame, area.bottom, color);
        Fill(area.right - frame, area.top, area.right, area.bottom, color);
    }
    // The editor's own line below a folded heading is covered, so draw it here.
    if (h.folded) {
        const auto color = editor_(SCI_GETELEMENTISSET, SC_ELEMENT_FOLD_LINE) ? editor_(SCI_GETELEMENTCOLOUR, SC_ELEMENT_FOLD_LINE)
                                                                          : editor_(SCI_STYLEGETFORE, STYLE_DEFAULT);
        Fill(area.left, area.bottom - 1, area.right, area.bottom, static_cast<COLORREF>(color) & 0xFFFFFF);
    }
}

bool Overlay::HitHeading(POINT pt, Sci_Position& pos, Sci_Position& on) const {
    for (const DrawnHeading& h : headings_) {
        if (pt.y < h.top || pt.y >= h.bottom) continue;
        const Sci_Position start = editor_(SCI_POSITIONFROMLINE, h.line);
        pos = start + PositionAt(h.text, h.at, pt, on);
        if (on >= 0) on += start;
        return true;
    }
    return false;
}

}  // namespace overlay

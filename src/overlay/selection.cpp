// SPDX-License-Identifier: GPL-3.0-or-later
#include "overlay/selection.h"

#include <algorithm>

namespace overlay::selection {

bool Touches(const editor::Editor& e, Sci_Position first, Sci_Position last) {
    const Sci_Position caret = e(SCI_LINEFROMPOSITION, e(SCI_GETCURRENTPOS));
    if (caret >= first && caret <= last) return true;
    const Sci_Position begin = e(SCI_POSITIONFROMLINE, first), end = e(SCI_GETLINEENDPOSITION, last);
    const auto count = e(SCI_GETSELECTIONS);
    for (sptr_t i = 0; i < count; ++i) {
        const Sci_Position from = e(SCI_GETSELECTIONNSTART, i), to = e(SCI_GETSELECTIONNEND, i);
        if (from == to ? from >= begin && from <= end : from <= end && to > begin) return true;
    }
    return false;
}

bool IsInside(const editor::Editor& e, Sci_Position line, size_t& from, size_t& to) {
    if (e(SCI_GETSELECTIONS) != 1) return false;
    const Sci_Position start = e(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line)), end = e(SCI_GETLINEENDPOSITION, static_cast<uptr_t>(line));
    const Sci_Position first = e(SCI_GETSELECTIONSTART), last = e(SCI_GETSELECTIONEND);
    if (first < start || last > end) return false;
    from = static_cast<size_t>(first - start);
    to = static_cast<size_t>(last - start);
    return true;
}

bool HasFocus(const editor::Editor& e) { return e(SCI_GETFOCUS) != 0; }

bool MarksLine(const editor::Editor& e) { return e(SCI_GETCARETLINEVISIBLE) && (HasFocus(e) || e(SCI_GETCARETLINEVISIBLEALWAYS)); }

COLORREF LineBack(const editor::Editor& e) {
    const bool filled = MarksLine(e) && !e(SCI_GETCARETLINEFRAME);
    return static_cast<COLORREF>(filled ? e(SCI_GETCARETLINEBACK) : e(SCI_STYLEGETBACK, STYLE_DEFAULT)) & 0xFFFFFF;
}

void Draw(canvas::Canvas& canvas, const text::Content& content, Sci_Position start) {
    const Sci_Position from = canvas(SCI_GETSELECTIONSTART) - start, to = canvas(SCI_GETSELECTIONEND) - start;
    if (from == to || to <= 0) return;
    const auto index = [&](Sci_Position column) {
        return static_cast<UINT32>(std::lower_bound(content.src.begin(), content.src.end(), static_cast<size_t>(std::max<Sci_Position>(column, 0))) - content.src.begin());
    };
    const UINT32 begin = index(from), length = index(to) - begin;
    if (!length) return;
    const bool focus = HasFocus(canvas);
    const auto element = [&](int active, int inactive) { return !focus && canvas(SCI_GETELEMENTISSET, static_cast<uptr_t>(inactive)) ? inactive : active; };
    const auto back = static_cast<DWORD>(canvas(SCI_GETELEMENTCOLOUR, static_cast<uptr_t>(element(SC_ELEMENT_SELECTION_BACK, SC_ELEMENT_SELECTION_INACTIVE_BACK))));
    DWRITE_HIT_TEST_METRICS boxes[32];
    UINT32 count = 0;
    if (SUCCEEDED(content.layout->HitTestTextRange(begin, length, 0, 0, boxes, 32, &count))) {
        canvas.brush->SetOpacity(canvas(SCI_GETSELECTIONLAYER) ? static_cast<float>(back >> 24) / 255 : 1);
        for (UINT32 i = 0; i < count; ++i) canvas.Fill(boxes[i].left, boxes[i].top, boxes[i].left + boxes[i].width, boxes[i].top + boxes[i].height, back & 0xFFFFFF);
        canvas.brush->SetOpacity(1);
    }
    const int text = element(SC_ELEMENT_SELECTION_TEXT, SC_ELEMENT_SELECTION_INACTIVE_TEXT);
    if (!canvas(SCI_GETELEMENTISSET, static_cast<uptr_t>(text))) return;
    canvas::ComPtr<ID2D1SolidColorBrush> brush;
    canvas.target->CreateSolidColorBrush(canvas::Color(static_cast<COLORREF>(canvas(SCI_GETELEMENTCOLOUR, static_cast<uptr_t>(text))) & 0xFFFFFF), &brush);
    content.layout->SetDrawingEffect(brush.Get(), {begin, length});
}

}  // namespace overlay::selection

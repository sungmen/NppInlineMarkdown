// SPDX-License-Identifier: GPL-3.0-or-later
// The caret and the selected text in the lines that the overlay draws, where the caret of the editor is covered or in another place.
#include <windows.h>
#include <imm.h>

#include <algorithm>

#include "markdown/markdown.h"
#include "overlay/color.h"
#include "overlay/overlay.h"

namespace overlay {

bool Overlay::IsEdited(Sci_Position line, size_t& from, size_t& to) const {
    if (editor_(SCI_GETSELECTIONS) != 1) return false;
    const Sci_Position start = editor_(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line)), end = editor_(SCI_GETLINEENDPOSITION, static_cast<uptr_t>(line));
    const Sci_Position first = editor_(SCI_GETSELECTIONSTART), last = editor_(SCI_GETSELECTIONEND);
    if (first < start || last > end) return false;
    from = static_cast<size_t>(first - start);
    to = static_cast<size_t>(last - start);
    return true;
}

bool Overlay::HasFocus() const { return editor_(SCI_GETFOCUS) != 0; }

COLORREF Overlay::LineBack() const {
    const bool shown = editor_(SCI_GETCARETLINEVISIBLE) && !editor_(SCI_GETCARETLINEFRAME) && (HasFocus() || editor_(SCI_GETCARETLINEVISIBLEALWAYS));
    return static_cast<COLORREF>(shown ? editor_(SCI_GETCARETLINEBACK) : editor_(SCI_STYLEGETBACK, STYLE_DEFAULT)) & 0xFFFFFF;
}

void Overlay::LayoutCaret(const CellText& cell, const Placement& at, size_t column) {
    DrawnCaret caret{at.x, at.y, 0, static_cast<float>(lineHeight_) * at.scale};
    if (cell.layout && !cell.src.empty()) {
        const auto i = static_cast<UINT32>(std::lower_bound(cell.src.begin(), cell.src.end(), column) - cell.src.begin());
        const bool after = i == cell.src.size();
        float x = 0, y = 0;
        DWRITE_HIT_TEST_METRICS m{};
        if (SUCCEEDED(cell.layout->HitTestTextPosition(after ? i - 1 : i, after, &x, &y, &m))) {
            caret.left += x * at.scale;
            caret.top += y * at.scale;
            if (!after) caret.next = m.width * at.scale;
        }
    }
    caret_ = caret;
}

void Overlay::DrawSelected(const CellText& cell, Sci_Position start) {
    const Sci_Position from = editor_(SCI_GETSELECTIONSTART) - start, to = editor_(SCI_GETSELECTIONEND) - start;
    if (from == to || to <= 0) return;
    const auto index = [&](Sci_Position column) {
        return static_cast<UINT32>(std::lower_bound(cell.src.begin(), cell.src.end(), static_cast<size_t>(std::max<Sci_Position>(column, 0))) - cell.src.begin());
    };
    const UINT32 begin = index(from), length = index(to) - begin;
    if (!length) return;
    const bool focus = HasFocus();
    const auto element = [&](int active, int inactive) { return !focus && editor_(SCI_GETELEMENTISSET, static_cast<uptr_t>(inactive)) ? inactive : active; };
    const auto back = static_cast<DWORD>(editor_(SCI_GETELEMENTCOLOUR, static_cast<uptr_t>(element(SC_ELEMENT_SELECTION_BACK, SC_ELEMENT_SELECTION_INACTIVE_BACK))));
    DWRITE_HIT_TEST_METRICS boxes[32];
    UINT32 count = 0;
    if (SUCCEEDED(cell.layout->HitTestTextRange(begin, length, 0, 0, boxes, 32, &count))) {
        brush_->SetOpacity(editor_(SCI_GETSELECTIONLAYER) ? static_cast<float>(back >> 24) / 255 : 1);
        for (UINT32 i = 0; i < count; ++i) Fill(boxes[i].left, boxes[i].top, boxes[i].left + boxes[i].width, boxes[i].top + boxes[i].height, back & 0xFFFFFF);
        brush_->SetOpacity(1);
    }
    const int text = element(SC_ELEMENT_SELECTION_TEXT, SC_ELEMENT_SELECTION_INACTIVE_TEXT);
    if (!editor_(SCI_GETELEMENTISSET, static_cast<uptr_t>(text))) return;
    ComPtr<ID2D1SolidColorBrush> brush;
    target_->CreateSolidColorBrush(Color(static_cast<COLORREF>(editor_(SCI_GETELEMENTCOLOUR, static_cast<uptr_t>(text))) & 0xFFFFFF), &brush);
    cell.layout->SetDrawingEffect(brush.Get(), {begin, length});
}

// Text that an input method is still composing, such as a Korean syllable, is in the document already.
bool Overlay::IsComposing() const {
    const auto caret = static_cast<sptr_t>(editor_(SCI_GETCURRENTPOS));
    for (int i = INDICATOR_IME; i <= INDICATOR_IME_MAX; ++i)
        if (editor_(SCI_INDICATORVALUEAT, static_cast<uptr_t>(i), caret)) return true;
    return false;
}

void Overlay::DrawCaret() {
    if (!caret_ || !caretOn_ || !HasFocus()) return;
    const auto style = static_cast<int>(editor_(SCI_GETCARETSTYLE));
    const bool typesOver = editor_(SCI_GETOVERTYPE) != 0, composing = IsComposing();
    if (!(style & CARETSTYLE_INS_MASK) && !typesOver) return;
    const float width = static_cast<float>(std::max<sptr_t>(1, editor_(SCI_GETCARETWIDTH))), left = static_cast<float>(static_cast<int>(caret_->left)),
                right = left + std::max(width, caret_->next ? caret_->next : static_cast<float>(pad_)), bottom = caret_->top + caret_->height;
    const auto color = static_cast<COLORREF>(editor_(SCI_GETCARETFORE)) & 0xFFFFFF;
    target_->PushAxisAlignedClip(D2D1::RectF(static_cast<float>(clipLeft_), 0, static_cast<float>(size_.cx), static_cast<float>(size_.cy)), D2D1_ANTIALIAS_MODE_ALIASED);
    if (composing || (typesOver ? (style & CARETSTYLE_OVERSTRIKE_BLOCK) != 0 : (style & CARETSTYLE_INS_MASK) == CARETSTYLE_BLOCK)) {
        brush_->SetOpacity(.4f);  // the character stays readable
        Fill(left, caret_->top, right, bottom, color);
        brush_->SetOpacity(1);
    } else if (typesOver) {
        Fill(left, bottom - 2 * static_cast<float>(stroke_), right, bottom, color);
    } else {
        Fill(left, caret_->top, left + width, bottom, color);
    }
    target_->PopAxisAlignedClip();
}

// Blinks like the caret of the editor. Returns whether the caret has moved.
bool Overlay::UpdateCaret() {
    const Range now{editor_(SCI_GETANCHOR), editor_(SCI_GETCURRENTPOS)};
    const bool moved = now.begin != caretAt_.begin || now.end != caretAt_.end;
    caretAt_ = now;
    if (!caret_ || !HasFocus()) {
        if (blinking_) KillTimer(editor_.hwnd, kCaretTimer);
        blinking_ = false;
        caretOn_ = true;
    } else if (moved || !blinking_) {
        caretOn_ = true;
        const auto period = static_cast<UINT>(editor_(SCI_GETCARETPERIOD));
        blinking_ = period && SetTimer(editor_.hwnd, kCaretTimer, period, nullptr);
    }
    return moved;
}

// The editor scrolls to its own caret, which can be far from where the overlay shows it. Returns whether it has scrolled.
bool Overlay::ScrollToCaret() {
    if (!caret_ || IsMouseBusy() || editor_(SCI_GETWRAPMODE) != SC_WRAP_NONE) return false;
    const int x = static_cast<int>(caret_->left), left = clipLeft_ + 1, right = static_cast<int>(size_.cx) - pad_;
    if (x >= left && x <= right) return false;
    const auto old = editor_(SCI_GETXOFFSET), now = std::max<sptr_t>(0, old + (x < left ? x - left - 4 * pad_ : x - right + 4 * pad_));
    if (now == old) return false;
    editor_(SCI_SETXOFFSET, static_cast<uptr_t>(now));
    return true;
}

// The window with the candidates of an input method, such as for Hanja, belongs next to the caret that is shown.
void Overlay::PlaceInputMethod() const {
    if (!active_ || !caret_) return;
    const HIMC context = ImmGetContext(editor_.hwnd);
    if (!context) return;
    const POINT at{static_cast<LONG>(caret_->left), static_cast<LONG>(caret_->top)};
    const auto height = static_cast<LONG>(caret_->height);
    CANDIDATEFORM candidates{0, CFS_EXCLUDE, at, {at.x, at.y, at.x + static_cast<LONG>(std::max(1.f, caret_->next)), at.y + height}};
    ImmSetCandidateWindow(context, &candidates);
    COMPOSITIONFORM composition{CFS_POINT, at, {}};
    ImmSetCompositionWindow(context, &composition);
    ImmReleaseContext(editor_.hwnd, context);
}

}  // namespace overlay

// SPDX-License-Identifier: GPL-3.0-or-later
#include "overlay/caret.h"

#include <imm.h>

#include <algorithm>

namespace overlay::caret {

void Caret::Place(const text::Content& content, const text::Placement& at, size_t column) {
    Shown caret{at.x, at.y, 0, static_cast<float>(canvas_.lineHeight) * at.scale};
    if (content.layout && !content.src.empty()) {
        const auto i = static_cast<UINT32>(std::lower_bound(content.src.begin(), content.src.end(), column) - content.src.begin());
        const bool after = i == content.src.size();
        float x = 0, y = 0;
        DWRITE_HIT_TEST_METRICS m{};
        if (SUCCEEDED(content.layout->HitTestTextPosition(after ? i - 1 : i, after, &x, &y, &m))) {
            caret.left += x * at.scale;
            caret.top += y * at.scale;
            if (!after) caret.next = m.width * at.scale;
        }
    }
    shown_ = caret;
}

void Caret::Place(int left, int top) { shown_ = Shown{static_cast<float>(left), static_cast<float>(top), 0, static_cast<float>(canvas_.lineHeight)}; }

// Text that an input method is still composing, such as a Korean syllable, is in the document already.
bool Caret::IsComposing() const {
    const auto caret = static_cast<sptr_t>(canvas_(SCI_GETCURRENTPOS));
    for (int i = INDICATOR_IME; i <= INDICATOR_IME_MAX; ++i)
        if (canvas_(SCI_INDICATORVALUEAT, static_cast<uptr_t>(i), caret)) return true;
    return false;
}

void Caret::Draw() {
    if (!shown_ || !on_ || !selection::HasFocus(canvas_)) return;
    const auto style = static_cast<int>(canvas_(SCI_GETCARETSTYLE));
    const bool typesOver = canvas_(SCI_GETOVERTYPE) != 0, composing = IsComposing();
    if (!(style & CARETSTYLE_INS_MASK) && !typesOver) return;
    const float width = static_cast<float>(std::max<sptr_t>(1, canvas_(SCI_GETCARETWIDTH))), left = static_cast<float>(static_cast<int>(shown_->left)),
                right = left + std::max(width, shown_->next ? shown_->next : static_cast<float>(canvas_.pad)), bottom = shown_->top + shown_->height;
    const auto color = static_cast<COLORREF>(canvas_(SCI_GETCARETFORE)) & 0xFFFFFF;
    canvas_.target->PushAxisAlignedClip(D2D1::RectF(static_cast<float>(canvas_.clipLeft), 0, static_cast<float>(canvas_.size.cx), static_cast<float>(canvas_.size.cy)), D2D1_ANTIALIAS_MODE_ALIASED);
    if (composing || (typesOver ? (style & CARETSTYLE_OVERSTRIKE_BLOCK) != 0 : (style & CARETSTYLE_INS_MASK) == CARETSTYLE_BLOCK)) {
        canvas_.brush->SetOpacity(.4f);  // the character stays readable
        canvas_.Fill(left, shown_->top, right, bottom, color);
        canvas_.brush->SetOpacity(1);
    } else if (typesOver) {
        canvas_.Fill(left, bottom - 2 * static_cast<float>(canvas_.stroke), right, bottom, color);
    } else {
        canvas_.Fill(left, shown_->top, left + width, bottom, color);
    }
    canvas_.target->PopAxisAlignedClip();
}

bool Caret::Update() {
    const selection::Range now{canvas_(SCI_GETANCHOR), canvas_(SCI_GETCURRENTPOS)};
    const bool moved = now != at_;
    at_ = now;
    if (!shown_ || !selection::HasFocus(canvas_)) {
        if (blinking_) KillTimer(canvas_.hwnd, kTimer);
        blinking_ = false;
        on_ = true;
    } else if (moved || !blinking_) {
        on_ = true;
        const auto period = static_cast<UINT>(canvas_(SCI_GETCARETPERIOD));
        blinking_ = period && SetTimer(canvas_.hwnd, kTimer, period, nullptr);
    }
    return moved;
}

bool Caret::ScrollTo() {
    if (!shown_ || canvas_(SCI_GETWRAPMODE) != SC_WRAP_NONE) return false;
    const int x = static_cast<int>(shown_->left), left = canvas_.clipLeft + 1, right = static_cast<int>(canvas_.size.cx) - canvas_.pad;
    if (x >= left && x <= right) return false;
    const auto old = canvas_(SCI_GETXOFFSET), now = std::max<sptr_t>(0, old + (x < left ? x - left - 4 * canvas_.pad : x - right + 4 * canvas_.pad));
    if (now == old) return false;
    canvas_(SCI_SETXOFFSET, static_cast<uptr_t>(now));
    return true;
}

void Caret::PlaceInputMethod() const {
    if (!shown_) return;
    const HIMC context = ImmGetContext(canvas_.hwnd);
    if (!context) return;
    const POINT at{static_cast<LONG>(shown_->left), static_cast<LONG>(shown_->top)};
    const auto height = static_cast<LONG>(shown_->height);
    CANDIDATEFORM candidates{0, CFS_EXCLUDE, at, {at.x, at.y, at.x + static_cast<LONG>(std::max(1.f, shown_->next)), at.y + height}};
    ImmSetCandidateWindow(context, &candidates);
    COMPOSITIONFORM composition{CFS_POINT, at, {}};
    ImmSetCompositionWindow(context, &composition);
    ImmReleaseContext(canvas_.hwnd, context);
}

}  // namespace overlay::caret

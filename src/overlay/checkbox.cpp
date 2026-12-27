// SPDX-License-Identifier: GPL-3.0-or-later
// Checkboxes of task lists. They are drawn instead of using a character, so they look the same in any font.
#include <algorithm>

#include "markdown/markdown.h"
#include "overlay/color.h"
#include "overlay/overlay.h"

namespace overlay {

// Follows the styles in the document, so a line shown as source has no checkbox.
void Overlay::LayoutCheckbox(Sci_Position line) {
    if (!editor_(SCI_GETLINEVISIBLE, line)) return;
    const Sci_Position end = editor_(SCI_GETLINEENDPOSITION, line);
    for (Sci_Position pos = editor_(SCI_POSITIONFROMLINE, line); pos < end; ++pos) {
        const int style = static_cast<unsigned char>(editor_(SCI_GETSTYLEAT, pos));
        const bool checked = style == markdown::Checked;
        if (!checked && style != markdown::Unchecked) {
            // Only list marks and quote marks can come before the checkbox.
            const auto c = static_cast<char>(editor_(SCI_GETCHARAT, pos));
            if (std::string_view(" \t>-*+.)0123456789").find(c) == std::string_view::npos) return;
            continue;
        }
        if (!(checked ? drawChecked_ : drawUnchecked_)) return;
        const int size = std::max(6, lineHeight_ * 7 / 10);
        DrawnCheckbox box;
        box.pos = pos;
        box.checked = checked;
        box.left = static_cast<int>(editor_(SCI_POINTXFROMPOSITION, 0, pos));
        box.top = static_cast<int>(editor_(SCI_POINTYFROMPOSITION, 0, pos)) + (lineHeight_ - size + 1) / 2;
        box.size = size;
        box.fore = static_cast<COLORREF>(editor_(SCI_STYLEGETFORE, static_cast<uptr_t>(style)));
        box.back = static_cast<COLORREF>(editor_(SCI_STYLEGETBACK, static_cast<uptr_t>(style)));
        const bool caret = line == editor_(SCI_LINEFROMPOSITION, editor_(SCI_GETCURRENTPOS));
        if (caret && editor_(SCI_GETCARETLINEVISIBLE)) box.back = static_cast<COLORREF>(editor_(SCI_GETCARETLINEBACK)) & 0xFFFFFF;
        checkboxes_.push_back(box);
        return;
    }
}

// Works for checkboxes shown as a character too. Where the source is shown there is none.
Sci_Position Overlay::CheckboxAt(POINT pt) const {
    if (pt.x < clipLeft_) return -1;
    for (const DrawnCheckbox& box : checkboxes_)
        if (pt.x >= box.left && pt.x < box.left + box.size && pt.y >= box.top && pt.y < box.top + box.size) return box.pos;
    Sci_Position pos = editor_(SCI_CHARPOSITIONFROMPOINTCLOSE, static_cast<uptr_t>(pt.x), pt.y);
    if (pos < 0) return -1;
    const auto styleAt = [&](Sci_Position p) { return static_cast<int>(static_cast<unsigned char>(editor_(SCI_GETSTYLEAT, static_cast<uptr_t>(p)))); };
    const int style = styleAt(pos);
    if (style != markdown::Checked && style != markdown::Unchecked) return -1;
    while (pos > 0 && styleAt(pos - 1) == style) --pos;
    return pos;
}

// Changes only the character between the brackets. The new one is inserted first, so that a caret after it stays where it is.
void Overlay::ToggleCheckbox(Sci_Position pos) {
    const auto at = static_cast<uptr_t>(pos + 1);
    const bool checked = static_cast<unsigned char>(editor_(SCI_GETSTYLEAT, static_cast<uptr_t>(pos))) == markdown::Checked;
    if (editor_(SCI_GETREADONLY) || editor_(SCI_GETCHARAT, static_cast<uptr_t>(pos)) != '[') return;
    editor_(SCI_BEGINUNDOACTION);
    editor_(SCI_INSERTTEXT, at, reinterpret_cast<sptr_t>(checked ? " " : "x"));
    editor_(SCI_DELETERANGE, at + 1, 1);
    editor_(SCI_ENDUNDOACTION);
}

void Overlay::DrawCheckbox(const DrawnCheckbox& box) {
    const auto left = static_cast<float>(box.left), top = static_cast<float>(box.top), size = static_cast<float>(box.size);
    Fill(left, top, left + size, top + size, box.back);
    target_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    brush_->SetColor(Color(box.fore));
    const float radius = size / 5;
    if (box.checked) {
        target_->FillRoundedRectangle({{left, top, left + size, top + size}, radius, radius}, brush_.Get());
        brush_->SetColor(Color(static_cast<COLORREF>(editor_(SCI_STYLEGETBACK, STYLE_DEFAULT))));
        const auto at = [&](float x, float y) { return D2D1::Point2F(left + size * x, top + size * y); };
        const float width = std::max(1.2f, size / 7);
        target_->DrawLine(at(.22f, .53f), at(.43f, .73f), brush_.Get(), width);
        target_->DrawLine(at(.40f, .73f), at(.79f, .29f), brush_.Get(), width);
    } else {
        const auto stroke = static_cast<float>(stroke_);
        const float half = stroke / 2;
        target_->DrawRoundedRectangle({{left + half, top + half, left + size - half, top + size - half}, radius, radius}, brush_.Get(), stroke);
    }
    target_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
}

}  // namespace overlay

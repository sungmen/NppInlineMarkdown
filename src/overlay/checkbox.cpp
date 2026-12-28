// SPDX-License-Identifier: GPL-3.0-or-later
#include "overlay/checkbox.h"

#include <algorithm>
#include <string_view>

#include "markdown/markdown.h"

namespace overlay::checkbox {

// Follows the styles in the document, so a line shown as source has no checkbox.
void Checkboxes::Layout(Sci_Position line) {
    if (!canvas_(SCI_GETLINEVISIBLE, line)) return;
    const Sci_Position end = canvas_(SCI_GETLINEENDPOSITION, line);
    for (Sci_Position pos = canvas_(SCI_POSITIONFROMLINE, line); pos < end; ++pos) {
        const int style = static_cast<unsigned char>(canvas_(SCI_GETSTYLEAT, pos));
        const bool checked = style == markdown::Checked;
        if (!checked && style != markdown::Unchecked) {
            // Only list marks and quote marks can come before the checkbox.
            const auto c = static_cast<char>(canvas_(SCI_GETCHARAT, pos));
            if (std::string_view(" \t>-*+.)0123456789").find(c) == std::string_view::npos) return;
            continue;
        }
        if (!(checked ? drawChecked_ : drawUnchecked_)) return;
        const int size = std::max(6, canvas_.lineHeight * 7 / 10);
        Drawn box;
        box.pos = pos;
        box.checked = checked;
        box.left = static_cast<int>(canvas_(SCI_POINTXFROMPOSITION, 0, pos));
        box.top = static_cast<int>(canvas_(SCI_POINTYFROMPOSITION, 0, pos)) + (canvas_.lineHeight - size + 1) / 2;
        box.size = size;
        box.fore = static_cast<COLORREF>(canvas_(SCI_STYLEGETFORE, static_cast<uptr_t>(style)));
        box.back = static_cast<COLORREF>(canvas_(SCI_STYLEGETBACK, static_cast<uptr_t>(style)));
        const bool caret = line == canvas_(SCI_LINEFROMPOSITION, canvas_(SCI_GETCURRENTPOS));
        if (caret && canvas_(SCI_GETCARETLINEVISIBLE)) box.back = static_cast<COLORREF>(canvas_(SCI_GETCARETLINEBACK)) & 0xFFFFFF;
        drawn_.push_back(box);
        return;
    }
}

Sci_Position Checkboxes::At(POINT pt) const {
    if (pt.x < canvas_.clipLeft) return -1;
    for (const Drawn& box : drawn_)
        if (pt.x >= box.left && pt.x < box.left + box.size && pt.y >= box.top && pt.y < box.top + box.size) return box.pos;
    Sci_Position pos = canvas_(SCI_CHARPOSITIONFROMPOINTCLOSE, static_cast<uptr_t>(pt.x), pt.y);
    if (pos < 0) return -1;
    const auto styleAt = [&](Sci_Position p) { return static_cast<int>(static_cast<unsigned char>(canvas_(SCI_GETSTYLEAT, static_cast<uptr_t>(p)))); };
    const int style = styleAt(pos);
    if (style != markdown::Checked && style != markdown::Unchecked) return -1;
    while (pos > 0 && styleAt(pos - 1) == style) --pos;
    return pos;
}

// Changes only the character between the brackets. The new one is inserted first, so that a caret after it stays where it is.
void Checkboxes::Toggle(Sci_Position pos) const {
    const auto at = static_cast<uptr_t>(pos + 1);
    const bool checked = static_cast<unsigned char>(canvas_(SCI_GETSTYLEAT, static_cast<uptr_t>(pos))) == markdown::Checked;
    if (canvas_(SCI_GETREADONLY) || canvas_(SCI_GETCHARAT, static_cast<uptr_t>(pos)) != '[') return;
    canvas_(SCI_BEGINUNDOACTION);
    canvas_(SCI_INSERTTEXT, at, reinterpret_cast<sptr_t>(checked ? " " : "x"));
    canvas_(SCI_DELETERANGE, at + 1, 1);
    canvas_(SCI_ENDUNDOACTION);
}

void Checkboxes::Draw() {
    for (const Drawn& box : drawn_) Draw(box);
}

void Checkboxes::Draw(const Drawn& box) {
    canvas_.CoverBox({box.left, box.top, box.left + box.size, box.top + box.size});
    const auto left = static_cast<float>(box.left), top = static_cast<float>(box.top), size = static_cast<float>(box.size);
    canvas_.Fill(left, top, left + size, top + size, box.back);
    canvas_.target->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    canvas_.brush->SetColor(canvas::Color(box.fore));
    const float radius = size / 5;
    if (box.checked) {
        canvas_.target->FillRoundedRectangle({{left, top, left + size, top + size}, radius, radius}, canvas_.brush.Get());
        canvas_.brush->SetColor(canvas::Color(static_cast<COLORREF>(canvas_(SCI_STYLEGETBACK, STYLE_DEFAULT))));
        const auto at = [&](float x, float y) { return D2D1::Point2F(left + size * x, top + size * y); };
        const float width = std::max(1.2f, size / 7);
        canvas_.target->DrawLine(at(.22f, .53f), at(.43f, .73f), canvas_.brush.Get(), width);
        canvas_.target->DrawLine(at(.40f, .73f), at(.79f, .29f), canvas_.brush.Get(), width);
    } else {
        const auto stroke = static_cast<float>(canvas_.stroke);
        const float half = stroke / 2;
        canvas_.target->DrawRoundedRectangle({{left + half, top + half, left + size - half, top + size - half}, radius, radius}, canvas_.brush.Get(), stroke);
    }
    canvas_.target->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
}

}  // namespace overlay::checkbox

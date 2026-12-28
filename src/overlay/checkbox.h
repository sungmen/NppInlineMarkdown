// SPDX-License-Identifier: GPL-3.0-or-later
// Checkboxes of task lists. They are drawn instead of using a character, so they look the same in any font.
#pragma once
#include <windows.h>

#include <vector>

#include "overlay/canvas.h"

namespace overlay::checkbox {

class Checkboxes {
public:
    explicit Checkboxes(canvas::Canvas& canvas) : canvas_(canvas) {}

    // Which checkboxes to draw. The others are shown as a character by Scintilla.
    void SetDrawn(bool unchecked, bool checked) {
        drawUnchecked_ = unchecked;
        drawChecked_ = checked;
    }

    void Clear() { drawn_.clear(); }
    bool IsEmpty() const { return drawn_.empty(); }
    // Finds out where to draw the checkbox of the line, if it has one.
    void Layout(Sci_Position line);
    // Draws what Layout found.
    void Draw();
    // Position of the '[' of the checkbox at this point, or -1. Also finds those shown as a character.
    Sci_Position At(POINT pt) const;
    // Checks or unchecks the checkbox at this position in the document.
    void Toggle(Sci_Position pos) const;

private:
    struct Drawn {
        Sci_Position pos = 0;
        int left = 0, top = 0, size = 0;
        bool checked = false;
        COLORREF fore = 0, back = 0;
    };
    void Draw(const Drawn& box);

    canvas::Canvas& canvas_;
    bool drawUnchecked_ = false, drawChecked_ = false;
    std::vector<Drawn> drawn_;
};

}  // namespace overlay::checkbox

// SPDX-License-Identifier: GPL-3.0-or-later
// The caret in the lines that the overlay draws, where the caret of the editor is covered or in another place
#pragma once
#include <windows.h>

#include <optional>

#include "overlay/canvas.h"
#include "overlay/selection.h"
#include "overlay/text.h"

namespace overlay::caret {

constexpr UINT_PTR kTimer = 0x4D4C;  // for blinking. A value that does not clash with the numbers Scintilla uses

class Caret {
public:
    explicit Caret(canvas::Canvas& canvas) : canvas_(canvas) {}

    // Leaves the caret to the editor.
    void Clear() { shown_.reset(); }
    // Shows it in this text, at a column of the source line.
    void Place(const text::Content& content, const text::Placement& at, size_t column);
    // Shows it beside a table.
    void Place(int left, int top);
    // x coordinate where it is shown, or 0
    float Left() const { return shown_ ? shown_->left : 0; }
    // Draws it unless it is blinking off.
    void Draw();
    // Starts or stops blinking like the caret of the editor. Returns whether the caret has moved.
    bool Update();
    // Call when the timer ends.
    void Blink() { on_ = !on_; }
    // The editor scrolls to its own caret, which can be far from where the overlay shows it. Returns whether it has scrolled.
    bool ScrollTo();
    // Puts the window with the candidates of an input method, such as for Hanja, next to the caret that is shown.
    void PlaceInputMethod() const;

private:
    struct Shown {
        float left = 0, top = 0;
        float next = 0;                    // width of the character after it, or 0
        float height = 0;
    };
    // Whether an input method is still composing text, such as a Korean syllable, at the caret
    bool IsComposing() const;

    canvas::Canvas& canvas_;
    std::optional<Shown> shown_;           // if the overlay shows it
    selection::Range at_{-1, -1};          // the anchor and the caret when it was last drawn
    bool on_ = true, blinking_ = false;
};

}  // namespace overlay::caret

// SPDX-License-Identifier: GPL-3.0-or-later
// Large headings. They also use the space made below the heading.
#pragma once
#include <windows.h>

#include <array>
#include <vector>

#include "overlay/canvas.h"
#include "overlay/caret.h"
#include "overlay/text.h"

namespace overlay::heading {

class Headings {
public:
    Headings(canvas::Canvas& canvas, caret::Caret& caret) : canvas_(canvas), caret_(caret) {}

    // Text size (%) for each level. At 100, what Scintilla draws is left as it is.
    void SetScales(const std::array<int, 6>& scales) { scales_ = scales; }
    bool IsLarge(int level) const { return Percent(level) > 100; }
    // Whether a large heading of this level needs space below because its text does not fit in one line
    bool NeedsSpace(int level) const;

    void Clear() { drawn_.clear(); }
    bool IsEmpty() const { return drawn_.empty(); }
    // Finds out where to draw the line. Returns false if it is not a heading to draw.
    bool Layout(Sci_Position line);
    // Draws what Layout found.
    void Draw();
    // Finds the source position if a heading was clicked. on: that of the character there, or -1
    bool HitTest(POINT pt, Sci_Position& pos, Sci_Position& on) const;

private:
    struct Drawn {
        Sci_Position line = 0;
        int top = 0, bottom = 0;
        int bandTop = 0, bandBottom = 0;   // range painted in the background color; the rest keeps the body background
        COLORREF back = 0;
        bool folded = false, edited = false;  // edited: whether it has the caret
        text::Content text;
        text::Placement at;
    };
    int Percent(int level) const { return scales_[static_cast<size_t>(level - 1)]; }
    // Vertical range the text of this level can take. It is the same whatever the heading says, so text heights stay even.
    text::Ink InkOf(int level) const;
    // The text of the heading, or empty if there is nothing to draw.
    // edited: whether the caret is in the line. Then the spaces around the text count too.
    text::Content Build(Sci_Position line, const markdown::Reveal& reveal, bool edited) const;
    // Sets the size of the text, and where it and its band are. left: where the text starts
    void Place(Drawn& h, int level, int left, bool spaced) const;
    void Draw(const Drawn& h);

    canvas::Canvas& canvas_;
    caret::Caret& caret_;
    std::array<int, 6> scales_{100, 100, 100, 100, 100, 100};
    std::vector<Drawn> drawn_;
};

}  // namespace overlay::heading

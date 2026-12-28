// SPDX-License-Identifier: GPL-3.0-or-later
// Draws tables, large headings, checkboxes, diagrams and images in a transparent window over the editor, except where several lines are selected.
// The document and line layout do not change, so borders have no line numbers.
#pragma once
#include <windows.h>

#include <array>
#include <memory>
#include <string>

#include "editor/editor.h"
#include "markdown/markdown.h"
#include "overlay/canvas.h"
#include "overlay/caret.h"
#include "overlay/checkbox.h"
#include "overlay/heading.h"
#include "overlay/picture.h"
#include "overlay/selection.h"
#include "overlay/table.h"

namespace overlay {

// The window over one editor view, and the mouse and keys of that view. What it draws is in the classes for each item.
class Overlay {
public:
    Overlay() = default;
    Overlay(const Overlay&) = delete;
    Overlay& operator=(const Overlay&) = delete;

    // settled is called when the mouse action is over and the line layout may change.
    // painted is called after the editor has painted.
    // linkClicked is called with the position that was double-clicked, which may be in a link.
    void Attach(const editor::Editor& editor, void (*settled)(HWND), void (*painted)(), void (*linkClicked)(HWND, Sci_Position));
    // While a button is down. If lines moved now, the range being selected by dragging would be wrong.
    bool IsMouseBusy() const { return mouseDown_ || settling_; }
    // line: color of the lines of tables
    void SetActive(bool active, COLORREF line);
    // Call when the reference definitions of the document have changed.
    void SetReferences(std::shared_ptr<const markdown::References> references);
    // Text size (%) for each heading level. At 100, what Scintilla draws is left as it is.
    void SetHeadingScales(const std::array<int, 6>& scales) { headings_.SetScales(scales); }
    // Which checkboxes to draw. The others are shown as a character by Scintilla.
    void SetCheckboxes(bool unchecked, bool checked) { checkboxes_.SetDrawn(unchecked, checked); }
    // Whether a heading level (1 to 6) needs space below because its real text height does not fit in one line.
    bool NeedsHeadingSpace(int level);
    // Folder of the document, for the images in it
    void SetFolder(const std::wstring& folder) { pictures_.SetFolder(folder); }
    // Whether to load images from the web. Call before SetActive.
    void SetWebImages(bool on) { pictures_.SetWebImages(on); }
    // Whether the marks next to the caret are shown
    void SetReveal(bool on) { canvas_.reveal = on; }
    // Rows of space needed below a line for the diagram, formula or image that ends there, or -1 if that is not known yet.
    // Formulas and images are below their source, not in place of it, if one of the lines from..to is theirs.
    int SpaceBelow(Sci_Position line, Sci_Position from, Sci_Position to) { return active_ ? pictures_.SpaceBelow(line, from, to) : -1; }
    // Last line of the diagram, formula or images with this line, or the line itself
    Sci_Position BlockEnd(Sci_Position line) { return active_ ? pictures_.BlockEnd(line) : line; }
    // Call when a diagram, formula or image is ready.
    void Redraw() const {
        if (active_) InvalidateRect(canvas_.hwnd, nullptr, FALSE);
    }
    // Call when the document text has changed.
    void Invalidate();

private:
    // Repeated clicks. They select the word or line first clicked, even if the text moves after the first click.
    struct Clicks {
        int count = 0;                     // 1=position, 2=word, 3=line
        LONG time = 0;
        POINT at{};
        Sci_Position pos = 0;
        Sci_Position on = -1;              // position of the character first clicked, or -1 beside the text
        POINT shown{};                     // where pos was shown just before the press
        bool ours = false;                 // whether it was handled here instead of being passed to Scintilla
    };

    // --- What is drawn ---
    // Forgets everything that depends on the document, the font or the colors.
    void Reset();
    // Forgets where everything is on the screen.
    void ClearDrawn();
    bool IsEmpty() const { return tables_.IsEmpty() && headings_.IsEmpty() && checkboxes_.IsEmpty() && pictures_.IsEmpty(); }
    // Prepares the canvas. Returns false if nothing can be drawn.
    bool Prepare();
    // Finds out what to draw for the visible lines, and where.
    void Layout();
    // Lays out and draws everything again. Call right after the editor paints.
    void Update();
    // Shows the window with what was drawn, or hides it if that is nothing.
    void Show();

    // --- Mouse and keys. Those that return bool return whether the message was handled here instead of being passed to Scintilla. ---
    // Keeps mouseDown_ and settling_ right, whoever handles the message.
    void TrackMouse(UINT msg, WPARAM w);
    void Settle();                         // calls settled_ soon
    bool OnButtonDown(POINT pt, WPARAM keys);
    // A press on something else than a checkbox. Counts the clicks, and handles them if the overlay has drawn what is there.
    bool OnPress(POINT pt);
    bool OnMouseMove(POINT pt);
    bool OnButtonUp(POINT pt);
    // A double-click on a link opens it.
    void OnRelease(POINT pt);
    bool OnKeyDown(WPARAM key);
    bool OnTimer(WPARAM timer);
    // Finds the source position if something drawn by the overlay is at this point. on: that of the character there, or -1
    bool HitTest(POINT pt, Sci_Position& pos, Sci_Position& on) const;
    static bool IsNear(POINT a, POINT b);  // close enough for a double-click
    // Where the editor shows a position
    POINT PointOf(Sci_Position pos) const;
    selection::Range Unit(Sci_Position pos) const;  // the position, word or line containing pos, by the number of clicks
    // Releases everything when the editor window is destroyed.
    void Release();
    // Handles or passes on every message of the editor window.
    LRESULT Handle(UINT msg, WPARAM w, LPARAM l);
    static LRESULT CALLBACK Proc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);

    void (*settled_)(HWND) = nullptr;
    void (*painted_)() = nullptr;
    void (*linkClicked_)(HWND, Sci_Position) = nullptr;
    HWND overlay_ = nullptr;
    bool active_ = false;

    canvas::Canvas canvas_;
    caret::Caret caret_{canvas_};
    table::Tables tables_{canvas_, caret_};
    heading::Headings headings_{canvas_, caret_};
    checkbox::Checkboxes checkboxes_{canvas_};
    picture::Pictures pictures_{canvas_, [this] { if (!IsMouseBusy()) Settle(); }};

    bool mouseDown_ = false, settling_ = false;
    bool dragging_ = false, dragMoved_ = false;
    POINT dragStart_{};
    selection::Range dragAnchor_;          // range that always stays selected while dragging
    Clicks clicks_;
    Sci_Position openAt_ = -1;             // where a double-click ended that may open a link
    Sci_Position pressedBox_ = -1;         // checkbox on which the button was pressed
    bool eatChar_ = false;                 // whether the next backspace character is ignored
};

}  // namespace overlay

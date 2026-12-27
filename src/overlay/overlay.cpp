// SPDX-License-Identifier: GPL-3.0-or-later
#include "overlay/overlay.h"

#include <commctrl.h>
#include <windowsx.h>

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace overlay {
namespace {

constexpr UINT_PTR kSettleTimer = 0x4D4B;  // a value that does not clash with the numbers Scintilla uses
constexpr int kUrlIndicator = 8;           // URL_INDIC, with which Notepad++ marks the addresses that it opens itself
constexpr wchar_t kOverlayClass[] = L"NppInlineMarkdownTable";

LRESULT CALLBACK OverlayProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;  // the editor receives all mouse input
    return DefWindowProcW(h, msg, w, l);
}

}  // namespace

void Overlay::Attach(const editor::Editor& editor, void (*settled)(HWND), void (*painted)(), void (*linkClicked)(HWND, Sci_Position)) {
    if (canvas_.hwnd) return;
    settled_ = settled;
    painted_ = painted;
    linkClicked_ = linkClicked;
    static_cast<editor::Editor&>(canvas_) = editor;
    SetWindowSubclass(canvas_.hwnd, Proc, 1, reinterpret_cast<DWORD_PTR>(this));
}

void Overlay::SetActive(bool active, COLORREF line) {
    active_ = active;
    tables_.SetLineColor(line);
    Reset();  // the font and colors may have changed
    if (!active && overlay_) ShowWindow(overlay_, SW_HIDE);
}

void Overlay::SetReferences(std::shared_ptr<const markdown::References> references) {
    canvas_.references = std::move(references);
    Invalidate();
}

bool Overlay::NeedsHeadingSpace(int level) { return headings_.IsLarge(level) && (!Prepare() || headings_.NeedsSpace(level)); }

void Overlay::Invalidate() {
    tables_.Reset();
    pictures_.Forget();
    clicks_.count = 0;
}

void Overlay::Reset() {
    ClearDrawn();
    tables_.Reset();
    pictures_.Reset();
}

void Overlay::ClearDrawn() {
    tables_.Clear();
    headings_.Clear();
    checkboxes_.Clear();
    pictures_.Clear();
    caret_.Clear();
}

bool Overlay::Prepare() {
    bool changed = false;
    if (!canvas_.Prepare(changed)) return false;
    if (changed) {
        ClearDrawn();
        tables_.Reset();
    }
    return true;
}

void Overlay::Layout() {
    ClearDrawn();
    const auto firstVisible = canvas_(SCI_GETFIRSTVISIBLELINE);
    const Sci_Position from = canvas_(SCI_DOCLINEFROMVISIBLE, firstVisible);
    const Sci_Position to = std::min<Sci_Position>(canvas_(SCI_GETLINECOUNT) - 1,
        canvas_(SCI_DOCLINEFROMVISIBLE, firstVisible + canvas_(SCI_LINESONSCREEN) + 1));
    // Line states must be computed up to the visible lines to know whether they are inside a code block.
    const Sci_Position styled = canvas_(SCI_GETENDSTYLED), end = canvas_(SCI_GETLINEENDPOSITION, to);
    if (styled < end) canvas_(SCI_COLOURISE, styled, end);

    for (Sci_Position line = from; line <= to; ++line) {
        if (!canvas_(SCI_GETLINEVISIBLE, line)) continue;
        if (const Sci_Position last = pictures_.Layout(line); last >= line) {
            for (; line < last; ++line) checkboxes_.Layout(line);  // before an image
            checkboxes_.Layout(line);
            continue;
        }
        if (headings_.Layout(line)) continue;
        tables_.Layout(line);
        checkboxes_.Layout(line);
    }
}

// Call right after the editor paints. As a separate window, it does not let the source show through when the caret blinks.
void Overlay::Update() {
    if (!active_ || !Prepare()) return;
    Layout();
    if (caret_.Update() && !IsMouseBusy() && caret_.ScrollTo()) Layout();
    pictures_.ReleaseUnused();
    if (!IsEmpty()) {
        if (!canvas_.Begin()) return;
        tables_.Draw();
        headings_.Draw();
        pictures_.Draw();
        checkboxes_.Draw();
        caret_.Draw();
        if (!canvas_.End()) {
            pictures_.ReleaseBitmaps();
            return;
        }
    }
    Show();
}

void Overlay::Show() {
    if (IsEmpty()) {
        if (overlay_) ShowWindow(overlay_, SW_HIDE);
        return;
    }
    if (!overlay_) {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&OverlayProc), &module);
        WNDCLASSW wc{};
        wc.lpfnWndProc = OverlayProc;
        wc.hInstance = module;
        wc.lpszClassName = kOverlayClass;
        RegisterClassW(&wc);
        overlay_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_NOPARENTNOTIFY, kOverlayClass, L"", WS_CHILD,
                                   0, 0, canvas_.size.cx, canvas_.size.cy, canvas_.hwnd, nullptr, module, nullptr);
        if (!overlay_) return;
        // With this property, the editor would not repaint the area under the transparent child window.
        SetWindowLongPtrW(canvas_.hwnd, GWL_STYLE, GetWindowLongPtrW(canvas_.hwnd, GWL_STYLE) & ~WS_CLIPCHILDREN);
        InvalidateRect(canvas_.hwnd, nullptr, FALSE);
    }
    canvas_.Present(overlay_);
    if (!IsWindowVisible(overlay_)) ShowWindow(overlay_, SW_SHOWNA);
}

// Finds the source position if something drawn by the overlay was clicked. Leaves everything else to Scintilla.
bool Overlay::HitTest(POINT pt, Sci_Position& pos, Sci_Position& on) const {
    return pt.x >= canvas_.clipLeft && (headings_.HitTest(pt, pos, on) || tables_.HitTest(pt, pos, on) || pictures_.HitTest(pt, pos, on));
}

bool Overlay::IsNear(POINT a, POINT b) {
    return std::abs(a.x - b.x) <= GetSystemMetrics(SM_CXDOUBLECLK) / 2 && std::abs(a.y - b.y) <= GetSystemMetrics(SM_CYDOUBLECLK) / 2;
}

void Overlay::TrackMouse(UINT msg, WPARAM w) {
    switch (msg) {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        mouseDown_ = true;
        break;
    case WM_MOUSEMOVE:
        if (w & MK_LBUTTON) break;
        [[fallthrough]];
    case WM_LBUTTONUP:
    case WM_CAPTURECHANGED:
        if (!mouseDown_) break;
        mouseDown_ = false;
        // Move lines only after Scintilla has processed the position where the button was released.
        Settle();
        break;
    case WM_KEYDOWN:
        settling_ = false;
        clicks_.count = 0;
        break;
    }
}

void Overlay::Settle() { settling_ = SetTimer(canvas_.hwnd, kSettleTimer, USER_TIMER_MINIMUM, nullptr) != 0; }

POINT Overlay::PointOf(Sci_Position pos) const {
    return {static_cast<LONG>(canvas_(SCI_POINTXFROMPOSITION, 0, pos)), static_cast<LONG>(canvas_(SCI_POINTYFROMPOSITION, 0, pos))};
}

selection::Range Overlay::Unit(Sci_Position pos) const {
    if (clicks_.count == 2) {
        for (const uptr_t wordOnly : {1, 0}) {  // where there is no word, take the run of spaces or symbols
            const selection::Range r{canvas_(SCI_WORDSTARTPOSITION, static_cast<uptr_t>(pos), static_cast<sptr_t>(wordOnly)),
                          canvas_(SCI_WORDENDPOSITION, static_cast<uptr_t>(pos), static_cast<sptr_t>(wordOnly))};
            if (r.begin < r.end) return r;
        }
    } else if (clicks_.count == 3) {
        const auto line = static_cast<uptr_t>(canvas_(SCI_LINEFROMPOSITION, static_cast<uptr_t>(pos)));
        const Sci_Position begin = canvas_(SCI_POSITIONFROMLINE, line);
        return {begin, begin + canvas_(SCI_LINELENGTH, line)};
    }
    return {pos, pos};
}

// Returns true if the press was handled here. Leaves everything else to Scintilla.
// If the first click was handled here or the text moved after it, Scintilla would miss the repeated click or select other text.
bool Overlay::OnPress(POINT pt) {
    dragMoved_ = false;
    const LONG time = GetMessageTime();
    const bool again = clicks_.count > 0 && clicks_.count < 3 &&
                       static_cast<DWORD>(time) - static_cast<DWORD>(clicks_.time) <= GetDoubleClickTime() &&
                       IsNear(pt, clicks_.at);
    if (again) {
        ++clicks_.count;
        const POINT now = PointOf(clicks_.pos);
        if (now.x != clicks_.shown.x || now.y != clicks_.shown.y) clicks_.ours = true;
    } else {
        clicks_.count = 1;
        clicks_.at = pt;
        clicks_.ours = HitTest(pt, clicks_.pos, clicks_.on);
        if (!clicks_.ours) {
            clicks_.pos = canvas_(SCI_POSITIONFROMPOINT, static_cast<uptr_t>(pt.x), pt.y);
            clicks_.on = canvas_(SCI_CHARPOSITIONFROMPOINTCLOSE, static_cast<uptr_t>(pt.x), pt.y);
        }
        clicks_.shown = PointOf(clicks_.pos);
    }
    clicks_.time = time;
    if (!clicks_.ours) return false;

    SetFocus(canvas_.hwnd);
    dragAnchor_ = Unit(clicks_.pos);
    if (clicks_.count == 1) canvas_(SCI_GOTOPOS, static_cast<uptr_t>(clicks_.pos));
    else canvas_(SCI_SETSEL, static_cast<uptr_t>(dragAnchor_.begin), dragAnchor_.end);
    SetCapture(canvas_.hwnd);
    dragging_ = true;
    dragStart_ = pt;
    return true;
}

// A double-click on a link opens it. It is opened later, when Scintilla has processed the release too.
void Overlay::OnRelease(POINT pt) {
    if (clicks_.count != 2 || clicks_.on < 0 || dragMoved_ || !IsNear(pt, clicks_.at)) return;
    // If Scintilla got the double-click, Notepad++ has already opened the address.
    if (!clicks_.ours && canvas_(SCI_INDICATORVALUEAT, kUrlIndicator, clicks_.pos)) return;
    openAt_ = clicks_.on;
}

bool Overlay::OnButtonDown(POINT pt, WPARAM keys) {
    const bool shift = (keys & MK_SHIFT) != 0, control = (keys & MK_CONTROL) != 0, alt = GetKeyState(VK_MENU) < 0;
    Sci_Position pos = 0, on = -1;
    if (active_ && shift && !control && !alt && HitTest(pt, pos, on)) {
        // Extend the selection up to what was clicked, and go on by dragging.
        clicks_.count = 0;
        const Sci_Position anchor = canvas_(SCI_GETANCHOR);
        dragAnchor_ = {anchor, anchor};
        SetFocus(canvas_.hwnd);
        canvas_(SCI_SETSEL, static_cast<uptr_t>(anchor), pos);
        SetCapture(canvas_.hwnd);
        dragging_ = true;
        dragMoved_ = false;
        dragStart_ = pt;
        return true;
    }
    if (!active_ || shift || control || alt || pt.x < canvas_.clipLeft) {
        clicks_.count = 0;
        return false;
    }
    pressedBox_ = checkboxes_.At(pt);
    if (pressedBox_ < 0) return OnPress(pt);
    // Like a button, and without moving the caret, which would show the line as source
    clicks_.count = 0;
    SetFocus(canvas_.hwnd);
    SetCapture(canvas_.hwnd);
    return true;
}

bool Overlay::OnMouseMove(POINT pt) {
    if (pressedBox_ >= 0) return true;
    if (!dragging_) return false;
    if (!dragMoved_ && std::abs(pt.x - dragStart_.x) <= GetSystemMetrics(SM_CXDRAG) && std::abs(pt.y - dragStart_.y) <= GetSystemMetrics(SM_CYDRAG))
        return true;
    dragMoved_ = true;
    Sci_Position pos = 0, on = -1;
    if (!HitTest(pt, pos, on)) pos = canvas_(SCI_POSITIONFROMPOINT, pt.x, pt.y);
    if (const selection::Range to = Unit(pos); to.begin < dragAnchor_.begin)
        canvas_(SCI_SETSEL, static_cast<uptr_t>(dragAnchor_.end), to.begin);
    else
        canvas_(SCI_SETSEL, static_cast<uptr_t>(dragAnchor_.begin), std::max(dragAnchor_.end, to.end));
    return true;
}

bool Overlay::OnButtonUp(POINT pt) {
    if (pressedBox_ >= 0) {
        const Sci_Position box = pressedBox_;
        ReleaseCapture();
        if (checkboxes_.At(pt) == box) checkboxes_.Toggle(box);
        return true;
    }
    if (active_) OnRelease(pt);
    if (!dragging_) return false;
    dragging_ = false;
    ReleaseCapture();
    return true;
}

bool Overlay::OnKeyDown(WPARAM key) {
    eatChar_ = false;
    if (!active_ || GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_SHIFT) < 0) return false;
    if (!(key == VK_BACK && tables_.OnBackspace()) && !(tables_.Wants(key) && Prepare() && tables_.OnKey(key))) return false;
    eatChar_ = key == VK_BACK;  // treat the WM_CHAR that follows as handled too
    return true;
}

bool Overlay::OnTimer(WPARAM timer) {
    if (timer == caret::kTimer) {
        caret_.Blink();
        Update();
        return true;
    }
    if (timer != kSettleTimer) return false;
    KillTimer(canvas_.hwnd, kSettleTimer);
    settling_ = false;
    if (!mouseDown_ && settled_) settled_(canvas_.hwnd);
    if (const Sci_Position link = std::exchange(openAt_, -1); link >= 0 && !mouseDown_ && active_) linkClicked_(canvas_.hwnd, link);
    return true;
}

// Released in a global destructor, Direct2D waits forever for its own thread and Notepad++ never exits.
void Overlay::Release() {
    active_ = false;
    overlay_ = nullptr;
    Reset();
    pictures_.ReleaseBitmaps();
    canvas_.Release();
}

LRESULT Overlay::Handle(UINT msg, WPARAM w, LPARAM l) {
    TrackMouse(msg, w);
    const auto pass = [&] { return DefSubclassProc(canvas_.hwnd, msg, w, l); };
    const POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
    bool handled = false;
    switch (msg) {
    case WM_PAINT: {
        const LRESULT result = pass();
        if (painted_) painted_();
        Update();
        return result;
    }
    case WM_LBUTTONDOWN: handled = OnButtonDown(pt, w); break;
    case WM_MOUSEMOVE: handled = OnMouseMove(pt); break;
    case WM_LBUTTONUP: handled = OnButtonUp(pt); break;
    case WM_CAPTURECHANGED:
        dragging_ = false;
        pressedBox_ = -1;
        break;
    case WM_KEYDOWN: handled = OnKeyDown(w); break;
    case WM_CHAR: handled = w == VK_BACK && std::exchange(eatChar_, false); break;
    case WM_IME_STARTCOMPOSITION:
    case WM_IME_COMPOSITION:
    case WM_IME_NOTIFY: {
        const LRESULT result = pass();
        if (active_ && (msg != WM_IME_NOTIFY || w == IMN_OPENCANDIDATE || w == IMN_CHANGECANDIDATE)) caret_.PlaceInputMethod();
        return result;
    }
    case WM_TIMER: handled = OnTimer(w); break;
    case WM_NCDESTROY: {
        KillTimer(canvas_.hwnd, kSettleTimer);
        KillTimer(canvas_.hwnd, caret::kTimer);
        RemoveWindowSubclass(canvas_.hwnd, Proc, 1);
        const LRESULT result = pass();
        Release();
        return result;
    }
    }
    return handled ? 0 : pass();
}

LRESULT CALLBACK Overlay::Proc(HWND, UINT msg, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR self) {
    return reinterpret_cast<Overlay*>(self)->Handle(msg, w, l);
}

}  // namespace overlay

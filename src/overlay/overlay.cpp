// SPDX-License-Identifier: GPL-3.0-or-later
// Overlay window: creation, updates, mouse and key handling. What it draws is in overlay_text/heading/table/checkbox/picture.cpp.
#include "overlay/overlay.h"

#include <commctrl.h>
#include <windowsx.h>

#include <algorithm>
#include <utility>

#include "markdown/markdown.h"
#include "overlay/color.h"

namespace overlay {

namespace {

constexpr int kUrlIndicator = 8;           // URL_INDIC, with which Notepad++ marks the addresses that it opens itself
constexpr wchar_t kOverlayClass[] = L"NppInlineMarkdownTable";

LRESULT CALLBACK OverlayProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;  // the editor receives all mouse input
    return DefWindowProcW(h, msg, w, l);
}

}  // namespace

void Overlay::Attach(const editor::Editor& editor, void (*settled)(HWND), void (*painted)(),
                     void (*linkClicked)(HWND, Sci_Position)) {
    if (editor_.hwnd) return;
    settled_ = settled;
    painted_ = painted;
    linkClicked_ = linkClicked;
    editor_ = editor;
    SetWindowSubclass(editor_.hwnd, Proc, 1, reinterpret_cast<DWORD_PTR>(this));
}

void Overlay::SetActive(bool active, COLORREF line) {
    active_ = active;
    lineColor_ = line;
    Reset();  // the font and colors may have changed
    if (!active && overlay_) ShowWindow(overlay_, SW_HIDE);
}

void Overlay::Reset() {
    tables_.clear();
    blocks_.clear();
    lastMath_ = {};
    ClearDrawn();
}

void Overlay::ClearDrawn() {
    drawn_.clear();
    edited_ = {};
    headings_.clear();
    checkboxes_.clear();
    pictures_.clear();
    caret_.reset();
}

bool Overlay::IsSource(Sci_Position first, Sci_Position last) const {
    const Sci_Position caret = editor_(SCI_LINEFROMPOSITION, editor_(SCI_GETCURRENTPOS));
    if (caret >= first && caret <= last) return true;
    const Sci_Position begin = editor_(SCI_POSITIONFROMLINE, first), end = editor_(SCI_GETLINEENDPOSITION, last);
    const auto count = editor_(SCI_GETSELECTIONS);
    for (sptr_t i = 0; i < count; ++i) {
        const Sci_Position from = editor_(SCI_GETSELECTIONNSTART, i), to = editor_(SCI_GETSELECTIONNEND, i);
        if (from == to ? from >= begin && from <= end : from <= end && to > begin) return true;
    }
    return false;
}

bool Overlay::Prepare() {
    if (!d2d_) D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2d_.GetAddressOf());
    if (!dwrite_) DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                      reinterpret_cast<IUnknown**>(dwrite_.GetAddressOf()));
    if (!d2d_ || !dwrite_) return false;
    if (!target_) {
        // Not drawn by the GPU: while another program such as a game keeps it busy, waiting for it blocks the editor.
        const auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96, 96);
        if (FAILED(d2d_->CreateDCRenderTarget(&props, &target_)) ||
            FAILED(target_->CreateSolidColorBrush(Color(0), &brush_)))
            return false;
    }

    RECT rc{};
    GetClientRect(editor_.hwnd, &rc);
    if (rc.right <= 0 || rc.bottom <= 0) return false;
    if (!dc_) dc_ = CreateCompatibleDC(nullptr);
    if (size_.cx != rc.right || size_.cy != rc.bottom) {
        BITMAPINFO info{};
        info.bmiHeader = {sizeof(BITMAPINFOHEADER), rc.right, -rc.bottom, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
        void* bits = nullptr;
        const HBITMAP bitmap = CreateDIBSection(dc_, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!bitmap) return false;
        SelectObject(dc_, bitmap);
        if (bitmap_) DeleteObject(bitmap_);
        bitmap_ = bitmap;
        bits_ = static_cast<DWORD*>(bits);
        size_ = {rc.right, rc.bottom};
    }

    const int dpi = static_cast<int>(GetDpiForWindow(editor_.hwnd)), zoom = static_cast<int>(editor_(SCI_GETZOOM));
    const int height = static_cast<int>(editor_(SCI_TEXTHEIGHT, 0));
    if (dpi != dpi_ || zoom != zoom_ || height != lineHeight_) {
        ClearDrawn();
        tables_.clear();
    }
    dpi_ = dpi;
    zoom_ = zoom;
    lineHeight_ = height;
    stroke_ = std::max(1, dpi / 96);
    pad_ = std::max<int>(4, static_cast<int>(editor_(SCI_TEXTWIDTH, STYLE_DEFAULT, reinterpret_cast<sptr_t>("0"))));
    clipLeft_ = 0;
    for (sptr_t m = 0, n = editor_(SCI_GETMARGINS); m < n; ++m) clipLeft_ += static_cast<int>(editor_(SCI_GETMARGINWIDTHN, m));

    if (const auto sample = MakeLayout(L"0")) {
        SetFont(sample.Get(), markdown::Text, false, {0, 1});
        DWRITE_LINE_METRICS line{};
        UINT32 count = 0;
        if (SUCCEEDED(sample->GetLineMetrics(&line, 1, &count)))
            baseline_ = static_cast<float>(static_cast<int>((height - line.height) / 2 + line.baseline + 0.5f));
    }
    return true;
}

void Overlay::Layout() {
    ClearDrawn();
    const auto firstVisible = editor_(SCI_GETFIRSTVISIBLELINE);
    const Sci_Position from = editor_(SCI_DOCLINEFROMVISIBLE, firstVisible);
    const Sci_Position to = std::min<Sci_Position>(editor_(SCI_GETLINECOUNT) - 1,
        editor_(SCI_DOCLINEFROMVISIBLE, firstVisible + editor_(SCI_LINESONSCREEN) + 1));
    // Line states must be computed up to the visible lines to know whether they are inside a code block.
    const Sci_Position styled = editor_(SCI_GETENDSTYLED), end = editor_(SCI_GETLINEENDPOSITION, to);
    if (styled < end) editor_(SCI_COLOURISE, styled, end);

    for (Sci_Position line = from; line <= to; ++line) {
        if (!editor_(SCI_GETLINEVISIBLE, line)) continue;
        if (const Sci_Position last = LayoutPicture(line); last >= line) {
            for (; line < last; ++line) LayoutCheckbox(line);  // before an image
            LayoutCheckbox(line);
            continue;
        }
        if (LayoutHeading(line)) continue;
        LayoutRow(line);
        LayoutCheckbox(line);
    }
}

// Call right after the editor paints. As a separate window, it does not let the source show through when the caret blinks.
void Overlay::Update() {
    if (!active_ || !Prepare()) return;
    Layout();
    if (UpdateCaret() && ScrollToCaret()) Layout();
    std::erase_if(bitmaps_, [&](const auto& bitmap) {
        return std::none_of(pictures_.begin(), pictures_.end(), [&](const DrawnPicture& p) {
            return std::any_of(p.placed.begin(), p.placed.end(), [&](const Placed& one) { return one.picture == bitmap.first; });
        });
    });
    if (!IsEmpty()) {
        const RECT rc{0, 0, size_.cx, size_.cy};
        if (FAILED(target_->BindDC(dc_, &rc))) return;
        target_->BeginDraw();
        target_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
        for (const DrawnRow& row : drawn_) DrawRow(row);
        for (const DrawnHeading& h : headings_) DrawHeading(h);
        for (const DrawnPicture& p : pictures_) DrawPicture(p);
        for (const DrawnCheckbox& box : checkboxes_) DrawCheckbox(box);
        DrawCaret();
        if (FAILED(target_->EndDraw())) {  // if the graphics device changed, create it again next time
            bitmaps_.clear();
            target_.Reset();
            brush_.Reset();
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
        overlay_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_NOPARENTNOTIFY,
                                   kOverlayClass, L"", WS_CHILD, 0, 0, size_.cx, size_.cy, editor_.hwnd, nullptr, module,
                                   nullptr);
        if (!overlay_) return;
        // With this property, the editor would not repaint the area under the transparent child window.
        SetWindowLongPtrW(editor_.hwnd, GWL_STYLE, GetWindowLongPtrW(editor_.hwnd, GWL_STYLE) & ~WS_CLIPCHILDREN);
        InvalidateRect(editor_.hwnd, nullptr, FALSE);
    }
    // Keep the checkboxes, because the rows they are in are transparent.
    std::vector<std::pair<size_t, DWORD>> kept;
    for (const DrawnCheckbox& box : checkboxes_)
        for (int y = std::max(0, box.top); y < std::min<int>(size_.cy, box.top + box.size); ++y)
            for (int x = std::max(clipLeft_, box.left); x < std::min<int>(size_.cx, box.left + box.size); ++x) {
                const size_t at = static_cast<size_t>(y) * static_cast<size_t>(size_.cx) + static_cast<size_t>(x);
                kept.push_back({at, bits_[at] | 0xFF000000});
            }
    // Make only the drawn rows opaque and the rest transparent.
    const size_t width = static_cast<size_t>(size_.cx);
    const size_t margin = static_cast<size_t>(std::min<int>(clipLeft_, size_.cx));
    std::vector<size_t> opaque(static_cast<size_t>(size_.cy), width);  // where the opaque part of each pixel row starts
    const auto cover = [&](int top, int bottom, size_t left) {
        for (int y = std::max(0, top); y < std::min<int>(size_.cy, bottom); ++y) opaque[static_cast<size_t>(y)] = left;
    };
    for (const DrawnRow& row : drawn_) {
        cover(row.top, row.top + lineHeight_, std::min(width, std::max(margin, static_cast<size_t>(std::max(0, row.cover)))));
        cover(row.top + lineHeight_, row.bottom, margin);  // lines wrapped by the editor start at the left edge
    }
    for (const DrawnHeading& h : headings_) cover(h.top, h.bottom, margin);
    for (const DrawnPicture& p : pictures_)
        for (const Cover& c : p.covers) cover(c.top, c.bottom, std::min(width, static_cast<size_t>(c.left)));
    for (size_t y = 0; y < opaque.size(); ++y) {
        DWORD* line = bits_ + y * width;
        std::fill(line, line + opaque[y], 0);
        std::for_each(line + opaque[y], line + width, [](DWORD& p) { p |= 0xFF000000; });
    }
    for (const auto& [at, pixel] : kept) bits_[at] = pixel;
    POINT origin{};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(overlay_, nullptr, nullptr, &size_, dc_, &origin, 0, &blend, ULW_ALPHA);
    if (!IsWindowVisible(overlay_)) ShowWindow(overlay_, SW_SHOWNA);
}

void Overlay::Fill(float left, float top, float right, float bottom, COLORREF color) {
    brush_->SetColor(Color(color));
    target_->FillRectangle(D2D1::RectF(left, top, right, bottom), brush_.Get());
}

// Finds the source position if something drawn by the overlay was clicked. Leaves everything else to Scintilla.
bool Overlay::HitTest(POINT pt, Sci_Position& pos, Sci_Position& on) {
    return pt.x >= clipLeft_ && (HitHeading(pt, pos, on) || HitTable(pt, pos, on) || HitPicture(pt, pos, on));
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
        settling_ = SetTimer(editor_.hwnd, kSettleTimer, USER_TIMER_MINIMUM, nullptr) != 0;
        break;
    case WM_KEYDOWN:
        settling_ = false;
        clicks_.count = 0;
        break;
    }
}

POINT Overlay::PointOf(Sci_Position pos) const {
    return {static_cast<LONG>(editor_(SCI_POINTXFROMPOSITION, 0, pos)), static_cast<LONG>(editor_(SCI_POINTYFROMPOSITION, 0, pos))};
}

Overlay::Range Overlay::Unit(Sci_Position pos) const {
    if (clicks_.count == 2) {
        for (const uptr_t wordOnly : {1, 0}) {  // where there is no word, take the run of spaces or symbols
            const Range r{editor_(SCI_WORDSTARTPOSITION, static_cast<uptr_t>(pos), static_cast<sptr_t>(wordOnly)),
                          editor_(SCI_WORDENDPOSITION, static_cast<uptr_t>(pos), static_cast<sptr_t>(wordOnly))};
            if (r.begin < r.end) return r;
        }
    } else if (clicks_.count == 3) {
        const auto line = static_cast<uptr_t>(editor_(SCI_LINEFROMPOSITION, static_cast<uptr_t>(pos)));
        const Sci_Position begin = editor_(SCI_POSITIONFROMLINE, line);
        return {begin, begin + editor_(SCI_LINELENGTH, line)};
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
            clicks_.pos = editor_(SCI_POSITIONFROMPOINT, static_cast<uptr_t>(pt.x), pt.y);
            clicks_.on = editor_(SCI_CHARPOSITIONFROMPOINTCLOSE, static_cast<uptr_t>(pt.x), pt.y);
        }
        clicks_.shown = PointOf(clicks_.pos);
    }
    clicks_.time = time;
    if (!clicks_.ours) return false;

    SetFocus(editor_.hwnd);
    dragAnchor_ = Unit(clicks_.pos);
    if (clicks_.count == 1) editor_(SCI_GOTOPOS, static_cast<uptr_t>(clicks_.pos));
    else editor_(SCI_SETSEL, static_cast<uptr_t>(dragAnchor_.begin), dragAnchor_.end);
    SetCapture(editor_.hwnd);
    dragging_ = true;
    dragStart_ = pt;
    return true;
}

// A double-click on a link opens it. It is opened later, when Scintilla has processed the release too.
void Overlay::OnRelease(POINT pt) {
    if (clicks_.count != 2 || clicks_.on < 0 || dragMoved_ || !IsNear(pt, clicks_.at)) return;
    // If Scintilla got the double-click, Notepad++ has already opened the address.
    if (!clicks_.ours && editor_(SCI_INDICATORVALUEAT, kUrlIndicator, clicks_.pos)) return;
    openAt_ = clicks_.on;
}

bool Overlay::OnButtonDown(POINT pt, WPARAM keys) {
    const bool shift = (keys & MK_SHIFT) != 0, control = (keys & MK_CONTROL) != 0, alt = GetKeyState(VK_MENU) < 0;
    Sci_Position pos = 0, on = -1;
    if (active_ && shift && !control && !alt && HitTest(pt, pos, on)) {
        // Extend the selection up to what was clicked, and go on by dragging.
        clicks_.count = 0;
        const Sci_Position anchor = editor_(SCI_GETANCHOR);
        dragAnchor_ = {anchor, anchor};
        SetFocus(editor_.hwnd);
        editor_(SCI_SETSEL, static_cast<uptr_t>(anchor), pos);
        SetCapture(editor_.hwnd);
        dragging_ = true;
        dragMoved_ = false;
        dragStart_ = pt;
        return true;
    }
    if (!active_ || shift || control || alt || pt.x < clipLeft_) {
        clicks_.count = 0;
        return false;
    }
    pressedBox_ = CheckboxAt(pt);
    if (pressedBox_ < 0) return OnPress(pt);
    // Like a button, and without moving the caret, which would show the line as source
    clicks_.count = 0;
    SetFocus(editor_.hwnd);
    SetCapture(editor_.hwnd);
    return true;
}

bool Overlay::OnMouseMove(POINT pt) {
    if (pressedBox_ >= 0) return true;
    if (!dragging_) return false;
    if (!dragMoved_ && std::abs(pt.x - dragStart_.x) <= GetSystemMetrics(SM_CXDRAG) && std::abs(pt.y - dragStart_.y) <= GetSystemMetrics(SM_CYDRAG))
        return true;
    dragMoved_ = true;
    Sci_Position pos = 0, on = -1;
    if (!HitTest(pt, pos, on)) pos = editor_(SCI_POSITIONFROMPOINT, pt.x, pt.y);
    if (const Range to = Unit(pos); to.begin < dragAnchor_.begin)
        editor_(SCI_SETSEL, static_cast<uptr_t>(dragAnchor_.end), to.begin);
    else
        editor_(SCI_SETSEL, static_cast<uptr_t>(dragAnchor_.begin), std::max(dragAnchor_.end, to.end));
    return true;
}

bool Overlay::OnButtonUp(POINT pt) {
    if (pressedBox_ >= 0) {
        const Sci_Position box = pressedBox_;
        ReleaseCapture();
        if (CheckboxAt(pt) == box) ToggleCheckbox(box);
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
    if (!(key == VK_BACK && OnBackspace()) && !OnTableKey(key)) return false;
    eatChar_ = key == VK_BACK;  // treat the WM_CHAR that follows as handled too
    return true;
}

bool Overlay::OnTimer(WPARAM timer) {
    if (timer == kCaretTimer) {
        caretOn_ = !caretOn_;
        Update();
        return true;
    }
    if (timer != kSettleTimer) return false;
    KillTimer(editor_.hwnd, kSettleTimer);
    settling_ = false;
    if (!mouseDown_ && settled_) settled_(editor_.hwnd);
    if (const Sci_Position link = std::exchange(openAt_, -1); link >= 0 && !mouseDown_ && active_) linkClicked_(editor_.hwnd, link);
    return true;
}

// Released in a global destructor, Direct2D waits forever for its own thread and Notepad++ never exits.
void Overlay::Release() {
    active_ = false;
    overlay_ = nullptr;
    Reset();
    bitmaps_.clear();
    brush_.Reset();
    target_.Reset();
    d2d_.Reset();
    dwrite_.Reset();
    if (dc_) DeleteDC(dc_);
    if (bitmap_) DeleteObject(bitmap_);
    dc_ = nullptr;
    bitmap_ = nullptr;
    size_ = {};
}

LRESULT Overlay::Handle(UINT msg, WPARAM w, LPARAM l) {
    TrackMouse(msg, w);
    const auto pass = [&] { return DefSubclassProc(editor_.hwnd, msg, w, l); };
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
        if (msg != WM_IME_NOTIFY || w == IMN_OPENCANDIDATE || w == IMN_CHANGECANDIDATE) PlaceInputMethod();
        return result;
    }
    case WM_TIMER: handled = OnTimer(w); break;
    case WM_NCDESTROY: {
        KillTimer(editor_.hwnd, kSettleTimer);
        KillTimer(editor_.hwnd, kCaretTimer);
        RemoveWindowSubclass(editor_.hwnd, Proc, 1);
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

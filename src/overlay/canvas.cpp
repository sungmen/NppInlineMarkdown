// SPDX-License-Identifier: GPL-3.0-or-later
#include "overlay/canvas.h"

#include <algorithm>
#include <utility>

#include "overlay/text.h"

namespace overlay::canvas {

D2D1_COLOR_F Color(COLORREF c) { return D2D1::ColorF(GetRValue(c) / 255.f, GetGValue(c) / 255.f, GetBValue(c) / 255.f); }

bool Canvas::MakeTarget() {
    if (!d2d_) D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2d_.GetAddressOf());
    if (!dwrite) DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(dwrite.GetAddressOf()));
    if (!d2d_ || !dwrite) return false;
    if (target) return true;
    // Not drawn by the GPU: while another program such as a game keeps it busy, waiting for it blocks the editor.
    const auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96, 96);
    return SUCCEEDED(d2d_->CreateDCRenderTarget(&props, &target)) && SUCCEEDED(target->CreateSolidColorBrush(Color(0), &brush));
}

bool Canvas::Resize() {
    RECT rc{};
    GetClientRect(hwnd, &rc);
    if (rc.right <= 0 || rc.bottom <= 0) return false;
    if (!dc_) dc_ = CreateCompatibleDC(nullptr);
    if (size.cx == rc.right && size.cy == rc.bottom) return true;
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), rc.right, -rc.bottom, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    void* bits = nullptr;
    const HBITMAP bitmap = CreateDIBSection(dc_, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bitmap) return false;
    SelectObject(dc_, bitmap);
    if (bitmap_) DeleteObject(bitmap_);
    bitmap_ = bitmap;
    bits_ = static_cast<DWORD*>(bits);
    size = {rc.right, rc.bottom};
    return true;
}

bool Canvas::Prepare(bool& changed) {
    if (!MakeTarget() || !Resize()) return false;
    const Editor& e = *this;
    const int newDpi = static_cast<int>(GetDpiForWindow(hwnd)), newZoom = static_cast<int>(e(SCI_GETZOOM));
    const int height = static_cast<int>(e(SCI_TEXTHEIGHT, 0));
    changed = newDpi != dpi || newZoom != zoom || height != lineHeight;
    dpi = newDpi;
    zoom = newZoom;
    lineHeight = height;
    stroke = std::max(1, dpi / 96);
    pad = std::max<int>(4, static_cast<int>(e(SCI_TEXTWIDTH, STYLE_DEFAULT, reinterpret_cast<sptr_t>("0"))));
    clipLeft = 0;
    for (sptr_t m = 0, n = e(SCI_GETMARGINS); m < n; ++m) clipLeft += static_cast<int>(e(SCI_GETMARGINWIDTHN, m));

    if (const auto sample = text::MakeLayout(*this, L"0")) {
        text::SetFont(*this, sample.Get(), markdown::Text, false, {0, 1});
        DWRITE_LINE_METRICS line{};
        UINT32 count = 0;
        if (SUCCEEDED(sample->GetLineMetrics(&line, 1, &count)))
            baseline = static_cast<float>(static_cast<int>((static_cast<float>(height) - line.height) / 2 + line.baseline + 0.5f));
    }
    return true;
}

bool Canvas::Begin() {
    covers_.clear();
    boxes_.clear();
    const RECT rc{0, 0, size.cx, size.cy};
    if (FAILED(target->BindDC(dc_, &rc))) return false;
    target->BeginDraw();
    target->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
    return true;
}

bool Canvas::End() {
    if (SUCCEEDED(target->EndDraw())) return true;
    // If the graphics device changed, create it again next time.
    target.Reset();
    brush.Reset();
    return false;
}

void Canvas::Present(HWND window) {
    // Keep the boxes, because the rows they are in can be transparent.
    std::vector<std::pair<size_t, DWORD>> kept;
    for (const RECT& box : boxes_)
        for (int y = std::max<int>(0, box.top); y < std::min(size.cy, box.bottom); ++y)
            for (int x = std::max<int>(clipLeft, box.left); x < std::min(size.cx, box.right); ++x) {
                const size_t at = static_cast<size_t>(y) * static_cast<size_t>(size.cx) + static_cast<size_t>(x);
                kept.push_back({at, bits_[at] | 0xFF000000});
            }
    // Make only the covered rows opaque and the rest transparent.
    const size_t width = static_cast<size_t>(size.cx);
    std::vector<size_t> opaque(static_cast<size_t>(size.cy), width);  // where the opaque part of each pixel row starts
    for (const Covered& c : covers_)
        for (int y = std::max(0, c.top); y < std::min<int>(size.cy, c.bottom); ++y)
            opaque[static_cast<size_t>(y)] = std::min(width, static_cast<size_t>(std::max(clipLeft, c.left)));
    for (size_t y = 0; y < opaque.size(); ++y) {
        DWORD* line = bits_ + y * width;
        std::fill(line, line + opaque[y], 0);
        std::for_each(line + opaque[y], line + width, [](DWORD& p) { p |= 0xFF000000; });
    }
    for (const auto& [at, pixel] : kept) bits_[at] = pixel;
    POINT origin{};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(window, nullptr, nullptr, &size, dc_, &origin, 0, &blend, ULW_ALPHA);
}

void Canvas::Release() {
    brush.Reset();
    target.Reset();
    d2d_.Reset();
    dwrite.Reset();
    if (dc_) DeleteDC(dc_);
    if (bitmap_) DeleteObject(bitmap_);
    dc_ = nullptr;
    bitmap_ = nullptr;
    size = {};
}

void Canvas::Fill(float left, float top, float right, float bottom, COLORREF color) {
    brush->SetColor(Color(color));
    target->FillRectangle(D2D1::RectF(left, top, right, bottom), brush.Get());
}

int Canvas::State(Sci_Position line) const {
    const Editor& e = *this;
    const Sci_Position styled = e(SCI_GETENDSTYLED), next = line + 1;
    if (next < e(SCI_GETLINECOUNT) ? styled < e(SCI_POSITIONFROMLINE, next) : styled < e(SCI_GETLENGTH)) {
        // Style some more lines at the same time, because the lines of a table are asked for one after another.
        const Sci_Position last = std::min<Sci_Position>(line + 100, e(SCI_GETLINECOUNT) - 1);
        e(SCI_COLOURISE, styled, e(SCI_GETLINEENDPOSITION, last));
    }
    return LineState(line);
}

markdown::Source Canvas::Source() const {
    return {static_cast<int>((*this)(SCI_GETLINECOUNT)), [this](int l) { return LineText(l); }, [this](int l) { return State(l); }};
}

}  // namespace overlay::canvas

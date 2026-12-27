// SPDX-License-Identifier: GPL-3.0-or-later
// The picture that is laid over the editor, and what everything drawn in it shares: Direct2D, the measures of a line, and the document
#pragma once
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <memory>
#include <vector>

#include "editor/editor.h"
#include "markdown/markdown.h"

namespace overlay::canvas {

template <class T> using ComPtr = Microsoft::WRL::ComPtr<T>;

// The same color for Direct2D
D2D1_COLOR_F Color(COLORREF c);

struct Canvas : editor::Editor {
    // Makes the picture as large as the editor and measures a line again. changed receives whether everything has to be laid out again.
    // Returns false if nothing can be drawn.
    bool Prepare(bool& changed);
    // Everything must be drawn between Begin and End. If End returns false, the pictures made for the target are lost too.
    bool Begin();
    bool End();
    // Puts what was drawn on the window. Only what was covered is visible.
    void Present(HWND window);
    // Must be called before the DLL is unloaded.
    void Release();

    // Fills a rectangle.
    void Fill(float left, float top, float right, float bottom, COLORREF color);
    // Hides the editor between these y coordinates, from left to the right edge. The last call for a place counts.
    void Cover(int top, int bottom, int left) { covers_.push_back({top, bottom, left}); }
    // Hides the editor in this rectangle, whatever else is covered.
    void CoverBox(const RECT& box) { boxes_.push_back(box); }

    // The state after a line. Styles the line first if needed.
    int State(Sci_Position line) const;
    // The document for the functions of markdown
    markdown::Source Source() const;

    std::shared_ptr<const markdown::References> references = std::make_shared<markdown::References>();
    bool reveal = true;                    // whether the marks next to the caret are shown

    SIZE size{};
    int dpi = 96, zoom = 0;
    int pad = 8, stroke = 1;               // space beside text, and the width of a line
    int clipLeft = 0;                      // where the margins of the editor end
    int lineHeight = 0;
    float baseline = 0;
    ComPtr<IDWriteFactory> dwrite;
    ComPtr<ID2D1DCRenderTarget> target;
    ComPtr<ID2D1SolidColorBrush> brush;

private:
    struct Covered {
        int top = 0, bottom = 0, left = 0;
    };
    // Creates what Direct2D needs, if it is not there yet.
    bool MakeTarget();
    // Makes the bitmap as large as the editor.
    bool Resize();

    ComPtr<ID2D1Factory> d2d_;
    HDC dc_ = nullptr;
    HBITMAP bitmap_ = nullptr;
    DWORD* bits_ = nullptr;
    std::vector<Covered> covers_;
    std::vector<RECT> boxes_;
};

}  // namespace overlay::canvas

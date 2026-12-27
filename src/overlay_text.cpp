// SPDX-License-Identifier: GPL-3.0-or-later
// Text in the overlay: builds styled text, draws it, and converts coordinates to source positions.
#include <algorithm>
#include <cstring>

#include "markdown.h"
#include "overlay.h"
#include "overlay_color.h"

namespace overlay {

namespace text {

std::wstring Widen(const char* s, size_t length, UINT cp) {
    wchar_t buf[64];
    const int n = MultiByteToWideChar(cp, 0, s, static_cast<int>(length), buf, 64);
    return std::wstring(buf, static_cast<size_t>(std::max(n, 0)));
}

size_t CharLength(const std::string& s, size_t p, size_t end, UINT cp) {
    const auto c = static_cast<unsigned char>(s[p]);
    size_t n = 1;
    if (cp == CP_UTF8) n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
    else if (IsDBCSLeadByteEx(cp, c)) n = 2;
    return std::min(n, end - p);
}

}  // namespace text

void Overlay::SetFont(IDWriteTextLayout* layout, int style, bool header, DWRITE_TEXT_RANGE range) const {
    char name[LF_FACESIZE * 4] = {};
    wchar_t family[LF_FACESIZE] = {};
    Sci(SCI_STYLEGETFONT, style, reinterpret_cast<sptr_t>(name));
    MultiByteToWideChar(CP_UTF8, 0, name, -1, family, LF_FACESIZE);
    const auto points = static_cast<float>(Sci(SCI_STYLEGETSIZEFRACTIONAL, style)) / SC_FONT_SIZE_MULTIPLIER + zoom_;
    layout->SetFontFamilyName(family, range);
    layout->SetFontSize(std::max(2.f, points) * dpi_ / 72, range);
    layout->SetFontWeight(header ? DWRITE_FONT_WEIGHT_BOLD
                                 : static_cast<DWRITE_FONT_WEIGHT>(Sci(SCI_STYLEGETWEIGHT, style)), range);
    layout->SetFontStyle(Sci(SCI_STYLEGETITALIC, style) ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, range);
    layout->SetUnderline(Sci(SCI_STYLEGETUNDERLINE, style) != 0, range);
    layout->SetStrikethrough(style == markdown::Strike, range);
}

Overlay::ComPtr<IDWriteTextLayout> Overlay::MakeLayout(const std::wstring& text) const {
    wchar_t locale[LOCALE_NAME_MAX_LENGTH] = {};
    GetUserDefaultLocaleName(locale, LOCALE_NAME_MAX_LENGTH);  // used to choose fallback fonts, for example for Korean
    ComPtr<IDWriteTextFormat> format;
    ComPtr<IDWriteTextLayout> layout;
    if (FAILED(dwrite_->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                         DWRITE_FONT_STRETCH_NORMAL, 12, locale, &format)))
        return nullptr;
    format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    dwrite_->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), format.Get(), 1e5f, 1e3f, &layout);
    return layout;
}

Overlay::CellText Overlay::BuildText(const std::string& line, const table::Cell& cell, const std::string& styles,
                                         bool header, bool tableCell) const {
    CellText out;
    out.source = cell;
    const auto codepage = static_cast<UINT>(Sci(SCI_GETCODEPAGE));
    const UINT cp = codepage ? codepage : GetACP();

    int last = -1;
    for (size_t p = cell.begin; p < cell.end;) {
        int style = static_cast<unsigned char>(styles[p - cell.begin]);
        const auto* entity = markdown::EntityOf(style);
        if (entity) style = entity->base;
        const size_t n = text::CharLength(line, p, cell.end, cp);
        std::wstring text;
        if (tableCell && line[p] == '\\' && p + 1 < cell.end && line[p + 1] == '|') {
            // the mark used to write '|' in a cell is not shown inside code either
        } else if (entity) {
            text = text::Widen(entity->glyph.data(), entity->glyph.size(), CP_UTF8);
        } else if (Sci(SCI_STYLEGETVISIBLE, style)) {
            text = line[p] == '\t' ? L" " : text::Widen(line.data() + p, n, cp);
        } else if (style != last) {
            char rep[64] = {};
            Sci(SCI_STYLEGETINVISIBLEREPRESENTATION, style, reinterpret_cast<sptr_t>(rep));
            text = text::Widen(rep, strlen(rep), cp);
        }
        if (!text.empty()) {
            const auto length = static_cast<UINT32>(text.size());
            if (out.runs.empty() || out.runs.back().style != style)
                out.runs.push_back({style, static_cast<UINT32>(out.text.size()), 0});
            out.runs.back().length += length;
            out.src.insert(out.src.end(), length, p);
            out.text += text;
        }
        last = style;
        p += n;
    }
    if (out.text.empty() || !(out.layout = MakeLayout(out.text))) return out;
    for (const Run& run : out.runs) SetFont(out.layout.Get(), run.style, header, {run.begin, run.length});
    // Fix the line spacing so that all cells share a baseline even when fallback fonts are mixed in.
    out.layout->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM, static_cast<float>(lineHeight_), baseline_);
    DWRITE_TEXT_METRICS metrics{};
    out.layout->GetMetrics(&metrics);
    out.width = static_cast<int>(metrics.widthIncludingTrailingWhitespace + 0.999f);
    return out;
}

Overlay::Ink Overlay::MeasureInk(IDWriteTextLayout* layout) {
    DWRITE_OVERHANG_METRICS over{};
    if (FAILED(layout->GetOverhangMetrics(&over))) return {};
    return {-over.top, layout->GetMaxHeight() + over.bottom};
}

void Overlay::DrawContent(const CellText& cell, const Placement& at, const D2D1_RECT_F& clip, COLORREF bg, Sci_Position start) {
    target_->PushAxisAlignedClip(clip, D2D1_ANTIALIAS_MODE_ALIASED);
    target_->SetTransform(D2D1::Matrix3x2F::Scale(at.scale, at.scale) * D2D1::Matrix3x2F::Translation(at.x, at.y));
    for (const Run& run : cell.runs) {
        const DWRITE_TEXT_RANGE range{run.begin, run.length};
        const auto back = static_cast<COLORREF>(Sci(SCI_STYLEGETBACK, run.style));
        DWRITE_HIT_TEST_METRICS boxes[32];
        UINT32 count = 0;
        if (back != bg && SUCCEEDED(cell.layout->HitTestTextRange(run.begin, run.length, 0, 0, boxes, 32, &count)))
            for (UINT32 i = 0; i < count; ++i)
                Fill(boxes[i].left, boxes[i].top, boxes[i].left + boxes[i].width, boxes[i].top + boxes[i].height, back);
        ComPtr<ID2D1SolidColorBrush> brush;
        target_->CreateSolidColorBrush(Color(static_cast<COLORREF>(Sci(SCI_STYLEGETFORE, run.style))), &brush);
        cell.layout->SetDrawingEffect(brush.Get(), range);
    }
    if (start >= 0) DrawSelected(cell, start);
    brush_->SetColor(Color(static_cast<COLORREF>(Sci(SCI_STYLEGETFORE, STYLE_DEFAULT))));
    target_->DrawTextLayout({0, 0}, cell.layout.Get(), brush_.Get());
    target_->SetTransform(D2D1::Matrix3x2F::Identity());
    target_->PopAxisAlignedClip();
}

// Byte position in the source line of the character at the given screen coordinates
Sci_Position Overlay::PositionAt(const CellText& cell, const Placement& at, POINT pt, Sci_Position& on) const {
    BOOL trailing = FALSE, onText = FALSE;
    DWRITE_HIT_TEST_METRICS m{};
    cell.layout->HitTestPoint((static_cast<float>(pt.x) - at.x) / at.scale, (static_cast<float>(pt.y) - at.y) / at.scale,
                              &trailing, &onText, &m);
    on = onText && m.textPosition < cell.src.size() ? static_cast<Sci_Position>(cell.src[m.textPosition]) : -1;
    const size_t i = m.textPosition + (trailing ? m.length : 0);
    return static_cast<Sci_Position>(i < cell.src.size() ? cell.src[i] : cell.source.end);
}

}  // namespace overlay

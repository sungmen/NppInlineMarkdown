// SPDX-License-Identifier: GPL-3.0-or-later
#include "overlay/text.h"

#include <algorithm>

#include "common/encoding.h"
#include "markdown/entity.h"
#include "markdown/markdown.h"
#include "overlay/selection.h"

namespace overlay::text {
namespace {

size_t CharLength(const std::string& s, size_t p, size_t end, UINT cp) {
    const auto c = static_cast<unsigned char>(s[p]);
    size_t n = 1;
    if (cp == CP_UTF8) n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
    else if (IsDBCSLeadByteEx(cp, c)) n = 2;
    return std::min(n, end - p);
}

// Draws nothing, and only notes where the underlines are. It lives on the stack, so nothing counts its references.
class UnderlineFinder final : public IDWriteTextRenderer {
public:
    float bottom = 0;

    IFACEMETHODIMP DrawUnderline(void*, FLOAT, FLOAT y, const DWRITE_UNDERLINE* line, IUnknown*) override {
        bottom = std::max(bottom, y + line->offset + line->thickness);
        return S_OK;
    }
    IFACEMETHODIMP DrawGlyphRun(void*, FLOAT, FLOAT, DWRITE_MEASURING_MODE, const DWRITE_GLYPH_RUN*, const DWRITE_GLYPH_RUN_DESCRIPTION*, IUnknown*) override { return S_OK; }
    IFACEMETHODIMP DrawStrikethrough(void*, FLOAT, FLOAT, const DWRITE_STRIKETHROUGH*, IUnknown*) override { return S_OK; }
    IFACEMETHODIMP DrawInlineObject(void*, FLOAT, FLOAT, IDWriteInlineObject*, BOOL, BOOL, IUnknown*) override { return S_OK; }
    IFACEMETHODIMP IsPixelSnappingDisabled(void*, BOOL* disabled) override {
        *disabled = FALSE;
        return S_OK;
    }
    IFACEMETHODIMP GetCurrentTransform(void*, DWRITE_MATRIX* transform) override {
        *transform = {1, 0, 0, 1, 0, 0};
        return S_OK;
    }
    IFACEMETHODIMP GetPixelsPerDip(void*, FLOAT* pixels) override {
        *pixels = 1;
        return S_OK;
    }
    IFACEMETHODIMP QueryInterface(REFIID, void** object) override {
        *object = nullptr;
        return E_NOINTERFACE;
    }
    IFACEMETHODIMP_(ULONG) AddRef() override { return 1; }
    IFACEMETHODIMP_(ULONG) Release() override { return 1; }
};

}  // namespace

void SetFont(const canvas::Canvas& canvas, IDWriteTextLayout* layout, int style, bool header, DWRITE_TEXT_RANGE range) {
    char name[LF_FACESIZE * 4] = {};
    canvas(SCI_STYLEGETFONT, style, reinterpret_cast<sptr_t>(name));
    const auto points = static_cast<float>(canvas(SCI_STYLEGETSIZEFRACTIONAL, style)) / SC_FONT_SIZE_MULTIPLIER + canvas.zoom;
    layout->SetFontFamilyName(common::encoding::ToWide(name).c_str(), range);
    layout->SetFontSize(std::max(2.f, points) * canvas.dpi / 72, range);
    layout->SetFontWeight(header ? DWRITE_FONT_WEIGHT_BOLD
                                 : static_cast<DWRITE_FONT_WEIGHT>(canvas(SCI_STYLEGETWEIGHT, style)), range);
    layout->SetFontStyle(canvas(SCI_STYLEGETITALIC, style) ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, range);
    layout->SetUnderline(canvas(SCI_STYLEGETUNDERLINE, style) != 0, range);
    layout->SetStrikethrough(style == markdown::Strike, range);
}

canvas::ComPtr<IDWriteTextLayout> MakeLayout(const canvas::Canvas& canvas, const std::wstring& text) {
    wchar_t locale[LOCALE_NAME_MAX_LENGTH] = {};
    GetUserDefaultLocaleName(locale, LOCALE_NAME_MAX_LENGTH);  // used to choose fallback fonts, for example for Korean
    canvas::ComPtr<IDWriteTextFormat> format;
    canvas::ComPtr<IDWriteTextLayout> layout;
    if (FAILED(canvas.dwrite->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                               DWRITE_FONT_STRETCH_NORMAL, 12, locale, &format)))
        return nullptr;
    format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    canvas.dwrite->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), format.Get(), 1e5f, 1e3f, &layout);
    return layout;
}

// All cells of a row share a baseline, even when fallback fonts are mixed in.
void SetLines(const canvas::Canvas& canvas, IDWriteTextLayout* layout) {
    layout->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM, static_cast<float>(canvas.lineHeight), canvas.baseline);
}

Content Build(const canvas::Canvas& canvas, const std::string& line, const markdown::table::Cell& part, const std::string& styles, bool header, bool tableCell) {
    Content out;
    out.source = part;
    const UINT cp = canvas.CodePage();

    int last = -1;
    for (size_t p = part.begin; p < part.end;) {
        int style = static_cast<unsigned char>(styles[p - part.begin]);
        const auto* entity = markdown::entity::EntityOf(style);
        if (entity) style = entity->base;
        const size_t n = CharLength(line, p, part.end, cp);
        std::wstring text;
        if (tableCell && line[p] == '\\' && p + 1 < part.end && line[p + 1] == '|') {
            // the mark used to write '|' in a cell is not shown inside code either
        } else if (entity) {
            text = common::encoding::ToWide(entity->glyph);
        } else if (canvas(SCI_STYLEGETVISIBLE, style)) {
            text = line[p] == '\t' ? L" " : common::encoding::ToWide({line.data() + p, n}, cp);
        } else if (style != last) {
            char rep[64] = {};
            canvas(SCI_STYLEGETINVISIBLEREPRESENTATION, style, reinterpret_cast<sptr_t>(rep));
            text = common::encoding::ToWide(rep, cp);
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
    if (out.text.empty() || !(out.layout = MakeLayout(canvas, out.text))) return out;
    for (const Run& run : out.runs) SetFont(canvas, out.layout.Get(), run.style, header, {run.begin, run.length});
    SetLines(canvas, out.layout.Get());
    DWRITE_TEXT_METRICS metrics{};
    out.layout->GetMetrics(&metrics);
    out.width = static_cast<int>(metrics.widthIncludingTrailingWhitespace + 0.999f);
    return out;
}

Ink MeasureInk(IDWriteTextLayout* layout) {
    DWRITE_OVERHANG_METRICS over{};
    if (FAILED(layout->GetOverhangMetrics(&over))) return {};
    return {-over.top, layout->GetMaxHeight() + over.bottom};
}

float UnderlineBottom(IDWriteTextLayout* layout) {
    UnderlineFinder finder;
    layout->Draw(nullptr, &finder, 0, 0);
    return finder.bottom;
}

void Draw(canvas::Canvas& canvas, const Content& content, const Placement& at, const D2D1_RECT_F& clip, COLORREF back, Sci_Position start) {
    canvas.target->PushAxisAlignedClip(clip, D2D1_ANTIALIAS_MODE_ALIASED);
    canvas.target->SetTransform(D2D1::Matrix3x2F::Scale(at.scale, at.scale) * D2D1::Matrix3x2F::Translation(at.x, at.y));
    for (const Run& run : content.runs) {
        const DWRITE_TEXT_RANGE range{run.begin, run.length};
        const auto own = static_cast<COLORREF>(canvas(SCI_STYLEGETBACK, run.style));
        DWRITE_HIT_TEST_METRICS boxes[32];
        UINT32 count = 0;
        if (own != back && SUCCEEDED(content.layout->HitTestTextRange(run.begin, run.length, 0, 0, boxes, 32, &count)))
            for (UINT32 i = 0; i < count; ++i)
                canvas.Fill(boxes[i].left, boxes[i].top, boxes[i].left + boxes[i].width, boxes[i].top + boxes[i].height, own);
        canvas::ComPtr<ID2D1SolidColorBrush> brush;
        canvas.target->CreateSolidColorBrush(canvas::Color(static_cast<COLORREF>(canvas(SCI_STYLEGETFORE, run.style))), &brush);
        content.layout->SetDrawingEffect(brush.Get(), range);
    }
    if (start >= 0) selection::Draw(canvas, content, start);
    canvas.brush->SetColor(canvas::Color(static_cast<COLORREF>(canvas(SCI_STYLEGETFORE, STYLE_DEFAULT))));
    canvas.target->DrawTextLayout({0, 0}, content.layout.Get(), canvas.brush.Get());
    canvas.target->SetTransform(D2D1::Matrix3x2F::Identity());
    canvas.target->PopAxisAlignedClip();
}

Sci_Position PositionAt(const Content& content, const Placement& at, POINT pt, Sci_Position& on) {
    BOOL trailing = FALSE, onText = FALSE;
    DWRITE_HIT_TEST_METRICS m{};
    content.layout->HitTestPoint((static_cast<float>(pt.x) - at.x) / at.scale, (static_cast<float>(pt.y) - at.y) / at.scale,
                                 &trailing, &onText, &m);
    on = onText && m.textPosition < content.src.size() ? static_cast<Sci_Position>(content.src[m.textPosition]) : -1;
    const size_t i = m.textPosition + (trailing ? m.length : 0);
    return static_cast<Sci_Position>(i < content.src.size() ? content.src[i] : content.source.end);
}

}  // namespace overlay::text

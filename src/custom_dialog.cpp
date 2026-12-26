// SPDX-License-Identifier: GPL-3.0-or-later
#include "custom_dialog.h"

#include <commdlg.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <iterator>
#include <utility>

#include "Notepad_plus_msgs.h"
#include "custom_dialog_ids.h"
#include "custom_items.h"

namespace custom {
namespace dialog {

const wchar_t* Tr(const wchar_t* en, const wchar_t* ko) { return Korean() ? ko : en; }

std::string Narrow(const std::wstring& s) {
    std::string out(s.size() * 3, '\0');
    out.resize(static_cast<size_t>(std::max(0, WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()),
                                                                 out.data(), static_cast<int>(out.size()), nullptr, nullptr))));
    return out;
}

std::wstring Widen(const std::string& s) {
    std::wstring out(s.size(), L'\0');
    out.resize(static_cast<size_t>(std::max(0, MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()),
                                                                 out.data(), static_cast<int>(out.size())))));
    return out;
}

// Scintilla can draw at most one character (4 bytes in UTF-8) in place of a symbol.
bool SingleGlyph(std::wstring& s) {
    std::erase_if(s, [](wchar_t c) { return c <= L' ' || c == 0xFE0E || c == 0xFE0F; });
    if (s.size() == 1) return !IS_HIGH_SURROGATE(s[0]) && !IS_LOW_SURROGATE(s[0]);
    return s.size() == 2 && IS_SURROGATE_PAIR(s[0], s[1]);
}

class Dialog {
public:
    explicit Dialog(const Host& host) : host_(host) {}

    std::string editElement;

    static INT_PTR CALLBACK Proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
        if (msg == WM_INITDIALOG) {
            SetWindowLongPtrW(h, DWLP_USER, l);
            reinterpret_cast<Dialog*>(l)->Init(h);
            return TRUE;
        }
        auto* self = reinterpret_cast<Dialog*>(GetWindowLongPtrW(h, DWLP_USER));
        if (!self) return FALSE;
        switch (msg) {
        case WM_COMMAND: return self->Command(LOWORD(w), HIWORD(w));
        case WM_DRAWITEM: self->DrawItem(*reinterpret_cast<const DRAWITEMSTRUCT*>(l)); return TRUE;
        case WM_DESTROY:
            if (self->glyphFont_) DeleteObject(self->glyphFont_);
            self->glyphFont_ = nullptr;
            return TRUE;
        }
        return FALSE;
    }

private:
    HWND Ctl(int id) const { return GetDlgItem(hwnd_, id); }
    LRESULT Send(int id, UINT msg, WPARAM w = 0, LPARAM l = 0) const { return SendDlgItemMessageW(hwnd_, id, msg, w, l); }
    const theme::Theme& Theme() const { return *host_.theme; }
    COLORREF Resolve(const std::string& name) const { return Theme().Resolve(name, host_.dark, host_.fg, host_.bg); }

    void Init(HWND h) {
        hwnd_ = h;
        SetWindowTextW(h, Tr(L"NppInlineMarkdown - Custom", L"NppInlineMarkdown - 사용자 설정"));
        const std::pair<int, const wchar_t*> texts[] = {
            {IDC_GLYPH_LABEL, Tr(L"&Symbol", L"기호(&S)")},
            {IDC_INPUT_LABEL, Tr(L"&Other symbol", L"직접 입력(&O)")},
            {IDC_INPUT_APPLY, Tr(L"&Apply", L"적용(&A)")},
            {IDC_FORE_LABEL, Tr(L"Text &color", L"글자 색(&C)")},
            {IDC_FORE_PICK, Tr(L"More...", L"다른 색...")},
            {IDC_BACK_LABEL, Tr(L"&Background", L"배경 색(&B)")},
            {IDC_BACK_PICK, Tr(L"More...", L"다른 색...")},
            {IDC_SCALE_LABEL, Tr(L"Text si&ze", L"글자 크기(&Z)")},
            {IDC_RESET, Tr(L"&Reset this item", L"이 항목 초기화(&R)")},
            {IDC_EDIT_JSON, Tr(L"Edit in &JSON", L"JSON에서 수정(&J)")},
            {IDCANCEL, Tr(L"Close", L"닫기")},
        };
        for (const auto& [id, text] : texts) SetDlgItemTextW(h, id, text);

        // Draw in the editor font so that the choices look the same as in the editor.
        LOGFONTW font{};
        GetObjectW(reinterpret_cast<HFONT>(SendMessageW(h, WM_GETFONT, 0, 0)), sizeof font, &font);
        font.lfHeight = font.lfHeight * 3 / 2;
        wcsncpy_s(font.lfFaceName, host_.font.c_str(), _TRUNCATE);
        glyphFont_ = CreateFontIndirectW(&font);
        const int cell = std::abs(static_cast<int>(font.lfHeight)) * 2;
        Send(IDC_GLYPHS, LB_SETITEMHEIGHT, 0, cell * 4 / 5);
        Send(IDC_GLYPHS, LB_SETCOLUMNWIDTH, static_cast<WPARAM>(cell));
        Send(IDC_INPUT, EM_LIMITTEXT, 8);

        for (size_t i = 0; i < Items().size(); ++i) Send(IDC_ITEMS, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L""));
        FillNames();
        Send(IDC_ITEMS, LB_SETCURSEL, 0);
        Fill();
        SendMessageW(host_.npp, NPPM_DARKMODESUBCLASSANDTHEME, NppDarkMode::dmfInit, reinterpret_cast<LPARAM>(h));
    }

    // Leave out symbols missing from the editor font, which could be drawn in another font or broken.
    void RemoveUnsupported(std::vector<std::wstring>& glyphs) const {
        const HDC dc = GetDC(hwnd_);
        const HGDIOBJ old = SelectObject(dc, glyphFont_);
        std::erase_if(glyphs, [&](const std::wstring& glyph) {
            WORD index = 0xFFFF;
            GetGlyphIndicesW(dc, glyph.c_str(), 1, &index, GGI_MARK_NONEXISTING_GLYPHS);
            return glyph[0] >= 0x80 && index == 0xFFFF;
        });
        SelectObject(dc, old);
        ReleaseDC(hwnd_, dc);
    }

    // Mark items that have custom settings with an asterisk.
    void FillNames() {
        const auto top = Send(IDC_ITEMS, LB_GETTOPINDEX), selected = Send(IDC_ITEMS, LB_GETCURSEL);
        SendMessageW(Ctl(IDC_ITEMS), WM_SETREDRAW, FALSE, 0);
        Send(IDC_ITEMS, LB_RESETCONTENT);
        for (const Item& item : Items()) {
            std::wstring name = Tr(item.en, item.ko);
            if (Theme().IsCustom(item.element)) name += L" *";
            Send(IDC_ITEMS, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name.c_str()));
        }
        Send(IDC_ITEMS, LB_SETCURSEL, static_cast<WPARAM>(selected));
        Send(IDC_ITEMS, LB_SETTOPINDEX, static_cast<WPARAM>(top));
        SendMessageW(Ctl(IDC_ITEMS), WM_SETREDRAW, TRUE, 0);
        InvalidateRect(Ctl(IDC_ITEMS), nullptr, TRUE);
    }

    // Fill the right side with the current values of the selected item.
    void Fill() {
        const auto index = Send(IDC_ITEMS, LB_GETCURSEL);
        item_ = &Items()[index >= 0 && index < static_cast<LRESULT>(Items().size()) ? index : 0];
        const std::wstring glyph = Widen(Theme().Glyph(item_->element));

        glyphs_ = Candidates(*item_);
        RemoveUnsupported(glyphs_);
        if (!glyphs_.empty()) {
            if (!glyph.empty() && std::find(glyphs_.begin(), glyphs_.end(), glyph) == glyphs_.end())
                glyphs_.insert(glyphs_.begin(), glyph);
            glyphs_.emplace_back();  // no symbol
        }
        Send(IDC_GLYPHS, LB_RESETCONTENT);
        for (const std::wstring& g : glyphs_)
            Send(IDC_GLYPHS, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(g.empty() ? Tr(L"None", L"없음") : IsBox(g) ? Tr(L"Box", L"상자") : g.c_str()));
        const auto found = std::find(glyphs_.begin(), glyphs_.end(), glyph);
        if (found != glyphs_.end()) Send(IDC_GLYPHS, LB_SETCURSEL, static_cast<WPARAM>(found - glyphs_.begin()));
        SetDlgItemTextW(hwnd_, IDC_INPUT, glyphs_.empty() || IsBox(glyph) ? L"" : glyph.c_str());
        for (const int id : {IDC_GLYPH_LABEL, IDC_GLYPHS, IDC_INPUT_LABEL, IDC_INPUT, IDC_INPUT_APPLY})
            EnableWindow(Ctl(id), !glyphs_.empty());

        FillColors(IDC_FORE, foreColors_, "color", "fg");
        FillColors(IDC_BACK, backColors_, "background", "bg");
        // The overlay draws the table lines itself, so they have no background color.
        const bool hasBack = std::string(item_->element) != "tableLine";
        for (const int id : {IDC_BACK_LABEL, IDC_BACK, IDC_BACK_PICK}) EnableWindow(Ctl(id), hasBack);
        FillScales();
        EnableWindow(Ctl(IDC_RESET), Theme().IsCustom(item_->element));
        InvalidateRect(Ctl(IDC_PREVIEW), nullptr, TRUE);
    }

    void FillScales() {
        const bool heading = item_->kind == Kind::Heading;
        const int current = Theme().Scale(item_->element);
        scales_ = {100, 115, 130, 145, 160, 180, 200};
        if (std::find(scales_.begin(), scales_.end(), current) == scales_.end()) {
            scales_.push_back(current);
            std::sort(scales_.begin(), scales_.end());
        }
        Send(IDC_SCALE, CB_RESETCONTENT);
        for (const int scale : scales_)
            Send(IDC_SCALE, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>((std::to_wstring(scale) + L"%").c_str()));
        if (heading)
            Send(IDC_SCALE, CB_SETCURSEL, static_cast<WPARAM>(std::find(scales_.begin(), scales_.end(), current) - scales_.begin()));
        for (const int id : {IDC_SCALE_LABEL, IDC_SCALE}) EnableWindow(Ctl(id), heading);
    }

    void FillColors(int id, std::vector<std::string>& colors, const char* key, const char* fallback) {
        std::string current = Theme().Value(item_->element, key);
        if (current.empty()) current = fallback;
        colors = Theme().Palette();
        colors.insert(colors.end(), {"fg", "dim"});
        if (id == IDC_BACK) colors.insert(colors.begin(), "bg");
        auto found = std::find(colors.begin(), colors.end(), current);
        if (found == colors.end()) found = colors.insert(colors.end(), current);
        Send(id, CB_RESETCONTENT);
        for (const std::string& color : colors) {
            std::wstring name = Widen(color);
            if (color == "bg") name = Tr(L"none", L"없음");
            else if (Korean())
                for (const auto& [en, ko] : ColorNames())
                    if (color == en) name = ko;
            Send(id, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name.c_str()));
        }
        Send(id, CB_SETCURSEL, static_cast<WPARAM>(found - colors.begin()));
    }

    void Save(const std::vector<theme::Change>& changes) {
        host_.save(hwnd_, item_->element, changes);
        FillNames();
        Fill();
    }

    static bool IsBox(const std::wstring& glyph) { return glyph == L"box"; }

    // A picture of the checkbox that the overlay draws
    void DrawBox(HDC dc, int left, const RECT& row, int size, COLORREF color, COLORREF back) const {
        const int top = (row.top + row.bottom - size) / 2;
        const bool checked = item_->kind == Kind::Checked;
        const HPEN border = CreatePen(PS_SOLID, 1, color), mark = CreatePen(PS_SOLID, std::max(1, size / 7), back);
        const HBRUSH fill = CreateSolidBrush(checked ? color : back);
        const HGDIOBJ oldPen = SelectObject(dc, border), oldBrush = SelectObject(dc, fill);
        RoundRect(dc, left, top, left + size, top + size, size * 2 / 5, size * 2 / 5);
        if (checked) {
            SelectObject(dc, mark);
            const POINT points[] = {{left + size * 22 / 100, top + size * 53 / 100}, {left + size * 42 / 100, top + size * 73 / 100},
                                    {left + size * 79 / 100, top + size * 29 / 100}};
            Polyline(dc, points, 3);
        }
        SelectObject(dc, oldPen);
        SelectObject(dc, oldBrush);
        for (const HGDIOBJ object : {HGDIOBJ(border), HGDIOBJ(mark), HGDIOBJ(fill)}) DeleteObject(object);
    }

    void SaveGlyph(const std::wstring& glyph) {
        const std::string value = Narrow(glyph);
        if (value == Theme().Glyph(item_->element)) return;
        // The symbol disappears only if the fallback character is empty too.
        std::vector<theme::Change> changes{{"glyph", value}};
        if (value.empty()) changes.push_back({"fallback", ""});
        else if (Theme().Fallback(item_->element).empty()) changes.push_back({"fallback", std::nullopt});
        Save(changes);
    }

    void SaveColor(int id, const std::string& color) {
        if (id == IDC_FORE) {
            Save({{"color", color}});
            return;
        }
        // A background picked by hand is used as is; a named color is painted lightly so that the text stays readable.
        std::vector<theme::Change> changes{{"background", color}};
        if (color[0] == '#') {
            changes.push_back({"tint", "100"});
        } else if (color != "bg") {
            const bool noBase = Theme().Base(item_->element, "tint").empty();
            const std::string tint = Theme().Value(item_->element, "tint");
            if (tint.empty() || tint == "100")
                changes.push_back({"tint", noBase ? std::optional<std::string>("14") : std::nullopt});
        }
        Save(changes);
    }

    void PickColor(int id) {
        static COLORREF saved[16] = {};
        CHOOSECOLORW choose{};
        choose.lStructSize = sizeof choose;
        choose.hwndOwner = hwnd_;
        choose.lpCustColors = saved;
        choose.Flags = CC_FULLOPEN | CC_RGBINIT;
        choose.rgbResult = id == IDC_FORE ? Theme().Fore(item_->element, host_.dark, host_.fg, host_.bg)
                                          : Theme().Back(item_->element, host_.dark, host_.fg, host_.bg);
        if (!ChooseColorW(&choose)) return;
        char hex[8];
        std::snprintf(hex, sizeof hex, "#%02X%02X%02X", GetRValue(choose.rgbResult), GetGValue(choose.rgbResult),
                      GetBValue(choose.rgbResult));
        SaveColor(id, hex);
    }

    // Write all current values to custom so that they can be edited directly in the JSON.
    void EditJson() {
        std::vector<theme::Change> changes;
        for (const char* key : {"color", "background", "tint", "glyph", "scale"}) {
            if (std::string(key) == "glyph" && glyphs_.empty()) continue;
            const std::string value = Theme().Value(item_->element, key);
            if (!value.empty()) changes.push_back({key, value});
        }
        if (!host_.save(hwnd_, item_->element, changes)) return;
        editElement = item_->element;
        EndDialog(hwnd_, IDOK);
    }

    INT_PTR Command(int id, int code) {
        switch (id) {
        case IDCANCEL: EndDialog(hwnd_, id); return TRUE;
        case IDC_ITEMS:
            if (code == LBN_SELCHANGE) Fill();
            return TRUE;
        case IDC_GLYPHS:
            if (code == LBN_SELCHANGE) {
                const auto i = static_cast<size_t>(Send(IDC_GLYPHS, LB_GETCURSEL));
                if (i < glyphs_.size()) SaveGlyph(std::wstring(glyphs_[i]));
            }
            return TRUE;
        case IDC_INPUT_APPLY: {
            wchar_t text[16] = {};
            GetDlgItemTextW(hwnd_, IDC_INPUT, text, static_cast<int>(std::size(text)));
            std::wstring glyph = text;
            if (SingleGlyph(glyph)) {
                SaveGlyph(glyph);
            } else {
                MessageBoxW(hwnd_, Tr(L"Enter exactly one character.", L"기호는 한 글자만 입력할 수 있습니다."),
                            L"NppInlineMarkdown", MB_OK | MB_ICONINFORMATION);
                SetFocus(Ctl(IDC_INPUT));
            }
            return TRUE;
        }
        case IDC_FORE:
        case IDC_BACK:
            if (code == CBN_SELCHANGE) {
                const auto& colors = id == IDC_FORE ? foreColors_ : backColors_;
                const auto i = static_cast<size_t>(Send(id, CB_GETCURSEL));
                if (i < colors.size()) SaveColor(id, std::string(colors[i]));
            }
            return TRUE;
        case IDC_SCALE:
            if (code == CBN_SELCHANGE) {
                const auto i = static_cast<size_t>(Send(id, CB_GETCURSEL));
                if (i < scales_.size()) Save({{"scale", std::to_string(scales_[i])}});
            }
            return TRUE;
        case IDC_FORE_PICK: PickColor(IDC_FORE); return TRUE;
        case IDC_BACK_PICK: PickColor(IDC_BACK); return TRUE;
        case IDC_RESET: Save({}); return TRUE;
        case IDC_EDIT_JSON: EditJson(); return TRUE;
        }
        return FALSE;
    }

    static void FillRectColor(HDC dc, const RECT& rc, COLORREF color) {
        SetDCBrushColor(dc, color);
        FillRect(dc, &rc, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    }

    void DrawItem(const DRAWITEMSTRUCT& d) {
        if (d.CtlID == IDC_PREVIEW) {
            DrawPreview(d);
            return;
        }
        // NppDarkMode::Colors: background, softer, hot, pure background, error, text, darker text, disabled text, ...
        std::array<COLORREF, 12> npp{};
        const bool dark = SendMessageW(host_.npp, NPPM_ISDARKMODEENABLED, 0, 0) &&
                          SendMessageW(host_.npp, NPPM_GETDARKMODECOLORS, sizeof npp, reinterpret_cast<LPARAM>(npp.data()));
        const bool selected = (d.itemState & ODS_SELECTED) != 0, disabled = (d.itemState & ODS_DISABLED) != 0;
        const COLORREF back = selected && !disabled ? GetSysColor(COLOR_HIGHLIGHT)
                              : dark ? npp[1] : GetSysColor(disabled ? COLOR_BTNFACE : COLOR_WINDOW);
        const COLORREF text = disabled ? (dark ? npp[7] : GetSysColor(COLOR_GRAYTEXT))
                              : selected ? GetSysColor(COLOR_HIGHLIGHTTEXT) : dark ? npp[5] : GetSysColor(COLOR_WINDOWTEXT);
        const int state = SaveDC(d.hDC);
        RECT rc = d.rcItem;
        FillRectColor(d.hDC, rc, back);
        SetBkMode(d.hDC, TRANSPARENT);
        SetTextColor(d.hDC, text);
        if (d.CtlID == IDC_GLYPHS && d.itemID < glyphs_.size()) {
            const std::wstring& glyph = glyphs_[d.itemID];
            if (IsBox(glyph)) {
                const int size = (rc.bottom - rc.top) * 3 / 5;
                DrawBox(d.hDC, (rc.left + rc.right - size) / 2, rc, size, text, back);
            } else {
                if (!glyph.empty()) SelectObject(d.hDC, glyphFont_);
                DrawTextW(d.hDC, glyph.empty() ? Tr(L"None", L"없음") : glyph.c_str(), -1, &rc,
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            }
        } else if (d.CtlID == IDC_FORE || d.CtlID == IDC_BACK) {
            const auto& colors = d.CtlID == IDC_FORE ? foreColors_ : backColors_;
            if (d.itemID < colors.size()) {
                const int gap = (rc.bottom - rc.top) / 6;
                RECT box{rc.left + gap, rc.top + gap, rc.left + gap + (rc.bottom - rc.top), rc.bottom - gap};
                FillRectColor(d.hDC, box, text);
                InflateRect(&box, -1, -1);
                FillRectColor(d.hDC, box, disabled ? back : Resolve(colors[d.itemID]));
                wchar_t name[64] = {};
                if (Send(static_cast<int>(d.CtlID), CB_GETLBTEXTLEN, d.itemID) < static_cast<LRESULT>(std::size(name)))
                    Send(static_cast<int>(d.CtlID), CB_GETLBTEXT, d.itemID, reinterpret_cast<LPARAM>(name));
                rc.left = box.right + gap * 2;
                DrawTextW(d.hDC, name, -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
            }
        }
        RestoreDC(d.hDC, state);
        if (d.itemState & ODS_FOCUS) DrawFocusRect(d.hDC, &d.rcItem);
    }

    void DrawPreview(const DRAWITEMSTRUCT& d) const {
        const int state = SaveDC(d.hDC);
        RECT rc = d.rcItem;
        const COLORREF fore = Theme().Fore(item_->element, host_.dark, host_.fg, host_.bg);
        FillRectColor(d.hDC, rc, theme::Mix(host_.bg, host_.fg, 40));
        InflateRect(&rc, -1, -1);
        FillRectColor(d.hDC, rc, Theme().Back(item_->element, host_.dark, host_.fg, host_.bg));
        LOGFONTW font{};
        GetObjectW(glyphFont_, sizeof font, &font);
        font.lfHeight = MulDiv(font.lfHeight, Theme().Scale(item_->element), 100);
        const HFONT scaled = CreateFontIndirectW(&font);
        SelectObject(d.hDC, scaled);
        SetBkMode(d.hDC, TRANSPARENT);
        const std::wstring glyph = glyphs_.empty() ? L"" : Widen(Theme().Glyph(item_->element));
        const std::wstring name = Tr(item_->en, item_->ko);
        // Some elements, unlike symbols, are shown in the body text color.
        const bool sameColor = glyphs_.empty() || item_->kind == Kind::Heading || item_->kind == Kind::Link ||
                               item_->kind == Kind::Callout;
        const auto draw = [&](const std::wstring& text, COLORREF color) {
            RECT size{};
            SetTextColor(d.hDC, color);
            DrawTextW(d.hDC, text.c_str(), -1, &size, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
            DrawTextW(d.hDC, text.c_str(), -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            rc.left += size.right;
        };
        rc.left += 8;
        if (item_->kind == Kind::Rule) {
            std::wstring rule;
            for (int i = 0; i < 40; ++i) rule += glyph;
            draw(rule, fore);
        } else if (item_->kind == Kind::Link) {
            draw(name, fore);
            draw(glyph, fore);
        } else {
            if (IsBox(glyph)) {
                const int size = (rc.bottom - rc.top) * 2 / 5;
                DrawBox(d.hDC, rc.left, rc, size, fore, Theme().Back(item_->element, host_.dark, host_.fg, host_.bg));
                rc.left += size + 8;
            } else if (!glyph.empty()) {
                draw(glyph + L" ", fore);
            }
            draw(name, sameColor ? fore : host_.fg);
        }
        RestoreDC(d.hDC, state);
        DeleteObject(scaled);
    }

    const Host& host_;
    HWND hwnd_ = nullptr;
    HFONT glyphFont_ = nullptr;
    const Item* item_ = &Items()[0];
    std::vector<std::wstring> glyphs_;  // symbols shown in the list; an empty string means "None"
    std::vector<int> scales_;
    std::vector<std::string> foreColors_, backColors_;
};

}  // namespace dialog

bool Korean() { return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_KOREAN; }

std::string Show(const Host& host) {
    dialog::Dialog dialog(host);
    DialogBoxParamW(host.instance, MAKEINTRESOURCEW(IDD_CUSTOM), host.npp, dialog::Dialog::Proc, reinterpret_cast<LPARAM>(&dialog));
    return dialog.editElement;
}

}  // namespace custom

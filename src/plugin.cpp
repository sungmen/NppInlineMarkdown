// SPDX-License-Identifier: GPL-3.0-or-later
// Connection to Notepad++: exported functions, menu, notifications
#include <windows.h>
#include <tchar.h>

#include <algorithm>
#include <array>
#include <map>
#include <string>
#include <utility>

#include "PluginInterface.h"
#include "common/encoding.h"
#include "link/address.h"
#include "link/open.h"
#include "markdown/markdown.h"
#include "markdown/paragraph.h"
#include "media/browser.h"
#include "media/image.h"
#include "media/web.h"
#include "notepad/document.h"
#include "notepad/language.h"
#include "overlay/overlay.h"
#include "settings/dialog.h"
#include "settings/settings.h"
#include "settings/theme.h"
#include "view/fold.h"
#include "view/rule.h"
#include "view/space.h"
#include "view/text.h"
#include "view/view.h"

namespace plugin {

NppData g_npp;
view::View g_views[2];
// Never destroyed. If the process is forced to exit, the editor windows are not destroyed first, and releasing Direct2D
// when the DLL is unloaded, after its threads have ended, crashes. Windows takes the memory back.
auto& g_overlays = *new std::array<overlay::Overlay, 2>;
constexpr Sci_Position kMaxFullStyle = 10000;  // longer documents are processed step by step, starting with the visible part
HINSTANCE g_instance = nullptr;
std::wstring g_folder;  // for our files, see DataFolder

// Notepad++ clears the fold levels when it shows another tab, so remember what was folded in each document and view.
std::map<std::pair<UINT_PTR, int>, view::fold::Folds> g_folds;
struct Shown {
    UINT_PTR buffer = 0;
    sptr_t document = 0;
} g_shown[2];

void ToggleEnabled();
void ToggleReveal();
void ToggleWebImages();
void ShowCustom();
FuncItem g_items[4];
bool g_webImages = false;  // off at each start, because loading them tells servers that the document was opened

// Reads the settings, and tells the user if the file is not valid.
void LoadTheme() {
    if (settings::Load(view::g_options.theme)) return;
    SendMessage(g_npp._nppHandle, NPPM_SETSTATUSBAR, STATUSBAR_DOC_TYPE,
                reinterpret_cast<LPARAM>(L"rendercustom.json: invalid JSON, using defaults"));
}

// Both views of a document share its space, so only the caret of the view used last counts.
bool OwnsSpace(int i) {
    static int last = 0;
    for (int k = 0; k < 2; ++k)
        if (g_views[k](SCI_GETFOCUS)) last = k;
    return i == last || !g_views[1 - i].active || g_views[0](SCI_GETDOCPOINTER) != g_views[1](SCI_GETDOCPOINTER);
}

// Called after each paint, because no notification tells that the user has folded everything.
void RememberFolds(int i) {
    const view::View& v = g_views[i];
    if (!g_shown[i].buffer || v(SCI_GETDOCPOINTER) != g_shown[i].document) return;
    view::fold::Folds folds = view::fold::ReadFolds(v);
    if (folds.lines.empty()) g_folds.erase({g_shown[i].buffer, i});
    else g_folds[{g_shown[i].buffer, i}] = std::move(folds);
}

// Brings both views up to date after a change of the document, its language or the settings.
void Refresh() {
    LoadTheme();  // saving rendercustom.json takes effect at once
    for (size_t i = 0; i < view::g_options.headingScales.size(); ++i)
        view::g_options.headingScales[i] = view::g_options.theme.Scale("heading" + std::to_string(i + 1));
    for (int i = 0; i < 2; ++i) {
        view::View& v = g_views[i];
        const bool was = v.active;
        // Render only while the language is Markdown and the menu option is on.
        const bool markdown = notepad::language::IsMarkdown(g_npp._nppHandle, i);
        v.active = view::g_options.enabled && markdown;
        const Shown before = g_shown[i];
        g_shown[i] = {notepad::document::Buffer(g_npp._nppHandle, i), v(SCI_GETDOCPOINTER)};
        if (!v.active) {
            g_folds.erase({g_shown[i].buffer, i});
            // If the language was changed, Notepad++ has already replaced the fold levels.
            if (was && markdown && before.document == g_shown[i].document) view::fold::ClearFolds(v);
            g_overlays[i].SetActive(false, 0);
            // Annotations made while it was on stay in the document, so clear them also in tabs that are shown later.
            if (was || markdown) {
                v(SCI_EOLANNOTATIONCLEARALL);
                view::space::UpdateSpace(v, 0, v(SCI_GETLINECOUNT) - 1);
            }
            if (was) {
                v(SCI_EOLANNOTATIONSETVISIBLE, EOLANNOTATION_HIDDEN);
                v(SCI_ANNOTATIONSETVISIBLE, v.annotations);
            }
            continue;
        }
        if (!was) v.annotations = v(SCI_ANNOTATIONGETVISIBLE);
        if (v(SCI_ANNOTATIONGETVISIBLE) == ANNOTATION_HIDDEN) v(SCI_ANNOTATIONSETVISIBLE, ANNOTATION_STANDARD);
        view::ReadSelection(v);
        v.referencesOld = true;
        v(SCI_SETILEXER, 0, 0);  // container lexer: from here on we do the styling in SCN_STYLENEEDED
        view::text::DefineStyles(v);
        g_overlays[i].SetHeadingScales(view::g_options.headingScales);
        const auto drawn = [](const char* element) { return view::g_options.theme.Glyph(element) == settings::theme::Theme::kBox; };
        g_overlays[i].SetCheckboxes(drawn("taskUnchecked"), drawn("taskChecked"));
        g_overlays[i].SetFolder(notepad::document::Folder(g_npp._nppHandle, i));
        g_overlays[i].SetWebImages(g_webImages);
        g_overlays[i].SetReveal(view::g_options.revealCaret);
        g_overlays[i].SetActive(true, static_cast<COLORREF>(v(SCI_STYLEGETFORE, markdown::TableLineA)));
        for (int level = 1; level <= 6; ++level)
            v.headingSpace[static_cast<size_t>(level - 1)] = g_overlays[i].NeedsHeadingSpace(level);
        v(SCI_EOLANNOTATIONCLEARALL);  // redraw with the changed horizontal rule shape
        v(SCI_STARTSTYLING, 0);  // mark everything as unstyled, and restyle only up to the visible range
        // If possible, make the space for the whole document in advance so that lines do not shift when scrolling up.
        const auto lines = v(SCI_GETLINECOUNT);
        if (lines <= kMaxFullStyle) {
            v(SCI_COLOURISE, 0, -1);
            if (OwnsSpace(i)) view::space::UpdateSpace(v, 0, lines - 1);
        }
        if (const auto folds = g_folds.find({g_shown[i].buffer, i}); folds != g_folds.end()) view::fold::RestoreFolds(v, view::fold::Folds(folds->second));
        InvalidateRect(v.hwnd, nullptr, FALSE);
    }
}

// Hands changed reference definitions to the overlay. Returns whether they have changed.
bool UpdateReferences(int i) {
    if (!view::text::UpdateReferences(g_views[i])) return false;
    g_overlays[i].SetReferences(g_views[i].references);
    return true;
}

// Put off while a mouse button is down, and done in OnMouseSettled.
void UpdateSpace(int i) {
    if (OwnsSpace(i) && !g_overlays[i].IsMouseBusy()) view::space::UpdateVisibleSpace(g_views[i]);
}

// A diagram, formula or image is ready.
void OnPicture() {
    for (const auto& o : g_overlays) o.Redraw();
}

// Our folder where Notepad++ wants plugins to keep their files. The user can always write there, and an update of the plugin
// does not remove it, unlike the folder of the DLL.
std::wstring DataFolder() {
    const LRESULT length = SendMessage(g_npp._nppHandle, NPPM_GETPLUGINSCONFIGDIR, 0, 0);
    if (length <= 0) return {};
    std::wstring folder(static_cast<size_t>(length) + 1, L'\0');
    if (!SendMessage(g_npp._nppHandle, NPPM_GETPLUGINSCONFIGDIR, folder.size(), reinterpret_cast<LPARAM>(folder.data()))) return {};
    folder.resize(wcslen(folder.c_str()));
    return folder.empty() ? folder : folder + L"\\NppInlineMarkdown";
}

// The text of a document has changed, so nothing that was worked out from it can be used again.
void OnTextChanged() {
    for (int i = 0; i < 2; ++i) {
        g_overlays[i].Invalidate();
        g_views[i].referencesOld = true;
    }
}

// A reference definition can change any line, so if one has changed, styles the whole document again.
void RestyleReferences(int i) {
    if (!UpdateReferences(i)) return;
    g_views[i](SCI_STARTSTYLING, 0);
    InvalidateRect(g_views[i].hwnd, nullptr, FALSE);
}

// The mouse action is over, so lines may move now.
void OnMouseSettled(HWND editor) {
    for (int i = 0; i < 2; ++i)
        if (g_views[i].hwnd == editor && g_views[i].active) UpdateSpace(i);
}

// Follows the link at a position that was double-clicked, if there is one.
void OnLinkClicked(HWND editor, Sci_Position pos) {
    for (int i = 0; i < 2; ++i) {
        const view::View& v = g_views[i];
        if (v.hwnd != editor || !v.active) continue;
        const auto line = v(SCI_LINEFROMPOSITION, static_cast<uptr_t>(pos));
        const auto target = markdown::paragraph::LinkAt(view::text::SourceOf(v), static_cast<int>(line),
                                              static_cast<size_t>(pos - v(SCI_POSITIONFROMLINE, line)), *v.references);
        if (target.address.empty() && target.line < 0) return;
        v(SCI_SETSEL, static_cast<uptr_t>(pos), pos);  // as Notepad++ does, do not leave the word selected
        if (target.line < 0) link::open::Open(g_npp._nppHandle, g_views, i, target.address);
        else link::open::GoTo(v, target.line, target.column);
        return;
    }
}

// Restyles the lines whose marks appear or disappear with the new selection.
void OnSelectionChanged(view::View& v) {
    const view::View old = v;
    // Where a code block or the text of a heading ends is known only after styling. The lines on screen are about to be styled anyway.
    const auto bottom = v(SCI_DOCLINEFROMVISIBLE, static_cast<uptr_t>(v(SCI_GETFIRSTVISIBLELINE) + v(SCI_LINESONSCREEN)));
    if (const auto end = v(SCI_GETLINEENDPOSITION, static_cast<uptr_t>(bottom)); v(SCI_GETENDSTYLED) < end) v(SCI_COLOURISE, static_cast<uptr_t>(v(SCI_GETENDSTYLED)), end);
    view::ReadSelection(v);
    if (v.caretLine == old.caretLine && v.from == old.from && v.to == old.to && v.selFirst == old.selFirst && v.selLast == old.selLast &&
        v.codeFirst == old.codeFirst && v.codeLast == old.codeLast && v.underline == old.underline &&
        v.tableHeader == old.tableHeader)
        return;
    // Restyle only those styled lines whose display changed, and put the end of styling back where it was.
    const auto styled = v(SCI_GETENDSTYLED);
    const auto styledLine = v(SCI_LINEFROMPOSITION, styled);
    Sci_Position touched = -1;
    const auto restyle = [&](Sci_Position first, Sci_Position last) {
        const auto changed = [&](Sci_Position l) { return view::RevealOf(old, l) != view::RevealOf(v, l); };
        for (auto l = std::max<Sci_Position>(first, 0); l <= last; ++l) {
            if (!changed(l)) continue;
            const auto from = l;
            while (l < last && changed(l + 1)) ++l;
            touched = std::max(touched, l);
            if (from < styledLine) view::text::StyleLines(v, from, std::min(l, styledLine - 1));
        }
    };
    const auto lastLine = v(SCI_GETLINECOUNT) - 1;
    restyle(old.selFirst, std::min<Sci_Position>(old.selLast, lastLine));
    restyle(v.selFirst, v.selLast);
    restyle(old.caretLine, std::min<Sci_Position>(old.caretLine, lastLine));
    restyle(v.caretLine, v.caretLine);
    for (const auto line : {old.codeFirst, old.codeLast, old.underline, v.codeFirst, v.codeLast, v.underline}) restyle(line, std::min<Sci_Position>(line, lastLine));
    for (const auto line : {old.tableHeader, v.tableHeader})
        if (line >= 0) restyle(line, std::min<Sci_Position>(line + 1, lastLine));
    if (touched < 0) return;
    // Leave the last line to be restyled from its start, including when everything up to the last line is already styled.
    v(SCI_STARTSTYLING, touched >= styledLine ? v(SCI_POSITIONFROMLINE, styledLine) : styled);
    // Do not leave hidden characters in selected lines that are off screen either.
    if (v.selLast >= styledLine) v(SCI_COLOURISE, v(SCI_GETENDSTYLED), v(SCI_GETLINEENDPOSITION, v.selLast));
    InvalidateRect(v.hwnd, nullptr, FALSE);
}

// Called right after each paint, in which character references may have been found.
void OnPainted() {
    for (view::View& v : g_views)
        if (v.active) view::text::DefineEntities(v);
}

// Shows whether a menu item is on.
void SetCheck(int item, bool on) {
    SendMessage(g_npp._nppHandle, NPPM_SETMENUITEMCHECK, g_items[item]._cmdID, on);
}
void ToggleEnabled() {
    view::g_options.enabled = !view::g_options.enabled;
    SetCheck(0, view::g_options.enabled);
    const bool was[] = {g_views[0].active, g_views[1].active};
    Refresh();
    // When turned off, restore the look without the plugin.
    if (view::g_options.enabled) return;
    for (int i = 0; i < 2; ++i)
        if (was[i]) notepad::language::Restore(g_npp._nppHandle, i);
}
void ToggleReveal() {
    view::g_options.revealCaret = !view::g_options.revealCaret;
    SetCheck(1, view::g_options.revealCaret);
    Refresh();
}

void ToggleWebImages() {
    g_webImages = !g_webImages;
    SetCheck(2, g_webImages);
    media::web::Clear();  // turning it on again also loads those again that have failed
    Refresh();
}

// Saves a choice of the Custom window and shows it in the editor.
bool SaveCustom(HWND owner, const std::string& element, const std::vector<settings::theme::Change>& changes) {
    if (!settings::SaveCustom(owner, element, changes)) return false;
    Refresh();
    return true;
}

// Opens the settings file and goes to the given item in the custom section.
void OpenThemeFile(const std::string& element) {
    const std::wstring path = settings::Path();
    if (!SendMessage(g_npp._nppHandle, NPPM_DOOPEN, 0, reinterpret_cast<LPARAM>(path.c_str()))) return;
    const view::View& v = g_views[notepad::document::CurrentView(g_npp._nppHandle)];
    // If the tab was already open, load what was just saved. If it has unsaved edits, let Notepad++ ask.
    if (!v(SCI_GETMODIFY)) SendMessage(g_npp._nppHandle, NPPM_RELOADFILE, FALSE, reinterpret_cast<LPARAM>(path.c_str()));
    std::string text(static_cast<size_t>(v(SCI_GETLENGTH)) + 1, '\0');
    v(SCI_GETTEXT, text.size(), reinterpret_cast<sptr_t>(text.data()));
    text.pop_back();
    const size_t at = settings::theme::FindCustom(text, element);
    if (at != std::string::npos) {
        v(SCI_GOTOPOS, at);
        v(SCI_SCROLLCARET);
    }
    SetFocus(v.hwnd);
}

// The menu item for the Custom window
void ShowCustom() {
    LoadTheme();
    const view::View& v = g_views[notepad::document::CurrentView(g_npp._nppHandle)];
    settings::dialog::Host host;
    host.npp = g_npp._nppHandle;
    host.instance = g_instance;
    host.theme = &view::g_options.theme;
    host.fg = static_cast<COLORREF>(v(SCI_STYLEGETFORE, STYLE_DEFAULT));
    host.bg = static_cast<COLORREF>(v(SCI_STYLEGETBACK, STYLE_DEFAULT));
    host.dark = settings::theme::IsDark(host.bg);
    char font[LF_FACESIZE * 4] = {};
    v(SCI_STYLEGETFONT, STYLE_DEFAULT, reinterpret_cast<sptr_t>(font));
    host.font = common::encoding::ToWide(font);
    host.save = SaveCustom;
    const std::string element = settings::dialog::Show(host);
    if (!element.empty()) OpenThemeFile(element);
}

extern "C" __declspec(dllexport) void setInfo(NppData data) {
    g_npp = data;
    g_folder = DataFolder();
    settings::Init(g_folder);
    const HWND handles[] = {data._scintillaMainHandle, data._scintillaSecondHandle};
    for (int i = 0; i < 2; ++i) static_cast<editor::Editor&>(g_views[i]) = editor::FromWindow(handles[i]);
    wcscpy_s(g_items[0]._itemName, L"Render Markdown inline");
    g_items[0]._pFunc = ToggleEnabled;
    g_items[0]._init2Check = true;
    wcscpy_s(g_items[1]._itemName, L"Show source on caret line");
    g_items[1]._pFunc = ToggleReveal;
    g_items[1]._init2Check = true;
    wcscpy_s(g_items[2]._itemName, L"Load web images");
    g_items[2]._pFunc = ToggleWebImages;
    wcscpy_s(g_items[3]._itemName, L"Custom...");
    g_items[3]._pFunc = ShowCustom;
}

extern "C" __declspec(dllexport) const wchar_t* getName() { return L"Markdown Inline"; }

extern "C" __declspec(dllexport) FuncItem* getFuncsArray(int* count) {
    *count = 4;
    return g_items;
}

extern "C" __declspec(dllexport) void beNotified(SCNotification* n) {
    // Replace All does not send SCN_MODIFIED. Here hwndFrom is the id of the document, not a window.
    if (n->nmhdr.code == NPPN_GLOBALMODIFIED) {
        OnTextChanged();
        for (int i = 0; i < 2; ++i) {
            if (!g_views[i].active) continue;
            RestyleReferences(i);
            InvalidateRect(g_views[i].hwnd, nullptr, FALSE);
        }
        return;
    }
    if (n->nmhdr.hwndFrom == g_npp._nppHandle) {
        switch (n->nmhdr.code) {
        case NPPN_READY:
            SendMessage(g_npp._nppHandle, NPPM_ADDSCNMODIFIEDFLAGS, 0, SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT);
            media::browser::Init(g_instance, g_folder.empty() ? g_folder : g_folder + L"\\WebView2");
            media::browser::g_diagrams.Open(OnPicture);
            media::browser::g_formulas.Open(OnPicture);
            media::image::Init(g_instance, OnPicture);
            for (int i = 0; i < 2; ++i) g_views[i].pictureSpace = [i](Sci_Position line, Sci_Position from, Sci_Position to) { return g_overlays[i].SpaceBelow(line, from, to); };
            for (int i = 0; i < 2; ++i) g_views[i].pictureEnd = [i](Sci_Position line) { return g_overlays[i].BlockEnd(line); };
            for (int i = 0; i < 2; ++i) g_overlays[i].Attach(g_views[i], OnMouseSettled, OnPainted, OnLinkClicked);
            Refresh();
            break;
        case NPPN_BUFFERACTIVATED:
        case NPPN_LANGCHANGED:
        case NPPN_WORDSTYLESUPDATED:
        case NPPN_DARKMODECHANGED:
        case NPPN_FILESAVED:
        case NPPN_FILERENAMED:
            Refresh();
            break;
        case NPPN_SHUTDOWN:
            media::browser::Close();
            media::image::Close();
            break;
        case NPPN_FILECLOSED:
            notepad::language::Forget(n->nmhdr.idFrom);
            for (int i = 0; i < 2; ++i) g_folds.erase({n->nmhdr.idFrom, i});
            break;
        }
        return;
    }
    if (n->nmhdr.code == SCN_MODIFIED && (n->modificationType & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT)))
        OnTextChanged();
    for (view::View& v : g_views) {
        if (n->nmhdr.hwndFrom != v.hwnd || !v.active) continue;
        if (n->nmhdr.code == SCN_STYLENEEDED) {
            // A new or removed reference definition can change any line above.
            const bool all = UpdateReferences(static_cast<int>(&v - g_views));
            view::text::StyleLines(v, all ? 0 : v(SCI_LINEFROMPOSITION, v(SCI_GETENDSTYLED)), v(SCI_LINEFROMPOSITION, n->position));
        } else if (n->nmhdr.code == SCN_PAINTED) {
            RememberFolds(static_cast<int>(&v - g_views));
        } else if (n->nmhdr.code == SCN_UPDATEUI) {
            RestyleReferences(static_cast<int>(&v - g_views));
            OnSelectionChanged(v);
            view::rule::UpdateRules(v);
            UpdateSpace(static_cast<int>(&v - g_views));
        }
    }
}

extern "C" __declspec(dllexport) LRESULT messageProc(UINT, WPARAM, LPARAM) { return TRUE; }
extern "C" __declspec(dllexport) BOOL isUnicode() { return TRUE; }

}  // namespace plugin

BOOL APIENTRY DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) plugin::g_instance = instance;
    return TRUE;
}

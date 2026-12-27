// SPDX-License-Identifier: GPL-3.0-or-later
#include "link/open.h"

#include <tchar.h>
#include <windows.h>
#include <shellapi.h>

#include <filesystem>

#include "PluginInterface.h"
#include "common/encoding.h"
#include "markdown/heading.h"
#include "markdown/markdown.h"
#include "notepad/document.h"
#include "view/text.h"
#include "view/view.h"

namespace link::open {
namespace {

namespace fs = std::filesystem;

// Shows this heading at the top, or the start of the document if name is empty. Returns false if there is none.
bool GoToHeading(const view::View& v, const std::wstring& name) {
    Sci_Position line = 0;
    if (!name.empty()) {
        const auto sections = markdown::heading::FindHeadings(view::text::SourceOf(v), *v.references);
        std::vector<std::wstring> headings;
        for (const auto& section : sections) headings.push_back(common::encoding::ToWide(section.text, v.CodePage()));
        const int found = address::FindHeading(headings, name);
        if (found < 0) return false;
        line = sections[static_cast<size_t>(found)].line;
    }
    v(SCI_ENSUREVISIBLE, static_cast<uptr_t>(line));
    v(SCI_GOTOPOS, static_cast<uptr_t>(v(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line))));
    v(SCI_SETFIRSTVISIBLELINE, static_cast<uptr_t>(v(SCI_VISIBLEFROMDOCLINE, static_cast<uptr_t>(line))));
    return true;
}

// Lets Windows open something. Returns whether that worked.
bool Run(HWND npp, const wchar_t* verb, const std::wstring& what) {
    return reinterpret_cast<INT_PTR>(ShellExecuteW(npp, verb, what.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
}

// Opens a folder in Explorer, a picture in its program and any other file in Notepad++. Returns false if it is not there.
bool OpenFile(HWND npp, const view::View (&views)[2], int which, const address::Target& target) {
    const std::wstring folder = notepad::document::Folder(npp, which);
    if (folder.empty()) return false;
    const fs::path path = PathOf(folder, target);
    std::error_code error;
    if (fs::is_directory(path, error)) return Run(npp, L"explore", path);
    if (!fs::is_regular_file(path, error)) return false;
    if (address::IsPicture(path)) return Run(npp, L"open", path);
    if (!SendMessage(npp, NPPM_DOOPEN, 0, reinterpret_cast<LPARAM>(path.c_str()))) return false;
    if (const view::View& v = views[notepad::document::CurrentView(npp)]; v.active && !target.heading.empty()) GoToHeading(v, target.heading);
    return true;
}

}  // namespace

std::wstring PathOf(const std::wstring& folder, const address::Target& target) {
    return (fs::path(folder) / target.address).lexically_normal().make_preferred();
}

void GoTo(const view::View& v, int line, int column) {
    v(SCI_ENSUREVISIBLE, static_cast<uptr_t>(line));
    v(SCI_GOTOPOS, static_cast<uptr_t>(v(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line)) + column));
}

void Open(HWND npp, const view::View (&views)[2], int which, const std::string& address) {
    const std::wstring wide = common::encoding::ToWide(address, views[which].CodePage());
    const address::Target target = address::Parse(wide);
    const bool opened = target.kind == address::Kind::Web ? Run(npp, L"open", target.address)
                      : target.kind == address::Kind::File ? OpenFile(npp, views, which, target)
                      : target.kind == address::Kind::Heading && GoToHeading(views[which], target.heading);
    if (!opened) SendMessage(npp, NPPM_SETSTATUSBAR, STATUSBAR_DOC_TYPE, reinterpret_cast<LPARAM>((L"Cannot open the link: " + wide).c_str()));
}

}  // namespace link::open

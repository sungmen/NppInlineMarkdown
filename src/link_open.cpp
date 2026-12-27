// SPDX-License-Identifier: GPL-3.0-or-later
// Opens web addresses, files and headings
#include <tchar.h>
#include <windows.h>
#include <shellapi.h>

#include <filesystem>

#include "PluginInterface.h"
#include "document.h"
#include "encoding.h"
#include "link.h"
#include "markdown.h"
#include "view.h"

namespace link {
namespace {

namespace fs = std::filesystem;

bool GoToHeading(const view::View& v, const std::wstring& name) {
    Sci_Position line = 0;
    if (!name.empty()) {
        const auto sections = markdown::FindHeadings(view::SourceOf(v), *v.references);
        std::vector<std::wstring> headings;
        for (const auto& section : sections) headings.push_back(encoding::ToWide(section.text, v.CodePage()));
        const int found = FindHeading(headings, name);
        if (found < 0) return false;
        line = sections[static_cast<size_t>(found)].line;
    }
    v(SCI_ENSUREVISIBLE, static_cast<uptr_t>(line));
    v(SCI_GOTOPOS, static_cast<uptr_t>(v(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line))));
    v(SCI_SETFIRSTVISIBLELINE, static_cast<uptr_t>(v(SCI_VISIBLEFROMDOCLINE, static_cast<uptr_t>(line))));
    return true;
}

bool Run(HWND npp, const wchar_t* verb, const std::wstring& what) {
    return reinterpret_cast<INT_PTR>(ShellExecuteW(npp, verb, what.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
}

bool OpenFile(HWND npp, const view::View (&views)[2], int which, const Target& target) {
    const std::wstring folder = document::Folder(npp, which);
    if (folder.empty()) return false;
    const fs::path path = PathOf(folder, target);
    std::error_code error;
    if (fs::is_directory(path, error)) return Run(npp, L"explore", path);
    if (!fs::is_regular_file(path, error)) return false;
    if (IsPicture(path)) return Run(npp, L"open", path);
    if (!SendMessage(npp, NPPM_DOOPEN, 0, reinterpret_cast<LPARAM>(path.c_str()))) return false;
    if (const view::View& v = views[document::CurrentView(npp)]; v.active && !target.heading.empty()) GoToHeading(v, target.heading);
    return true;
}

}  // namespace

std::wstring PathOf(const std::wstring& folder, const Target& target) {
    return (fs::path(folder) / target.address).lexically_normal().make_preferred();
}

void GoTo(const view::View& v, int line, int column) {
    v(SCI_ENSUREVISIBLE, static_cast<uptr_t>(line));
    v(SCI_GOTOPOS, static_cast<uptr_t>(v(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line)) + column));
}

void Open(HWND npp, const view::View (&views)[2], int which, const std::string& address) {
    const std::wstring wide = encoding::ToWide(address, views[which].CodePage());
    const Target target = Parse(wide);
    const bool opened = target.kind == Kind::Web ? Run(npp, L"open", target.address)
                      : target.kind == Kind::File ? OpenFile(npp, views, which, target)
                      : target.kind == Kind::Heading && GoToHeading(views[which], target.heading);
    if (!opened) SendMessage(npp, NPPM_SETSTATUSBAR, STATUSBAR_DOC_TYPE, reinterpret_cast<LPARAM>((L"Cannot open the link: " + wide).c_str()));
}

}  // namespace link

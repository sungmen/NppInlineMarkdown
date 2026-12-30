// SPDX-License-Identifier: GPL-3.0-or-later
#include "notepad.h"

#include <tchar.h>

#include <cstdio>
#include <fstream>

#include "PluginInterface.h"

namespace notepad {

namespace fs = std::filesystem;

namespace {

// One for each test process, so that groups running at the same time do not take the focus from each other
const std::wstring g_desktop = L"NppInlineMarkdownTest" + std::to_wstring(GetCurrentProcessId());
bool g_private = false;

// Path set by CMake. An environment variable can override it.
fs::path Setting(const wchar_t* variable, const wchar_t* built) {
    wchar_t value[MAX_PATH] = {};
    const DWORD length = GetEnvironmentVariableW(variable, value, MAX_PATH);
    return length && length < MAX_PATH ? value : built;
}

// The id of the item whose name starts with this text, or 0. owner receives the name of the menu it is in.
UINT FindItem(HMENU menu, const wchar_t* name, std::wstring* owner = nullptr) {
    for (int i = 0, n = GetMenuItemCount(menu); i < n; ++i) {
        wchar_t text[128] = {};
        GetMenuStringW(menu, static_cast<UINT>(i), text, 128, MF_BYPOSITION);
        if (const HMENU sub = GetSubMenu(menu, i)) {
            const UINT id = FindItem(sub, name, owner);
            if (!id) continue;
            if (owner && owner->empty()) *owner = text;
            return id;
        }
        if (wcsncmp(text, name, wcslen(name)) == 0) return GetMenuItemID(menu, i);
    }
    return 0;
}

}  // namespace

bool UsePrivateDesktop() {
    const HDESK desktop = CreateDesktopW(g_desktop.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    return g_private = desktop && SetThreadDesktop(desktop);
}

bool Eventually(const std::function<bool()>& condition, int milliseconds) {
    const ULONGLONG end = GetTickCount64() + static_cast<ULONGLONG>(milliseconds);
    while (!condition()) {
        if (GetTickCount64() >= end) return false;
        Sleep(20);
    }
    return true;
}

void Image::Save(const fs::path& path) const {
    if (pixels.empty()) return;
    BITMAPINFOHEADER info{sizeof info, width, -height, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    BITMAPFILEHEADER file{};
    file.bfType = 0x4D42;
    file.bfOffBits = sizeof file + sizeof info;
    file.bfSize = file.bfOffBits + static_cast<DWORD>(pixels.size() * 4);
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(&file), sizeof file);
    out.write(reinterpret_cast<const char*>(&info), sizeof info);
    for (const COLORREF c : pixels) {
        const char bgra[] = {static_cast<char>(GetBValue(c)), static_cast<char>(GetGValue(c)), static_cast<char>(GetRValue(c)), 0};
        out.write(bgra, 4);
    }
}

std::string Difference(const Look& got, const Look& want) {
    std::string out;
    for (const auto& [name, value] : want.summary)
        if (const auto other = got.summary.at(name); other != value)
            out += name + ": got " + std::to_string(other) + ", want " + std::to_string(value) + "\n";
    size_t different = 0, first = 0;
    for (size_t i = 0; i < std::min(got.characters.size(), want.characters.size()); ++i)
        if (got.characters[i] != want.characters[i] && !different++) first = i;
    if (different)
        out += std::to_string(different) + " characters look different, the first at byte " + std::to_string(first) + "\n";
    return out;
}

int Editor::LineTop(sptr_t line) const {
    return static_cast<int>((*this)(SCI_POINTYFROMPOSITION, 0, (*this)(SCI_POSITIONFROMLINE, line)));
}

bool Editor::IsSource(sptr_t line) const {
    for (sptr_t p = (*this)(SCI_POSITIONFROMLINE, line), end = (*this)(SCI_GETLINEENDPOSITION, line); p < end; ++p)
        if (!(*this)(SCI_STYLEGETVISIBLE, static_cast<uptr_t>((*this)(SCI_GETSTYLEAT, p) & 0xFF))) return false;
    return true;
}

std::string Editor::Text() const {
    std::string text(static_cast<size_t>((*this)(SCI_GETLENGTH)), '\0');
    for (size_t i = 0; i < text.size(); ++i) text[i] = static_cast<char>((*this)(SCI_GETCHARAT, i));
    return text;
}

Look Editor::Capture() const {
    const Editor& e = *this;
    e(SCI_COLOURISE, 0, -1);
    Look look;
    const auto length = e(SCI_GETLENGTH), lines = e(SCI_GETLINECOUNT);
    look.summary["lexer"] = e(SCI_GETLEXER);
    look.summary["length"] = length;
    look.summary["rows"] = e(SCI_VISIBLEFROMDOCLINE, lines);
    look.summary["line height"] = LineHeight();
    look.summary["annotation mode"] = e(SCI_ANNOTATIONGETVISIBLE);
    look.summary["line end annotation mode"] = e(SCI_EOLANNOTATIONGETVISIBLE);
    sptr_t& notes = look.summary["annotations"];
    for (sptr_t i = 0; i < lines; ++i) notes += ExtraRows(i) + e(SCI_EOLANNOTATIONGETTEXT, i);
    std::map<sptr_t, std::vector<sptr_t>> styles;
    for (sptr_t i = 0; i < length; ++i) {
        const auto style = e(SCI_GETSTYLEAT, i) & 0xFF;
        auto& values = styles[style];
        if (values.empty())
            for (const UINT msg : {SCI_STYLEGETFORE, SCI_STYLEGETBACK, SCI_STYLEGETBOLD, SCI_STYLEGETITALIC,
                                   SCI_STYLEGETUNDERLINE, SCI_STYLEGETEOLFILLED, SCI_STYLEGETVISIBLE, SCI_STYLEGETSIZE})
                values.push_back(e(msg, style));
        look.characters.push_back(values);
    }
    return look;
}

Image Editor::Picture() const {
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    Image image{rc.right, rc.bottom, {}};
    if (rc.right <= 0 || rc.bottom <= 0) return image;
    BITMAPINFO info{};
    info.bmiHeader = {sizeof info.bmiHeader, rc.right, -rc.bottom, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    void* bits = nullptr;
    const HDC screen = GetDC(nullptr), dc = CreateCompatibleDC(screen);
    const HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    const HGDIOBJ old = SelectObject(dc, bitmap);
    PrintWindow(hwnd_, dc, PW_CLIENTONLY | PW_RENDERFULLCONTENT);
    GdiFlush();
    const auto* pixel = static_cast<const DWORD*>(bits);
    image.pixels.resize(static_cast<size_t>(rc.right) * static_cast<size_t>(rc.bottom));
    for (COLORREF& c : image.pixels) {
        c = RGB(*pixel >> 16 & 0xFF, *pixel >> 8 & 0xFF, *pixel & 0xFF);
        ++pixel;
    }
    SelectObject(dc, old);
    DeleteObject(bitmap);
    DeleteDC(dc);
    ReleaseDC(nullptr, screen);
    return image;
}

void Editor::Send(UINT msg, WPARAM w, LPARAM l, bool post) const {
    const DWORD self = GetCurrentThreadId(), editor = GetWindowThreadProcessId(hwnd_, nullptr);
    AttachThreadInput(self, editor, TRUE);  // share the key state
    BYTE keys[256] = {};
    GetKeyboardState(keys);
    for (const int key : {VK_SHIFT, VK_LSHIFT, VK_RSHIFT, VK_CONTROL, VK_LCONTROL, VK_RCONTROL, VK_MENU, VK_LMENU, VK_RMENU})
        keys[key] = 0;
    SetKeyboardState(keys);
    if (post) {
        PostMessageW(hwnd_, msg, w, l);
        Sleep(30);  // time to process it before the key state is separated again
    } else {
        SendMessageW(hwnd_, msg, w, l);
    }
    AttachThreadInput(self, editor, FALSE);
}

bool Editor::RealMouse(int x, int y, DWORD flags) const {
    POINT at{x, y};
    if (g_private || !ClientToScreen(hwnd_, &at)) return false;
    SetCursorPos(at.x, at.y);
    if (flags) {
        INPUT input{.type = INPUT_MOUSE};
        input.mi.dwFlags = flags;
        SendInput(1, &input, sizeof input);
    }
    Sleep(30);  // time to process it
    return true;
}

void Editor::MouseDown(int x, int y, WPARAM keys) const {
    if (!keys && RealMouse(x, y, MOUSEEVENTF_LEFTDOWN)) return;
    Send(WM_LBUTTONDOWN, MK_LBUTTON | keys, MAKELPARAM(x, y));
}

void Editor::MouseUp(int x, int y) const {
    if (!RealMouse(x, y, MOUSEEVENTF_LEFTUP)) Send(WM_LBUTTONUP, 0, MAKELPARAM(x, y));
}

void Editor::Clicks(int x, int y, int count, int dragTo) const {
    for (int i = 0; i < count; ++i) {
        if (!RealMouse(x, y, MOUSEEVENTF_LEFTDOWN)) Send(WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y), true);
        if (dragTo && i == count - 1) {
            if (!RealMouse(dragTo, y)) Send(WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(dragTo, y), true);
            x = dragTo;
        }
        if (!RealMouse(x, y, MOUSEEVENTF_LEFTUP)) Send(WM_LBUTTONUP, 0, MAKELPARAM(x, y), true);
        Sleep(60);  // enough time for lines to move, but shorter than the double-click time
    }
}

void Editor::Insert(sptr_t pos, const std::string& text) const {
    // The pointer must be valid in the process of Notepad++.
    DWORD id = 0;
    GetWindowThreadProcessId(hwnd_, &id);
    const HANDLE process = OpenProcess(PROCESS_VM_OPERATION | PROCESS_VM_WRITE, FALSE, id);
    if (void* there = VirtualAllocEx(process, nullptr, text.size() + 1, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE)) {
        if (WriteProcessMemory(process, there, text.c_str(), text.size() + 1, nullptr))
            (*this)(SCI_INSERTTEXT, static_cast<uptr_t>(pos), reinterpret_cast<sptr_t>(there));
        VirtualFreeEx(process, there, 0, MEM_RELEASE);
    }
    CloseHandle(process);
}

void Editor::Key(WPARAM key) const {
    Send(WM_KEYDOWN, key, 1);
    if (key == VK_BACK) Send(WM_CHAR, key, 1);  // sent directly because this bypasses the message loop
    Send(WM_KEYUP, key, static_cast<LPARAM>(0xC0000001));
}

Notepad::Notepad(const Options& setup) {
    static int count = 0;
    const fs::path exe = Setting(L"NPP_TEST_EXE", NPP_EXE), dll = Setting(L"NPP_TEST_PLUGIN", PLUGIN_DLL);
    // A run that was stopped leaves its folder behind, and Windows uses process ids again.
    do dir_ = fs::temp_directory_path() / (L"nppmarkdown_test_" + std::to_wstring(GetCurrentProcessId()) + L"_" + std::to_wstring(count++));
    while (fs::exists(dir_));
    const fs::path plugin = PluginFolder();
    fs::create_directories(plugin);
    for (const auto* name : {L"notepad++.exe", L"langs.model.xml", L"stylers.model.xml"})
        fs::copy_file(exe.parent_path() / name, dir_ / name);
    if (fs::exists(exe.parent_path() / "userDefineLangs"))
        fs::copy(exe.parent_path() / "userDefineLangs", dir_ / "userDefineLangs", fs::copy_options::recursive);
    std::ofstream(dir_ / "doLocalConf.xml");  // keeps the settings in this folder only
    if (!setup.language.empty())
        std::ofstream(dir_ / "nativeLang.xml") << "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<NotepadPlus><Native-Langue name=\"Test\" filename=\""
                                               << setup.language << "\"></Native-Langue></NotepadPlus>\n";
    if (setup.plugin) fs::copy_file(dll, plugin / "NppInlineMarkdown.dll");
    if (!setup.settings.empty()) {
        fs::create_directories(SettingsFile().parent_path());
        std::ofstream(SettingsFile(), std::ios::binary) << setup.settings;
    }
    if (!setup.settingsBesideDll.empty()) std::ofstream(plugin / "rendercustom.json", std::ios::binary) << setup.settingsBesideDll;

    std::wstring command = L"\"" + (dir_ / "notepad++.exe").wstring() + L"\" -multiInst -nosession";
    for (const auto& name : setup.files) {
        std::ofstream(dir_ / name, std::ios::binary) << setup.text;
        command += L" \"" + (dir_ / name).wstring() + L"\"";
    }
    for (const auto& [name, text] : setup.others) std::ofstream(dir_ / name, std::ios::binary) << text;
    STARTUPINFOW si{sizeof si};
    std::wstring desktop = g_desktop;
    if (g_private) si.lpDesktop = desktop.data();
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &process_)) return;

    const auto find = [](HWND h, LPARAM l) -> BOOL {
        auto* self = reinterpret_cast<Notepad*>(l);
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        wchar_t name[32] = {};
        GetClassNameW(h, name, 32);
        if (pid != self->process_.dwProcessId || wcscmp(name, L"Notepad++") != 0 || !IsWindowVisible(h)) return TRUE;
        self->main_ = h;
        return FALSE;
    };
    Eventually([&] { EnumWindows(find, reinterpret_cast<LPARAM>(this)); return main_ != nullptr; }, 20000);
    if (!main_) return;
    if (!g_private) SetWindowPos(main_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);  // nothing else may get the mouse
    // Wait until the files are open and the plugin is ready.
    Eventually([&] { return !Editors().empty() && Editors()[0](SCI_GETLENGTH) == static_cast<sptr_t>(setup.text.size()); }, 10000);
    if (setup.plugin) Eventually([&] { return IsChecked(L"Render Markdown inline"); }, 5000);
    Resize(900, 900);
    Sleep(500);
}

Notepad::~Notepad() {
    if (process_.hProcess) {
        if (!Close()) TerminateProcess(process_.hProcess, 1);  // end only the process started by this object
        WaitForSingleObject(process_.hProcess, 5000);
        CloseHandle(process_.hThread);
        CloseHandle(process_.hProcess);
    }
    // The browser that drew diagrams can still have files open for a moment.
    std::error_code error;
    Eventually([&] { return fs::remove_all(dir_, error), !error; }, 5000);
}

bool Notepad::Close() {
    if (main_) {
        for (const Editor& e : Editors()) e(SCI_SETSAVEPOINT);  // keeps the prompt to save from appearing
        PostMessageW(main_, WM_CLOSE, 0, 0);
    }
    main_ = nullptr;
    return WaitForSingleObject(process_.hProcess, 10000) == WAIT_OBJECT_0;
}

DWORD Notepad::ForceExit(UINT code) {
    main_ = nullptr;
    // System DLLs are at the same address in every process.
    const auto exit = reinterpret_cast<LPTHREAD_START_ROUTINE>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "ExitProcess")));
    const HANDLE thread = CreateRemoteThread(process_.hProcess, nullptr, 0, exit, reinterpret_cast<void*>(static_cast<UINT_PTR>(code)), 0, nullptr);
    if (thread) CloseHandle(thread);
    DWORD result = STILL_ACTIVE;
    if (thread && WaitForSingleObject(process_.hProcess, 10000) == WAIT_OBJECT_0) GetExitCodeProcess(process_.hProcess, &result);
    return result;
}

std::vector<HWND> Notepad::Children(const wchar_t* type) const {
    struct Search {
        const wchar_t* type;
        std::vector<HWND> found;
    } search{type, {}};
    EnumChildWindows(main_, [](HWND h, LPARAM l) -> BOOL {
        auto& s = *reinterpret_cast<Search*>(l);
        wchar_t name[64] = {};
        GetClassNameW(h, name, 64);
        if (IsWindowVisible(h) && wcscmp(name, s.type) == 0) s.found.push_back(h);
        return TRUE;
    }, reinterpret_cast<LPARAM>(&search));
    return search.found;
}

std::vector<Editor> Notepad::Editors() const {
    std::vector<Editor> editors;
    for (const HWND h : Children(L"Scintilla")) editors.emplace_back(h);
    return editors;
}

std::string Notepad::Title() const {
    wchar_t title[1024] = {};
    GetWindowTextW(main_, title, 1024);
    return fs::path(title).string();
}

bool Notepad::HasOverlay() const { return !Children(L"NppInlineMarkdownTable").empty(); }

void Notepad::ShowTab(int index) const {
    SendMessageW(main_, NPPM_ACTIVATEDOC, 0, index);
    Sleep(200);
}

void Notepad::ShowOtherView() const {
    SendMessageW(main_, NPPM_ACTIVATEDOC, 1, 0);
    Sleep(200);
}

void Notepad::Choose(const wchar_t* item) const {
    const UINT id = FindItem(GetMenu(main_), item);
    if (!id) std::printf("menu item not found: %ls\n", item);
    Command(id);
    Sleep(300);
}

bool Notepad::ReplaceAll(const wchar_t* from, const wchar_t* to) const {
    constexpr UINT kReplaceMenu = 43003;                               // IDM_SEARCH_REPLACE
    constexpr int kFindText = 1601, kReplaceText = 1602, kAll = 1609;  // IDFINDWHAT, IDREPLACEWITH, IDREPLACEALL
    PostMessageW(main_, WM_COMMAND, kReplaceMenu, 0);
    HWND dialog = nullptr;
    const bool open = Eventually([&] {
        dialog = nullptr;
        while ((dialog = FindWindowExW(nullptr, dialog, L"#32770", nullptr)) != nullptr) {
            DWORD id = 0;
            GetWindowThreadProcessId(dialog, &id);
            if (id == process_.dwProcessId && GetDlgItem(dialog, kAll) && IsWindowVisible(dialog)) return true;
        }
        return false;
    });
    if (!open) return false;
    SendDlgItemMessageW(dialog, kFindText, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(from));
    SendDlgItemMessageW(dialog, kReplaceText, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(to));
    SendMessageW(dialog, WM_COMMAND, kAll, reinterpret_cast<LPARAM>(GetDlgItem(dialog, kAll)));
    SendMessageW(dialog, WM_CLOSE, 0, 0);
    return true;
}

HWND Notepad::OpenDialog(const wchar_t* item) const {
    PostMessageW(main_, WM_COMMAND, FindItem(GetMenu(main_), item), 0);  // does not return until the dialog is closed
    HWND dialog = nullptr;
    Eventually([&] {
        dialog = GetLastActivePopup(main_);
        return dialog != main_ && IsWindowVisible(dialog);
    });
    return dialog != main_ ? dialog : nullptr;
}
std::wstring Notepad::MenuOf(const wchar_t* item) const {
    std::wstring name;
    FindItem(GetMenu(main_), item, &name);
    return name;
}

bool Notepad::IsChecked(const wchar_t* item) const {
    const UINT id = FindItem(GetMenu(main_), item);
    return id && (GetMenuState(GetMenu(main_), id, MF_BYCOMMAND) & MF_CHECKED);
}

void Notepad::Check(const wchar_t* item, bool on) const {
    if (IsChecked(item) == on) return;
    Command(FindItem(GetMenu(main_), item));
    Sleep(200);
}

}  // namespace notepad

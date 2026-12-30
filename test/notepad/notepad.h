// SPDX-License-Identifier: GPL-3.0-or-later
// Tools for running and controlling a real Notepad++ copied to a temporary folder
#pragma once
#include <windows.h>

#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "Scintilla.h"

namespace notepad {

// Moves this thread and every Notepad++ started later to a separate desktop, away from the user's screen, keyboard and mouse.
bool UsePrivateDesktop();

// Waits until the condition is true. Returns false if the time runs out.
bool Eventually(const std::function<bool()>& condition, int milliseconds = 3000);

// A picture of a window
struct Image {
    int width = 0, height = 0;
    std::vector<COLORREF> pixels;
    // The color of a pixel, or CLR_INVALID outside
    COLORREF At(int x, int y) const {
        return x < 0 || y < 0 || x >= width || y >= height
            ? CLR_INVALID : pixels[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)];
    }
    void Save(const std::filesystem::path& path) const;
};

// The look of each character and the line layout. Used to compare whether two editors look the same.
struct Look {
    std::map<std::string, sptr_t> summary;
    std::vector<std::vector<sptr_t>> characters;
};
std::string Difference(const Look& got, const Look& want);  // an empty string if they are the same

// One of the two editors of a running Notepad++, used through window messages
class Editor {
public:
    explicit Editor(HWND hwnd = nullptr) : hwnd_(hwnd) {}
    HWND Handle() const { return hwnd_; }
    sptr_t operator()(UINT msg, uptr_t w = 0, sptr_t l = 0) const { return SendMessageW(hwnd_, msg, w, l); }

    sptr_t CaretLine() const { return (*this)(SCI_LINEFROMPOSITION, (*this)(SCI_GETCURRENTPOS)); }
    void GoTo(sptr_t line) const { (*this)(SCI_GOTOPOS, (*this)(SCI_POSITIONFROMLINE, line)); }
    // Rows of space below a line
    int ExtraRows(sptr_t line) const { return static_cast<int>((*this)(SCI_ANNOTATIONGETLINES, line)); }
    int LineHeight() const { return static_cast<int>((*this)(SCI_TEXTHEIGHT, 0)); }
    // y coordinate of a line
    int LineTop(sptr_t line) const;
    bool IsSource(sptr_t line) const;  // whether no character is hidden
    std::string Text() const;
    // Inserts text as one edit, without the automatic indentation of Notepad++.
    void Insert(sptr_t pos, const std::string& text) const;
    std::string Selected() const {
        const auto from = static_cast<size_t>((*this)(SCI_GETSELECTIONSTART)), to = static_cast<size_t>((*this)(SCI_GETSELECTIONEND));
        return Text().substr(from, to - from);
    }
    // The look of the whole document
    Look Capture() const;
    // On a hidden desktop only the headings and tables of the overlay are captured; the Direct2D body is blank.
    Image Picture() const;

    // Presses a key once.
    void Key(WPARAM key) const;
    void MouseDown(int x, int y, WPARAM keys = 0) const;
    void MouseUp(int x, int y) const;
    void Click(int x, int y) const { MouseDown(x, y); MouseUp(x, y); }
    // Clicks the same place repeatedly, through the message queue so that every click has its own time.
    // If dragTo is not 0, the last click drags to that x coordinate.
    void Clicks(int x, int y, int count, int dragTo = 0) const;
    // x coordinate where the text starts, after the margins
    int TextLeft() const { return static_cast<int>((*this)(SCI_POINTXFROMPOSITION, 0, 0)); }

private:
    // Moves the real mouse there, and presses or releases its button if flags say so. Works only on the visible desktop,
    // and is needed there, because Windows reports the real state of the mouse to Notepad++ too.
    bool RealMouse(int x, int y, DWORD flags = 0) const;
    // Sends input as if Shift, Ctrl and Alt were not pressed,
    // because the state of keys the user is really holding down reaches the separate desktop too.
    // With post, it goes through the message queue.
    void Send(UINT msg, WPARAM w, LPARAM l, bool post = false) const;

    HWND hwnd_ = nullptr;
};

// How to start Notepad++
struct Options {
    bool plugin = true;
    std::string language;  // file name of the language Notepad++ is shown in, such as korean.xml, or empty for English
    std::string settings;  // saved as rendercustom.json unless empty
    std::string settingsBesideDll;  // the same, in the folder of the DLL
    std::vector<std::string> files = {"a.md"};
    std::string text;
    std::map<std::string, std::string> others;  // more files in the same folder that are not opened, with their text
};

// A Notepad++ copied to a temporary folder. The folder is removed at the end.
class Notepad {
public:
    // Starts it and waits for its window. See Started.
    explicit Notepad(const Options& setup);
    ~Notepad();
    Notepad(const Notepad&) = delete;
    Notepad& operator=(const Notepad&) = delete;

    bool Started() const { return main_ != nullptr; }
    bool Close();  // true if it ended by itself
    // Makes the process call ExitProcess without closing its windows, as some tools end programs.
    // Returns its exit code, or STILL_ACTIVE if it does not end.
    DWORD ForceExit(UINT code);
    // The editors of the left and the right view
    std::vector<Editor> Editors() const;
    HWND Main() const { return main_; }
    const std::filesystem::path& Folder() const { return dir_; }  // of the documents
    std::filesystem::path PluginFolder() const { return dir_ / "plugins" / "NppInlineMarkdown"; }  // of the DLL
    std::filesystem::path SettingsFile() const { return dir_ / "plugins" / "Config" / "NppInlineMarkdown" / "rendercustom.json"; }
    std::string Title() const;  // of the window, with the path of the document shown
    // Whether the window of the overlay is visible
    bool HasOverlay() const;
    void Resize(int width, int height) const { MoveWindow(main_, 0, 0, width, height, TRUE); }
    void Command(UINT id) const { SendMessageW(main_, WM_COMMAND, id, 0); }
    void ShowTab(int index) const;  // left view
    void ShowOtherView() const;     // switches to the right view
    void Choose(const wchar_t* item) const;  // chooses the menu item whose name starts with this text
    HWND OpenDialog(const wchar_t* item) const;  // chooses a menu item that opens a dialog. Returns the dialog, or nullptr
    std::wstring MenuOf(const wchar_t* item) const;  // name of the menu that has the item whose name starts with this text
    // Items of the plugin menu that turn on and off
    bool IsChecked(const wchar_t* item) const;
    void Check(const wchar_t* item, bool on) const;
    // Replace All in the document shown, with the Replace window of Notepad++. Returns false if the window does not open.
    bool ReplaceAll(const wchar_t* from, const wchar_t* to) const;

private:
    // Its visible child windows of this window class
    std::vector<HWND> Children(const wchar_t* type) const;

    std::filesystem::path dir_;
    PROCESS_INFORMATION process_{};
    HWND main_ = nullptr;
};

}  // namespace notepad

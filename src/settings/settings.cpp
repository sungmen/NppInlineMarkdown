// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings/settings.h"

#include <fstream>
#include <iterator>

#include "default_theme.h"
#include "settings/dialog.h"

namespace settings {
namespace {

HINSTANCE g_module = nullptr;

// Returns false if there is no file or it cannot be read.
bool ReadFileText(std::string& json) {
    std::ifstream in(Path().c_str(), std::ios::binary);
    if (!in) return false;
    json.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return !in.bad();
}

// Write to a temporary file and then swap it in, so that the original file survives a failed write.
bool WriteFileText(const std::string& json) {
    const std::wstring path = Path(), temp = path + L".tmp";
    if (path.empty()) return false;
    {
        std::ofstream out(temp.c_str(), std::ios::binary | std::ios::trunc);
        out.write(json.data(), static_cast<std::streamsize>(json.size()));
        out.close();
        if (!out) {
            DeleteFileW(temp.c_str());
            return false;
        }
    }
    if (MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileW(temp.c_str());
    return false;
}

}  // namespace

void Init(HINSTANCE instance) { g_module = instance; }

std::wstring Path() {
    wchar_t path[MAX_PATH] = {};
    const DWORD length = GetModuleFileNameW(g_module, path, MAX_PATH);
    if (!length || length >= MAX_PATH) return {};
    std::wstring file(path, length);
    file.resize(file.find_last_of(L'\\') + 1);
    return file + L"rendercustom.json";
}

bool Load(theme::Theme& theme) {
    theme = theme::Theme();
    theme.Load(kDefaultThemeJson);
    std::string json;
    return !ReadFileText(json) || theme.Load(json);
}

bool SaveCustom(HWND owner, const std::string& element, const std::vector<theme::Change>& changes) {
    const auto fail = [&](const wchar_t* en, const wchar_t* ko) {
        const std::wstring text = std::wstring(dialog::Korean() ? ko : en) + L"\n\n" + Path();
        MessageBoxW(owner, text.c_str(), L"NppInlineMarkdown", MB_OK | MB_ICONWARNING);
        return false;
    };
    std::string json;
    if (!ReadFileText(json)) {
        // Do not overwrite a file that exists but cannot be read.
        if (GetFileAttributesW(Path().c_str()) != INVALID_FILE_ATTRIBUTES)
            return fail(L"Cannot read the settings file.", L"설정 파일을 읽을 수 없습니다.");
        json = "{\n}\n";
    } else if (json.find_first_not_of(" \t\r\n") == std::string::npos) {
        json = "{\n}\n";
    }
    if (!theme::EditCustom(json, element, changes))
        return fail(L"The settings file is not valid JSON, so nothing was saved. Fix it and try again.",
                    L"설정 파일의 JSON 문법이 잘못되어 저장하지 않았습니다. 파일을 고친 뒤 다시 시도하세요.");
    if (!WriteFileText(json))
        return fail(L"Cannot write the settings file. Check the folder permissions.",
                    L"설정 파일을 쓸 수 없습니다. 폴더 쓰기 권한을 확인하세요.");
    return true;
}

}  // namespace settings

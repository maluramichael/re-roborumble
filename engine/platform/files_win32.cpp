#include "platform/files.h"

#include <windows.h>

namespace rr {

std::string narrow(const std::wstring& text) {
    const int n = WideCharToMultiByte(CP_ACP, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string out(n > 0 ? n - 1 : 0, '\0');
    if (n > 1) WideCharToMultiByte(CP_ACP, 0, text.c_str(), -1, out.data(), n, nullptr, nullptr);
    return out;
}

std::wstring widen(const std::string& text) {
    const int n = MultiByteToWideChar(CP_ACP, 0, text.c_str(), -1, nullptr, 0);
    std::wstring out(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_ACP, 0, text.c_str(), -1, out.data(), n);
    return out;
}

std::string utf8(const std::wstring& text) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string out(n > 0 ? n - 1 : 0, '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, out.data(), n, nullptr, nullptr);
    return out;
}

bool make_folder(const std::wstring& folder) {
    return CreateDirectoryW(folder.c_str(), nullptr) != 0 || GetLastError() == ERROR_ALREADY_EXISTS;
}

void remove_path(const std::wstring& path) {
    if (!DeleteFileW(path.c_str())) RemoveDirectoryW(path.c_str());
}

FILE* open_for_reading(const std::wstring& path) {
    return _wfopen(path.c_str(), L"rb");
}

bool file_exists(const std::wstring& path) {
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

std::vector<std::wstring> pak_files(const std::wstring& folder) {
    std::vector<std::wstring> out;
    WIN32_FIND_DATAW found;
    const HANDLE search = FindFirstFileW((folder + L"/*.pak").c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) return out;
    do {
        out.push_back(folder + L"/" + found.cFileName);
    } while (FindNextFileW(search, &found));
    FindClose(search);
    return out;
}

bool replace_file(const std::wstring& from, const std::wstring& to) {
    return MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}

std::wstring program_folder() {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    const std::wstring full = path;
    return full.substr(0, full.find_last_of(L"\\/"));
}

}  // namespace rr

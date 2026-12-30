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

std::wstring stream_name(const std::string& path) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    std::wstring out(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, out.data(), n);
    return out;
}

std::string path_name(const std::wstring& name) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, name.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string out(n > 0 ? n - 1 : 0, '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, name.c_str(), -1, out.data(), n, nullptr, nullptr);
    return out;
}

bool make_folder(const std::string& folder) {
    return CreateDirectoryW(stream_name(folder).c_str(), nullptr) != 0 || GetLastError() == ERROR_ALREADY_EXISTS;
}

void remove_path(const std::string& path) {
    const std::wstring wide = stream_name(path);
    if (!DeleteFileW(wide.c_str())) RemoveDirectoryW(wide.c_str());
}

FILE* open_for_reading(const std::string& path) {
    return _wfopen(stream_name(path).c_str(), L"rb");
}

bool file_exists(const std::string& path) {
    return GetFileAttributesW(stream_name(path).c_str()) != INVALID_FILE_ATTRIBUTES;
}

std::vector<std::string> pak_files(const std::string& folder) {
    std::vector<std::string> out;
    WIN32_FIND_DATAW found;
    const HANDLE search = FindFirstFileW(stream_name(folder + "/*.pak").c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) return out;
    do {
        out.push_back(folder + "/" + path_name(found.cFileName));
    } while (FindNextFileW(search, &found));
    FindClose(search);
    return out;
}

bool replace_file(const std::string& from, const std::string& to) {
    return MoveFileExW(stream_name(from).c_str(), stream_name(to).c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}

std::string program_folder() {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    const std::wstring full = path;
    return path_name(full.substr(0, full.find_last_of(L"\\/")));
}

}  // namespace rr

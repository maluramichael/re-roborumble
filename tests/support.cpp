#include "support.h"

#include <windows.h>

#include <cstdio>

namespace rr::test {

std::wstring widen(const std::string& path) {
    const int n = MultiByteToWideChar(CP_ACP, 0, path.c_str(), -1, nullptr, 0);
    std::wstring wide(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_ACP, 0, path.c_str(), -1, wide.data(), n);
    return wide;
}

std::wstring temp_folder(const wchar_t* name) {
    wchar_t temp[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, temp);
    const std::wstring folder = std::wstring(temp) + name;
    CreateDirectoryW(folder.c_str(), nullptr);
    return folder;
}

std::wstring exe_folder() {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    const std::wstring full = path;
    return full.substr(0, full.find_last_of(L"\\/"));
}

void write_file(const std::wstring& path, const std::vector<uint8_t>& data) {
    if (FILE* f = _wfopen(path.c_str(), L"wb")) {
        std::fwrite(data.data(), 1, data.size(), f);
        std::fclose(f);
    }
}

std::vector<uint8_t> read_file(const std::wstring& path) {
    std::vector<uint8_t> data;
    if (FILE* f = _wfopen(path.c_str(), L"rb")) {
        uint8_t block[4096];
        for (size_t n; (n = std::fread(block, 1, sizeof(block), f)) > 0;) data.insert(data.end(), block, block + n);
        std::fclose(f);
    }
    return data;
}

}  // namespace rr::test

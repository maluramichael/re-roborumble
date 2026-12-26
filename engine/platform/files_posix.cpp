#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <system_error>
#include <utility>

#include <re/ci_path.h>

#include "assets/text.h"
#include "platform/files.h"

namespace rr {

// std::filesystem of libc++ takes narrow names as UTF-8.
// The game folder's files come in any upper and lower case (PAK2/TOPWARE.AVI).
std::string stream_name(const std::wstring& path) {
    return re::ci_path(narrow(path));
}

std::string narrow(const std::wstring& text) {
    return std::filesystem::path(text).string();
}

std::wstring widen(const std::string& text) {
    return std::filesystem::path(text).wstring();
}

std::string utf8(const std::wstring& text) {
    return narrow(text);  // UTF-8 here
}

bool make_folder(const std::wstring& folder) {
    std::error_code error;
    std::filesystem::create_directory(stream_name(folder), error);
    return std::filesystem::is_directory(stream_name(folder), error);
}

void remove_path(const std::wstring& path) {
    std::error_code error;
    std::filesystem::remove(stream_name(path), error);
}

FILE* open_for_reading(const std::wstring& path) {
    return std::fopen(stream_name(path).c_str(), "rb");
}

bool file_exists(const std::wstring& path) {
    std::error_code error;
    return std::filesystem::exists(stream_name(path), error);
}

std::vector<std::wstring> pak_files(const std::wstring& folder) {
    std::vector<std::pair<std::string, std::wstring>> found;  // sorted as Windows lists them, without regard to case
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(stream_name(folder), error)) {
        const std::string name = lower(entry.path().filename().string());
        if (entry.path().extension().string().size() == 4 && name.rfind(".pak") == name.size() - 4)
            found.emplace_back(name, folder + L"/" + entry.path().filename().wstring());
    }
    std::sort(found.begin(), found.end());
    std::vector<std::wstring> out;
    out.reserve(found.size());
    for (auto& file : found) out.push_back(std::move(file.second));
    return out;
}

bool replace_file(const std::wstring& from, const std::wstring& to) {
    std::error_code error;
    std::filesystem::rename(from, to, error);
    return !error;
}

std::wstring program_folder() {
#ifdef __APPLE__
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::string path(size, '\0');
    if (_NSGetExecutablePath(path.data(), &size) != 0) return L".";
    return std::filesystem::path(path.c_str()).parent_path().wstring();
#else
    std::error_code error;
    const std::filesystem::path path = std::filesystem::read_symlink("/proc/self/exe", error);
    return error ? L"." : path.parent_path().wstring();
#endif
}

}  // namespace rr

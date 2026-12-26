// What the engine needs of files beyond the standard library of the XP build: files_win32.cpp and files_posix.cpp.
// Paths are wide with '/' (Windows takes '\' as well); on macOS they are UTF-8 for the system.
#pragma once
#include <cstdio>
#include <string>
#include <vector>

namespace rr {

// The path as std::ifstream and std::ofstream take it: only Microsoft's library opens wide names.
#ifdef _WIN32
inline std::wstring stream_name(const std::wstring& path) {
    return path;
}
#else
std::string stream_name(const std::wstring& path);
#endif

// A name in the code page of the system (UTF-8 on macOS) and back.
std::string narrow(const std::wstring& text);
std::wstring widen(const std::string& text);

// The same in UTF-8, for what takes its paths so.
std::string utf8(const std::wstring& text);

// Creates the folder; true if it is there afterwards.
bool make_folder(const std::wstring& folder);
// Removes a file or an empty folder.
void remove_path(const std::wstring& path);
// Null if it does not open for reading.
FILE* open_for_reading(const std::wstring& path);
bool file_exists(const std::wstring& path);
// The .pak files of a folder with their folder, in the order of their names.
std::vector<std::wstring> pak_files(const std::wstring& folder);
// Renames a file over another one.
bool replace_file(const std::wstring& from, const std::wstring& to);
// The folder of the running program, without a slash at the end.
std::wstring program_folder();

}  // namespace rr

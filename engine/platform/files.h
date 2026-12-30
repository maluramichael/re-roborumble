// What the engine needs of files beyond the standard library of the XP build: files_win32.cpp and files_posix.cpp.
// A path is a std::string in UTF-8 with '/' (Windows takes '\' as well). Wide strings exist only where Windows is
// called.
#pragma once
#include <cstdio>
#include <string>
#include <vector>

namespace rr {

// The path as std::ifstream and std::ofstream take it: wide on Windows, where only Microsoft's library opens wide
// names, elsewhere with the case the file has on the disk.
#ifdef _WIN32
std::wstring stream_name(const std::string& path);
// What Windows gives (arguments, found files, folders) as UTF-8.
std::string path_name(const std::wstring& name);

// A name in the code page of the system and back, only for what really means it: narrow() the log in app/main.cpp
// (anvil opens it with fopen), widen() the arguments of the test program (tests/platform_win32.cpp).
std::string narrow(const std::wstring& text);
std::wstring widen(const std::string& text);
#else
std::string stream_name(const std::string& path);
#endif

// Creates the folder; true if it is there afterwards.
bool make_folder(const std::string& folder);
// Removes a file or an empty folder.
void remove_path(const std::string& path);
// Null if it does not open for reading.
FILE* open_for_reading(const std::string& path);
bool file_exists(const std::string& path);
// The .pak files of a folder with their folder, in the order of their names.
std::vector<std::string> pak_files(const std::string& folder);
// Renames a file over another one.
bool replace_file(const std::string& from, const std::string& to);
// The folder of the running program, without a slash at the end.
std::string program_folder();

}  // namespace rr

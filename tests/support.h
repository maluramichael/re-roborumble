#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace rr::test {

std::wstring widen(const std::string& path);
// A fresh folder below the test's own temp folder.
std::wstring temp_folder(const wchar_t* name);
std::wstring exe_folder();
void write_file(const std::wstring& path, const std::vector<uint8_t>& data);
std::vector<uint8_t> read_file(const std::wstring& path);

}  // namespace rr::test

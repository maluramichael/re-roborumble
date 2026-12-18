#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace rr::test {

// How many of pixels the two renderers may differ in on game data: affine texture coordinates that fall on the edge of
// a texel are rounded by the card in its own precision. Exact pictures of made up data: test_gfx.cpp.
inline size_t renderer_slack(size_t pixels) {
    return pixels / 50000;
}
std::wstring widen(const std::string& path);
// A fresh folder below the test's own temp folder.
std::wstring temp_folder(const wchar_t* name);
std::wstring exe_folder();
void write_file(const std::wstring& path, const std::vector<uint8_t>& data);
std::vector<uint8_t> read_file(const std::wstring& path);

}  // namespace rr::test

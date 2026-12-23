#include "support.h"

#include <fstream>
#include <iterator>

#include "platform/files.h"

namespace rr::test {

std::wstring widen(const std::string& path) {
    return rr::widen(path);
}

std::wstring exe_folder() {
    return program_folder();
}

void write_file(const std::wstring& path, const std::vector<uint8_t>& data) {
    std::ofstream file(stream_name(path), std::ios::binary);
    file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
}

std::vector<uint8_t> read_file(const std::wstring& path) {
    std::ifstream file(stream_name(path), std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

}  // namespace rr::test

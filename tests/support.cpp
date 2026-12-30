#include "support.h"

#include "re/file.h"

namespace rr::test {

std::string exe_folder() {
    return re::executable_dir();
}

void write_file(const std::string& path, const std::vector<uint8_t>& data) {
    re::write_file(re::native_path(path), data);
}

std::vector<uint8_t> read_file(const std::string& path) {
    std::string data;
    if (!re::read_file(re::native_path(path), &data)) return {};
    return {data.begin(), data.end()};
}

void make_folder(const std::string& folder) {
    re::make_dirs(folder);
}

void remove_file(const std::string& path) {
    re::remove_file(path);
}

}  // namespace rr::test

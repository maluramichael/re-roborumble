#include "assets/pak.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>

namespace rr {
namespace {

struct FileCloser {
    void operator()(FILE* f) const { std::fclose(f); }
};
using File = std::unique_ptr<FILE, FileCloser>;

File open(const std::wstring& path) {
    File f(_wfopen(path.c_str(), L"rb"));
    if (!f) throw std::runtime_error("cannot open a PAK archive");
    return f;
}

std::string key(const std::string& name) {
    std::string k = name;
    for (char& c : k) {
        if (c == '\\') c = '/';
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return k;
}

void read_exact(FILE* f, void* to, size_t size) {
    if (std::fread(to, 1, size, f) != size) throw std::runtime_error("PAK archive ends early");
}

uint32_t read_u32(FILE* f) {
    uint8_t b[4];
    read_exact(f, b, 4);
    return b[0] | b[1] << 8 | b[2] << 16 | static_cast<uint32_t>(b[3]) << 24;
}

}  // namespace

std::wstring find_pak_folder(const std::wstring& game_dir) {
    for (const wchar_t* sub : {L"/PAK", L"/DATA/PAK", L"/DATA/DATA/PAK"}) {
        const std::wstring folder = game_dir + sub;
        if (GetFileAttributesW((folder + L"/BKG.PAK").c_str()) != INVALID_FILE_ATTRIBUTES) return folder;
    }
    return {};
}

PakSet::PakSet(const std::wstring& pak_folder) {
    WIN32_FIND_DATAW found;
    const HANDLE search = FindFirstFileW((pak_folder + L"/*.pak").c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) throw std::runtime_error("no PAK archives");
    do {
        archives_.push_back(pak_folder + L"/" + found.cFileName);
    } while (FindNextFileW(search, &found));
    FindClose(search);

    for (size_t a = 0; a < archives_.size(); ++a) {
        const File f = open(archives_[a]);
        std::fseek(f.get(), 0, SEEK_END);
        const long end = std::ftell(f.get());
        std::fseek(f.get(), 0, SEEK_SET);
        char magic[4];
        read_exact(f.get(), magic, 4);
        if (std::memcmp(magic, "VFSD", 4) != 0) throw std::runtime_error("PAK archive has no VFSD header");
        for (uint32_t count = read_u32(f.get()); count; --count) {
            uint8_t length = 0;
            read_exact(f.get(), &length, 1);
            std::string name(length, '\0');
            read_exact(f.get(), name.data(), length);
            const uint32_t size = read_u32(f.get());
            const long offset = std::ftell(f.get());
            if (size > static_cast<uint32_t>(end - offset) || std::fseek(f.get(), static_cast<long>(size), SEEK_CUR))
                throw std::runtime_error(name + ": data beyond the end of the archive");
            entries_[key(name)] = {a, static_cast<uint32_t>(offset), size};
        }
        read_exact(f.get(), magic, 4);
        if (std::memcmp(magic, "DSFV", 4) != 0 || std::ftell(f.get()) != end)
            throw std::runtime_error("PAK archive does not end with its DSFV footer");
    }
}

std::vector<std::string> PakSet::names() const {
    std::vector<std::string> out;
    out.reserve(entries_.size());
    for (const auto& entry : entries_) out.push_back(entry.first);
    return out;
}

bool PakSet::contains(const std::string& name) const {
    return entries_.count(key(name)) != 0;
}

std::vector<uint8_t> PakSet::read(const std::string& name) const {
    const auto it = entries_.find(key(name));
    if (it == entries_.end()) throw std::runtime_error(name + ": not in the PAK archives");
    const File f = open(archives_[it->second.archive]);
    std::fseek(f.get(), static_cast<long>(it->second.offset), SEEK_SET);
    std::vector<uint8_t> data(it->second.size);
    read_exact(f.get(), data.data(), data.size());
    return data;
}

}  // namespace rr

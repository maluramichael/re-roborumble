#include "assets/pak.h"

#include <cstring>
#include <stdexcept>

#include <re/file.h>

#include "assets/text.h"

namespace rr {
namespace {

std::string key(const std::string& name) {
    std::string k = name;
    for (char& c : k) {
        if (c == '\\') c = '/';
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return k;
}

// Reads one archive's index front to back.
class Cursor {
public:
    explicit Cursor(const std::string& path) : file_(path) {}

    std::vector<uint8_t> take(size_t size) {
        if (size > left()) throw std::runtime_error("PAK archive ends early");
        std::vector<uint8_t> out = file_.read_at(at_, size);
        at_ += size;
        return out;
    }
    uint32_t u32() {
        const std::vector<uint8_t> b = take(4);
        return b[0] | b[1] << 8 | b[2] << 16 | static_cast<uint32_t>(b[3]) << 24;
    }
    void skip(uint64_t size) { at_ += size; }
    uint64_t at() const { return at_; }
    uint64_t left() const { return file_.size() - at_; }

private:
    re::RandomAccessFile file_;
    uint64_t at_ = 0;
};

}  // namespace

std::string find_pak_folder(const std::string& game_dir) {
    for (const char* sub : {"/PAK", "/DATA/PAK", "/DATA/DATA/PAK"}) {
        const std::string folder = game_dir + sub;
        if (re::file_exists(re::native_path(folder + "/BKG.PAK"))) return folder;
    }
    return {};
}

std::vector<std::string> pak_files(const std::string& folder) {
    std::vector<std::string> out;
    for (const std::string& name : re::list_dir(re::native_path(folder), false)) {
        const std::string low = lower(name);
        if (low.size() >= 4 && low.compare(low.size() - 4, 4, ".pak") == 0) out.push_back(folder + "/" + name);
    }
    return out;
}

PakSet::PakSet(const std::string& pak_folder) : archives_(pak_files(pak_folder)) {
    if (archives_.empty()) throw std::runtime_error("no PAK archives");

    for (size_t a = 0; a < archives_.size(); ++a) {
        Cursor in(archives_[a]);
        if (std::memcmp(in.take(4).data(), "VFSD", 4) != 0) throw std::runtime_error("PAK archive has no VFSD header");
        for (uint32_t count = in.u32(); count; --count) {
            const std::vector<uint8_t> raw = in.take(in.take(1)[0]);
            const std::string name(raw.begin(), raw.end());
            const uint32_t size = in.u32();
            // Offsets are kept as 32 bit; no archive of the game comes near.
            if (size > in.left() || in.at() + size > UINT32_MAX)
                throw std::runtime_error(name + ": data beyond the end of the archive");
            entries_[key(name)] = {a, static_cast<uint32_t>(in.at()), size};
            in.skip(size);
        }
        if (std::memcmp(in.take(4).data(), "DSFV", 4) != 0 || in.left() != 0)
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
    return re::RandomAccessFile(archives_[it->second.archive]).read_at(it->second.offset, it->second.size);
}

}  // namespace rr

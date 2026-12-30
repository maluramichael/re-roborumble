// The game's PAK archives: "VFSD", u32 count, per entry u8 name length, name, u32 size, data; "DSFV" at the end.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace rr {

// Folder with the archives below a game folder: the folder of an installation (DATA/PAK, as GOG lays it out),
// of the CD (DATA/DATA/PAK) or the data folder itself (PAK). Empty if there is none.
std::string find_pak_folder(const std::string& game_dir);

// The .pak files of a folder with their folder, in the order of their names.
std::vector<std::string> pak_files(const std::string& folder);

// Index over all *.pak files of one folder. Data is read on demand.
class PakSet {
public:
    // Reads the index of every archive. Throws std::runtime_error on an unreadable or malformed archive.
    explicit PakSet(const std::string& pak_folder);

    size_t archive_count() const { return archives_.size(); }
    // Entry names, lower case with '/', sorted.
    std::vector<std::string> names() const;
    bool contains(const std::string& name) const;
    // Name is matched without regard to case or slash direction. Throws std::runtime_error if missing.
    std::vector<uint8_t> read(const std::string& name) const;

private:
    struct Entry {
        size_t archive;
        uint32_t offset;
        uint32_t size;
    };
    std::vector<std::string> archives_;
    std::map<std::string, Entry> entries_;
};

}  // namespace rr

#include <windows.h>

#include <cwchar>
#include <stdexcept>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "re/test.h"
#include "support.h"

using re::test::check;
using rr::test::temp_folder;
using rr::test::write_file;

namespace {

std::vector<uint8_t> bytes(const std::string& s) {
    return {s.begin(), s.end()};
}

const std::string kEntry = std::string("\x07", 1) + "a\\B.txt" + std::string("\x02\0\0\0", 4) + "hi";
const std::string kGood = std::string("VFSD\x01\0\0\0", 8) + kEntry + "DSFV";

bool rejects(const std::string& archive) {
    const std::wstring folder = temp_folder(L"pak-broken");
    write_file(folder + L"/bkg.pak", bytes(archive));
    try {
        const rr::PakSet paks(folder);
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

}  // namespace

RE_TEST(pak_reads_and_rejects) {
    const std::wstring folder = temp_folder(L"pak-good");
    write_file(folder + L"/bkg.pak", bytes(kGood));
    const rr::PakSet paks(folder);
    check(paks.names() == std::vector<std::string>{"a/b.txt"}, "one entry, name in lower case with '/'");
    check(paks.read("A\\b.TXT") == bytes("hi"), "read without regard to case and slash");
    check(!paks.contains("a/c.txt"), "a missing name is not contained");
    check(rejects(kGood.substr(0, kGood.size() - 1)), "a cut off footer is rejected");
    check(rejects(kGood + "x"), "data after the footer is rejected");
    check(rejects(std::string("VFSD\x02\0\0\0", 8) + kEntry + "DSFV"), "a wrong count is rejected");
    check(rejects(kGood.substr(0, 20)), "a cut off entry is rejected");
}

RE_TEST(pak_finds_folder) {
    int number = 0;
    for (const wchar_t* layout : {L"PAK", L"DATA/PAK", L"DATA/DATA/PAK"}) {
        const std::wstring root = temp_folder((L"layout" + std::to_wstring(++number)).c_str());
        std::wstring path = root;
        for (const wchar_t* part = layout; *part;) {
            const size_t n = std::wcscspn(part, L"/");
            path += L"/" + std::wstring(part, n);
            CreateDirectoryW(path.c_str(), nullptr);
            part += part[n] ? n + 1 : n;
        }
        write_file(path + L"/BKG.PAK", bytes(kGood));
        check(rr::find_pak_folder(root) == root + L"/" + layout,
              "finds the archives in layout " + std::to_string(number));
    }
    check(rr::find_pak_folder(temp_folder(L"layout-empty")).empty(), "no archives, no folder");
}

RE_TEST_DATA(pak_reads_all) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    check(paks.archive_count() == 16, "16 archives");
    const std::vector<std::string> names = paks.names();
    check(names.size() == 2108, "2108 entries, got " + std::to_string(names.size()));
    size_t total = 0;
    for (const std::string& name : names) total += paks.read(name).size();
    check(total > 0, "every entry reads, " + std::to_string(total) + " bytes");
    re::test::progress("pak_entries", static_cast<long long>(names.size()), 2108);
}

#include <cwchar>
#include <stdexcept>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "platform/files.h"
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
            rr::test::make_folder(path);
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

RE_TEST(files_work_in_a_folder_outside_ascii) {
    const std::wstring folder = temp_folder(L"files-\u00fc-\u0416");
    const std::wstring inner = folder + L"/inner-\u00fc-\u0416";
    const std::wstring fresh = inner + L"/new-\u0416.txt", old = inner + L"/old-\u00fc.txt";
    check(rr::make_folder(inner), "makes the folder");
    check(rr::make_folder(inner), "and finds it there the second time");
    write_file(fresh, bytes("hi"));
    write_file(old, bytes("before"));
    check(rr::file_exists(fresh), "the file written through stream_name is there");
    char read[3] = {};
    if (FILE* file = rr::open_for_reading(fresh)) {
        check(std::fread(read, 1, 2, file) == 2, "two bytes");
        std::fclose(file);
    }
    check(std::string(read) == "hi", "opens it for reading");
    check(rr::replace_file(fresh, old), "renames it over another file");
    check(!rr::file_exists(fresh) && rr::test::read_file(old) == bytes("hi"), "which then holds it");
    write_file(inner + L"/b.pak", {});
    write_file(inner + L"/A.pak", {});
    check(rr::pak_files(inner) == std::vector<std::wstring>{inner + L"/A.pak", inner + L"/b.pak"},
          "lists the archives in the order of their names");
    for (const std::wstring& path : {inner + L"/b.pak", inner + L"/A.pak", old, inner, folder}) rr::remove_path(path);
    check(!rr::file_exists(folder), "removes files and empty folders");
}

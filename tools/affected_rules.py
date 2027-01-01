"""Table and settings of tools/affected.py for re-roborumble (the engine is a copy of re-playbook templates/tools)."""

from pathlib import Path

EVERYTHING = "*"

SOURCES = r"(engine|app|launcher|setup|tests|third_party)/.+\.(cpp|h|c)$"  # C++ read for the include graph
# After the folder of the including file; stb_vorbis_api.h includes stb_vorbis.c.
INCLUDE_DIRS = ("engine", "app", "launcher", "setup", "third_party/stb_vorbis", "tests", "")
TESTS = r"tests/test_[^/]+\.cpp$"  # the test sources, each with its cases; support.cpp and platform_*.cpp implement
CASE = r"^(?:RE_TEST|RE_TEST_DATA|RE_TEST_NEEDS)\((\w+)\)"  # anvil include/re/test.h, no macros of our own
# Tests that start a program beside the test program (tests/support.cpp run_game, run_program, run_exe) need all of it.
STARTS = {
    r"tests/test_(app|performance|reports|showcase)\.cpp$": ("app/main.cpp",),
    r"tests/test_launcher\.cpp$": ("launcher/main.cpp", "app/main.cpp"),
    r"tests/test_installer\.cpp$": ("setup/main.cpp", "launcher/main.cpp", "app/main.cpp"),
}
SMOKE = ()  # every case without game data runs anyway, in one process
# What a case starts or reads beside the test program (as BESIDE of tools/run_tests.py). The cases write fixed names
# there, so each case that runs at the same time gets a folder of its own with links to these and the test program.
SLOT_FILES = ("roborumble.exe", "re-roborumble-launcher.exe", "re-roborumble-setup.exe", "OFL-Archivo.txt",
              "roborumble", "re-roborumble-launcher")

# The normal build of the project, so --run finds what the work before it has built. --game names a folder that does
# not exist: tools/build.py would copy the programs into the game data, which the selector only reads.
PROGRAM = {"win32": ".local/bin/roborumble_test.exe", "darwin": ".local/bin-mac/roborumble_test",
           "linux": ".local/bin-mac/roborumble_test"}
BUILD = {"win32": [["uv", "run", "--no-project", "python", "-I", "tools/build.py", "--no-test", "--game",
                    ".local/affected/no-copy"]],
         "darwin": [["sh", "tools/build-mac.sh"]], "linux": [["sh", "tools/build-mac.sh"]]}
# --record, Windows only: a Release build of its own with a linker map, which tells what each case ran.
RECORD_DIR = ".local/build-record"
RECORD_PROGRAM = f"{RECORD_DIR}/bin/Release/roborumble_test.exe"
RECORD_BUILD = [["cmake", "-S", ".", "-B", RECORD_DIR, "-G", "Visual Studio 17 2022", "-A", "Win32", "-T", "v141_xp",
                 "-DCMAKE_EXE_LINKER_FLAGS_RELEASE=/INCREMENTAL:NO /MAP /OPT:REF /OPT:NOICF",
                 f"-DCMAKE_RUNTIME_OUTPUT_DIRECTORY={Path(__file__).resolve().parent.parent.as_posix()}/{RECORD_DIR}/bin"],
                ["cmake", "--build", RECORD_DIR, "--config", "Release", "--target", "roborumble_test", "--", "/nologo",
                 "/v:minimal", "/m:4", "/p:XPDeprecationWarning=false"]]
CACHE = {"win32": ".local/build/CMakeCache.txt", "darwin": ".local/build-mac/CMakeCache.txt",
         "linux": ".local/build-mac/CMakeCache.txt"}
GAME = ".local/game"  # in the main work tree
GAME_FILE = "PAK/BKG.PAK"  # what the test program looks for (tests/CMakeLists.txt, re_test_main)
ENV = {"ROBORUMBLE_BACKGROUND": "1"}
CASE_TIMEOUT_S = 1900  # the test program stops a case after 1800 s itself

# Read as text by the report cases (tests/test_reports.cpp sources()): every file below engine/, app/ and launcher/.
READ_AS_TEXT = ("report_portable_no_registry_and_no_admin_rights",
                "report_no_original_content_no_assembly_and_no_byte_tables")
PICTURES = "report_no_original_content_every_picture_names_its_source"  # pictures of docs/, launcher/art/
STARTED = ("tests/test_app.cpp", "tests/test_performance.cpp", "tests/test_reports.cpp", "tests/test_showcase.cpp",
           "tests/test_launcher.cpp", "tests/test_installer.cpp")  # the tests that start the programs

# (pattern at the start of the path, tests, reason); the first that matches wins. Tests: EVERYTHING, or a tuple of
# test sources and patterns of case names. A C++ source also selects what the record or the include graph gives.
RULES = (
    (r"docs/(quellen|oracle)\.md$|docs/.*\.(png|jpg|ico|svg)$", (PICTURES,),
     "read by the test that every picture names its source"),
    (r"(LICENSE|NOTICE|THIRD_PARTY\.md)$", ("tests/test_installer.cpp",), "the setup installs it"),
    (r"(docs|progress)/|[^/]+\.md$|\.github/|\.githooks/|\.clang-format$|\.clang-tidy$|\.editorconfig$|\.gitignore$|"
     r"\.recomp\.json$|\.sauber-basis\.json$|tools/release-notes\.md$", (), "documentation and settings of the checks"),
    (r"(.*/)?CMakeLists\.txt$|cmake/|\.gitattributes$", EVERYTHING, "build system"),
    (r"tools/(affected|affected_rules|build|machine|check_names)\.py$|tools/build-mac\.sh$", EVERYTHING,
     "builds or runs the tests"),
    (r"tools/", (), "tool, its own tests are tools/test_*.py"),
    (r"app/(options|main)\.cpp$|engine/game/internal_menu\.cpp$",
     ("launcher_every_switch_and_setting_has_a_control", "report_portable_settings_log_and_saves_lie_beside_the_program",
      "report_folder_names_no_write_rights", *READ_AS_TEXT), "read as text by the test"),
    (r"launcher/art/.*\.png$", ("tests/test_launcher.cpp", "tests/test_reports.cpp", "tests/test_installer.cpp",
                                PICTURES, *READ_AS_TEXT), "picture built into the launcher"),
    (r"(app|launcher)/.*\.(rc|ico)$", (*STARTED, *READ_AS_TEXT), "resource of the programs the tests start"),
    (r"engine/gfx/.*\.hlsl$", READ_AS_TEXT, "source of the checked-in shader headers (*_ps.h), read as text"),
    (r"(engine|app|launcher)/", READ_AS_TEXT, "read as text by the report cases"),
    (r"setup/portable-readme\.txt$", (), "read by tools/build_setup.py for the portable archive"),
)

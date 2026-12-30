// The parts of support.h that need the system: macOS.
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <thread>

#include "platform/files.h"
#include "platform/window.h"
#include "re/gl/api.h"
#include "support.h"

extern char** environ;

namespace rr::test {

namespace {

// The programs write one log beside themselves, which some cases read afterwards: until this process ends, no other
// one starts them.
void only_one_at_a_time() {
    static const int lock = [] {
        const int file = open(narrow(exe_folder() + L"/started.lock").c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0644);
        if (file >= 0) flock(file, LOCK_EX);
        return file;
    }();
    static_cast<void>(lock);
}

}  // namespace

std::wstring temp_folder(const wchar_t* name) {
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / name;
    make_folder(folder.wstring());
    return folder.wstring();
}

void make_folder(const std::wstring& folder) {
    std::error_code error;
    std::filesystem::create_directory(folder, error);
}

void remove_file(const std::wstring& path) {
    std::error_code error;
    std::filesystem::remove(path, error);
}

bool card_expected() {
#ifdef __APPLE__
    return true;
#else
    const char* asked = std::getenv("ROBORUMBLE_TEST_GL");
    return asked && *asked == '1';
#endif
}

bool drawn_by_software_driver() {
    const Window window(L"test", 1, 1);
    if (!make_card_renderer(window.handle())) return false;
    const re::gl::Api gl;  // of the context that is current now
    const std::string card = reinterpret_cast<const char*>(gl.glGetString(re::gl::GL_RENDERER));
    return card.find("llvmpipe") != std::string::npos || card.find("softpipe") != std::string::npos;
}

std::unique_ptr<Renderer> other_renderer(HWND__* window) {
    if (std::unique_ptr<Renderer> card = make_card_renderer(window)) return card;
    if (card_expected()) return nullptr;
    std::printf("     no OpenGL here: compared with a second software renderer\n");
    return make_soft_renderer(nullptr);
}

int run_program(const std::wstring& name, const std::vector<std::wstring>& args) {
    only_one_at_a_time();
    std::vector<std::string> words = {narrow(exe_folder() + L"/" + name)};
    for (const std::wstring& arg : args) words.push_back(narrow(arg));
    std::vector<char*> argv;
    argv.reserve(words.size() + 1);
    for (std::string& word : words) argv.push_back(word.data());
    argv.push_back(nullptr);
    // A group of its own, so that what it starts (the launcher the game) can be ended with it.
    posix_spawnattr_t attributes;
    posix_spawnattr_init(&attributes);
    posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETPGROUP);
    pid_t process = 0;
    const auto started = std::chrono::steady_clock::now();
    const int failed = posix_spawn(&process, argv[0], nullptr, &attributes, argv.data(), environ);
    posix_spawnattr_destroy(&attributes);
    if (failed != 0) return -1;
    int status = 0;
    bool ended = true;
    // A test runs next to builds and games: a start of a second has taken more than 80 s.
    while (waitpid(process, &status, WNOHANG) == 0) {
        if (std::chrono::steady_clock::now() - started >= std::chrono::minutes(5)) {
            kill(-process, SIGKILL);  // our own child and its group
            waitpid(process, &status, 0);
            ended = false;
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    const int code = ended && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    const std::chrono::duration<double> took = std::chrono::steady_clock::now() - started;
    std::printf("     %ls (PID %d): %s %d after %.1f s\n", name.c_str(), static_cast<int>(process),
                ended ? "exit code" : "did not end, stopped by the test:", code, took.count());
    return code;
}

int run_game(const std::vector<std::wstring>& args) {
    return run_program(L"roborumble", args);
}

// The hidden game has no window to send anything to: it reads its input from a file (window_sdl.cpp).
int click_to_quit(const std::vector<std::wstring>& args, const std::vector<Click>& clicks, int wait) {
    const std::string script = narrow(temp_folder(L"input")) + "/" + std::to_string(getpid()) + ".txt";
    {
        std::ofstream file(script);
        file << "wait " << wait << "\n";
        for (const Click& at : clicks) file << "click " << at.x << " " << at.y << "\n";
    }
    std::vector<std::wstring> hidden = args;
    hidden.insert(hidden.begin(), L"-background");
    setenv("ROBORUMBLE_INPUT", script.c_str(), 1);
    const int code = run_game(hidden);
    unsetenv("ROBORUMBLE_INPUT");
    unlink(script.c_str());
    return code;
}

}  // namespace rr::test

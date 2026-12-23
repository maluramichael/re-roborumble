// The parts of support.h that need the system: macOS.
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <thread>

#include "platform/files.h"
#include "support.h"

extern char** environ;

namespace rr::test {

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

std::unique_ptr<Renderer> other_renderer(HWND__*) {
    return make_soft_renderer(nullptr);
}

int run_program(const std::wstring& name, const std::vector<std::wstring>& args) {
    std::vector<std::string> words = {narrow(exe_folder() + L"/" + name)};
    for (const std::wstring& arg : args) words.push_back(narrow(arg));
    std::vector<char*> argv;
    argv.reserve(words.size() + 1);
    for (std::string& word : words) argv.push_back(word.data());
    argv.push_back(nullptr);
    pid_t process = 0;
    if (posix_spawn(&process, argv[0], nullptr, nullptr, argv.data(), environ) != 0) return -1;
    int status = 0;
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(60);
    while (waitpid(process, &status, WNOHANG) == 0) {
        if (std::chrono::steady_clock::now() >= end) {
            kill(process, SIGKILL);  // our own child
            waitpid(process, &status, 0);
            return -1;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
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

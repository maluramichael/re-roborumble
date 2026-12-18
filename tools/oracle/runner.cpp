// Starts the original on a desktop of its own, under a memory limit, and watches the visible desktop while it runs.
//   oracle_runner <game folder> <seconds>      ORACLE_* variables are passed on to the game (see ddraw.cpp)
// Exit codes: 0 the scenario ran to its end, 1 the guard stopped the game (window, sound, display), 2 setup,
// 3 time limit, else the exit code of the game. Template: the runner of re-gruntz (playbook section 24, way 2).
#include <windows.h>
#include <audiopolicy.h>
#include <mmdeviceapi.h>
#include <tlhelp32.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>

namespace {

constexpr const char* kDesktop = "re-roborumble-oracle";

HANDLE g_job = nullptr;
DWORD g_pid = 0;
volatile LONG g_done = 0;
volatile LONG g_violation = 0;
long g_window_checks = 0, g_audio_checks = 0;
std::set<std::string> g_modules;

void say(const char* format, ...) {
    va_list args;
    va_start(args, format);
    std::vprintf(format, args);
    va_end(args);
    std::putchar('\n');
    std::fflush(stdout);
}

void violation(const std::string& why) {
    InterlockedExchange(&g_violation, 1);
    TerminateJobObject(g_job, 99);
    say("VIOLATION, game stopped: %s", why.c_str());
}

BOOL CALLBACK find_window(HWND h, LPARAM found) {
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid == g_pid) *reinterpret_cast<bool*>(found) = true;
    return TRUE;
}

template <class T>
struct Com {
    T* p = nullptr;
    ~Com() {
        if (p) p->Release();
    }
    T* operator->() const { return p; }
    void** out() { return reinterpret_cast<void**>(&p); }
};

bool has_audio_session(IMMDeviceEnumerator* devices_of) {
    Com<IMMDeviceCollection> devices;
    if (FAILED(devices_of->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &devices.p))) return false;
    UINT count = 0;
    devices->GetCount(&count);
    for (UINT i = 0; i < count; ++i) {
        Com<IMMDevice> device;
        Com<IAudioSessionManager2> manager;
        Com<IAudioSessionEnumerator> sessions;
        if (FAILED(devices->Item(i, &device.p))) continue;
        if (FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, manager.out()))) continue;
        if (FAILED(manager->GetSessionEnumerator(&sessions.p))) continue;
        int n = 0;
        sessions->GetCount(&n);
        for (int k = 0; k < n; ++k) {
            Com<IAudioSessionControl> control;
            Com<IAudioSessionControl2> control2;
            DWORD pid = 0;
            if (FAILED(sessions->GetSession(k, &control.p))) continue;
            if (FAILED(control->QueryInterface(__uuidof(IAudioSessionControl2), control2.out()))) continue;
            if (SUCCEEDED(control2->GetProcessId(&pid)) && pid == g_pid) return true;
        }
    }
    return false;
}

// No module that opens an audio stream, and never the system's DirectDraw (it could switch the display mode).
void check_modules() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, g_pid);
    if (snap == INVALID_HANDLE_VALUE) return;
    MODULEENTRY32 m{};
    m.dwSize = sizeof(m);
    for (BOOL ok = Module32First(snap, &m); ok; ok = Module32Next(snap, &m)) {
        std::string path = m.szExePath;
        for (char& c : path) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        if (!g_modules.insert(path).second || path.find("\\windows\\") == std::string::npos) continue;
        for (const char* banned : {"\\audioses.dll", "\\wdmaud.drv", "\\midimap.dll", "\\msacm32.drv", "\\ddraw.dll"})
            if (path.find(banned) != std::string::npos) violation("module loaded: " + path);
    }
    CloseHandle(snap);
}

DEVMODEA display_mode() {
    DEVMODEA m{};
    m.dmSize = sizeof(m);
    EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &m);
    return m;
}

// Runs on the visible desktop, every 50 ms.
DWORD WINAPI guard(LPVOID) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    Com<IMMDeviceEnumerator> devices;
    CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), devices.out());
    if (!devices.p) violation("sound cannot be checked");
    const DEVMODEA before = display_mode();
    while (!g_done) {
        bool window = false;
        EnumWindows(find_window, reinterpret_cast<LPARAM>(&window));
        if (window) violation("window on the visible desktop");
        DWORD front = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &front);
        if (front == g_pid) violation("game in the foreground");
        const DEVMODEA now = display_mode();
        if (now.dmPelsWidth != before.dmPelsWidth || now.dmPelsHeight != before.dmPelsHeight)
            violation("display mode changed");
        check_modules();
        if (devices.p && g_window_checks % 5 == 0) {
            ++g_audio_checks;
            if (has_audio_session(devices.p)) violation("audio session of the game");
        }
        ++g_window_checks;
        Sleep(50);
    }
    return 0;
}

int fail(const char* what) {
    say("error: %s (%lu)", what, GetLastError());
    return 2;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        say("oracle_runner <game folder> <seconds>");
        return 2;
    }
    // One original at a time on this machine.
    HANDLE mutex = CreateMutexA(nullptr, TRUE, "Local\\re-roborumble-oracle");
    if (!mutex || GetLastError() == ERROR_ALREADY_EXISTS) return fail("another oracle run is active");
    const std::string dir = argv[1];
    const DWORD seconds = static_cast<DWORD>(std::atoi(argv[2]));
    if (GetFileAttributesA((dir + "\\DDRAW.dll").c_str()) == INVALID_FILE_ATTRIBUTES)
        return fail("stand-in DDRAW.dll missing in the game folder");

    HDESK desktop = CreateDesktopA(kDesktop, nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (!desktop) return fail("CreateDesktop");
    g_job = CreateJobObjectA(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_PROCESS_MEMORY | JOB_OBJECT_LIMIT_JOB_MEMORY |
                                              JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_ACTIVE_PROCESS |
                                              JOB_OBJECT_LIMIT_DIE_ON_UNHANDLED_EXCEPTION;
    limits.BasicLimitInformation.ActiveProcessLimit = 1;
    limits.ProcessMemoryLimit = limits.JobMemoryLimit = 1024u << 20;
    if (!SetInformationJobObject(g_job, JobObjectExtendedLimitInformation, &limits, sizeof(limits)))
        return fail("job limits");
    JOBOBJECT_BASIC_UI_RESTRICTIONS ui{};
    ui.UIRestrictionsClass = JOB_OBJECT_UILIMIT_DISPLAYSETTINGS | JOB_OBJECT_UILIMIT_DESKTOP |
                             JOB_OBJECT_UILIMIT_EXITWINDOWS | JOB_OBJECT_UILIMIT_SYSTEMPARAMETERS |
                             JOB_OBJECT_UILIMIT_READCLIPBOARD | JOB_OBJECT_UILIMIT_WRITECLIPBOARD;
    if (!SetInformationJobObject(g_job, JobObjectBasicUIRestrictions, &ui, sizeof(ui))) return fail("job UI limits");

    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    const std::string exe = dir + "\\rr_soft.exe";
    std::string command = "\"" + exe + "\"", on = std::string("WinSta0\\") + kDesktop;
    STARTUPINFOA start{};
    start.cb = sizeof(start);
    start.lpDesktop = &on[0];
    start.dwFlags = STARTF_USESHOWWINDOW | STARTF_FORCEOFFFEEDBACK;
    start.wShowWindow = SW_SHOWNOACTIVATE;
    PROCESS_INFORMATION process{};
    if (!CreateProcessA(exe.c_str(), &command[0], nullptr, nullptr, FALSE,
                        CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS, nullptr, dir.c_str(), &start, &process))
        return fail("CreateProcess");
    if (!AssignProcessToJobObject(g_job, process.hProcess)) {
        TerminateProcess(process.hProcess, 98);
        return fail("AssignProcessToJobObject");
    }
    g_pid = process.dwProcessId;
    HANDLE watcher = CreateThread(nullptr, 0, guard, nullptr, 0, nullptr);
    Sleep(100);
    ResumeThread(process.hThread);
    say("game started, pid %lu, limit %lu s", g_pid, seconds);

    const bool timed_out = WaitForSingleObject(process.hProcess, seconds * 1000) == WAIT_TIMEOUT;
    if (timed_out) TerminateJobObject(g_job, 97);
    WaitForSingleObject(process.hProcess, 5000);
    DWORD code = 0;
    GetExitCodeProcess(process.hProcess, &code);
    InterlockedExchange(&g_done, 1);
    WaitForSingleObject(watcher, 5000);
    QueryInformationJobObject(g_job, JobObjectExtendedLimitInformation, &limits, sizeof(limits), nullptr);
    say("game ended with %lu (0x%lx)%s, peak memory %u MB", code, code, timed_out ? " at the time limit" : "",
        static_cast<unsigned>(limits.PeakProcessMemoryUsed >> 20));
    say("guard: %ld window checks, %ld audio checks, %u modules, violation=%ld", g_window_checks, g_audio_checks,
        static_cast<unsigned>(g_modules.size()), g_violation);
    CloseHandle(g_job);
    CloseDesktop(desktop);
    if (g_violation) return 1;
    return timed_out ? 3 : static_cast<int>(code);
}

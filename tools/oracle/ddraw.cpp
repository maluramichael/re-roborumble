// Stand-in DDRAW.dll for an unattended run of the original rr_soft.exe (the oracle). Never part of the engine.
// The game draws 640x480x16 with its software renderer; here its surfaces are plain memory, so there is no
// DirectDraw device, no mode switch and no screen capture: pictures come from the surface the game presents.
// The scenario runs on the game's own thread, one step per presented frame. See docs/oracle.md.
#include <windows.h>
#include <initguid.h>
#include <mmsystem.h>
#include <ddraw.h>
#include <dsound.h>
#include <vfw.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <vector>

#include "gfx/png.h"

namespace {

constexpr int kWidth = 640, kHeight = 480;
constexpr int kHold = 8;  // frames a button or key stays down: the game polls once per frame

std::string g_out;  // folder for pictures and the log
FILE* g_log = nullptr;
DWORD g_frame = 0;
HWND g_window = nullptr;

void say(const char* format, ...) {
    if (!g_log) return;
    std::fprintf(g_log, "%6lu ", g_frame);
    va_list args;
    va_start(args, format);
    std::vfprintf(g_log, format, args);
    va_end(args);
    std::fputc('\n', g_log);
    std::fflush(g_log);
}

void polled();

// ---- time ----
// Virtual clock: the game sees the same time per frame however fast the machine is, so two runs match.
bool g_virtual_clock = true;
DWORD g_frame_ms = 16;  // real time per frame
DWORD g_rate = 60;      // frames per second of game time
DWORD g_extra_ms = 0, g_queries = 0;

DWORD game_time() {
    // A loop that waits for time to pass without presenting a frame must still end.
    if (++g_queries % 64 == 0) ++g_extra_ms;
    polled();
    return 100000 + g_frame * 1000 / g_rate + g_extra_ms;
}

DWORD WINAPI my_GetTickCount() {
    return g_virtual_clock ? game_time() : GetTickCount();
}
DWORD WINAPI my_timeGetTime() {
    return g_virtual_clock ? game_time() : timeGetTime();
}
void WINAPI my_Sleep(DWORD ms) {
    if (g_virtual_clock) g_extra_ms += ms;
    Sleep(g_virtual_clock && ms > 1 ? 1 : ms);
}
void WINAPI my_GetLocalTime(SYSTEMTIME* t) {
    *t = SYSTEMTIME{1998, 5, 1, 25, 12, 0, 0, 0};
}

// ---- input: never the real mouse or keyboard ----
POINT g_mouse = {kWidth / 2, kHeight / 2};
bool g_keys[256] = {};

BOOL WINAPI my_GetCursorPos(POINT* p) {
    *p = g_mouse;
    return TRUE;
}
BOOL WINAPI my_SetCursorPos(int x, int y) {
    g_mouse = {x, y};
    return TRUE;
}
SHORT WINAPI my_GetAsyncKeyState(int vk) {
    polled();
    return g_keys[vk & 255] ? SHRT_MIN : 0;
}
BOOL WINAPI my_PeekMessageA(MSG* message, HWND window, UINT first, UINT last, UINT how) {
    polled();
    return PeekMessageA(message, window, first, last, how);
}

// ---- scenario ----
struct Step {
    std::string cmd, name;
    int a = 0, b = 0;
};
std::deque<Step> g_steps;
DWORD g_wait_until = 0, g_idle_frames = 0;
std::vector<uint32_t> g_argb(kWidth* kHeight);

LPARAM mouse_lparam() {
    return MAKELPARAM(g_mouse.x, g_mouse.y);
}

void read_scenario(const char* path) {
    FILE* f = std::fopen(path, "r");
    if (!f) {
        say("no scenario");
        return;
    }
    char line[256];
    while (std::fgets(line, sizeof(line), f)) {
        char cmd[32] = {}, a[64] = {}, b[64] = {};
        if (std::sscanf(line, "%31s %63s %63s", cmd, a, b) < 1 || cmd[0] == '#') continue;
        const std::string c = cmd;
        const int x = std::atoi(a), y = std::atoi(b);
        if (c == "click" || c == "rclick") {
            const std::string side = c == "click" ? "l" : "r";
            g_steps.push_back({"move", "", x, y});
            g_steps.push_back({"wait", "", 2, 0});
            g_steps.push_back({side + "down", "", 0, 0});
            g_steps.push_back({"wait", "", kHold, 0});
            g_steps.push_back({side + "up", "", 0, 0});
        } else if (c == "key") {
            g_steps.push_back({"keydown", "", x, 0});
            g_steps.push_back({"wait", "", kHold, 0});
            g_steps.push_back({"keyup", "", x, 0});
        } else if (c == "keydown" || c == "keyup" || c == "ldown" || c == "lup") {
            g_steps.push_back({c, "", x, 0});
        } else if (c == "frames") {
            g_steps.push_back({"wait", "", x, 0});
        } else if (c == "shot") {
            g_steps.push_back({c, a, 0, 0});
        } else if (c == "copy") {
            g_steps.push_back({c, std::string(a) + " " + b, 0, 0});  // from and to, both addresses
        } else if (c == "peek" || c == "poke") {
            g_steps.push_back({c, a, y, 0});  // address in hex, number of 32 bit words or the word to write
        } else if (c == "move" || c == "trace" || c == "tris" || c == "quit") {
            g_steps.push_back({c, "", x, y});
        } else {
            say("unknown scenario command: %s", cmd);
            ExitProcess(4);
        }
    }
    std::fclose(f);
    say("scenario: %u steps", static_cast<unsigned>(g_steps.size()));
}

void write_shot(const std::string& name, const uint16_t* pixels) {
    for (int i = 0; i < kWidth * kHeight; ++i) {
        const uint32_t p = pixels[i];
        const uint32_t r = p >> 11, g = p >> 5 & 63, b = p & 31;
        g_argb[i] = 0xFF000000u | (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2);
    }
    const std::string path = g_out + "\\" + name + ".png";
    const std::wstring wide(path.begin(), path.end());  // the runner passes an ASCII folder
    const bool ok = rr::write_png(wide, rr::Image{kWidth, kHeight, g_argb});
    say("shot %s %s, game time %lu ms", name.c_str(), ok ? "written" : "FAILED", g_virtual_clock ? game_time() : 0);
}

void button(const char* what, bool down, UINT message, int vk, WPARAM flag) {
    g_keys[vk] = down;
    say("%s %s %ld,%ld", what, down ? "down" : "up", g_mouse.x, g_mouse.y);
    PostMessageA(g_window, message, down ? flag : 0, mouse_lparam());
}

// Where the robots of the running mission are, one line per robot and picture in which it changed. The addresses are
// those of rr_soft.exe 1.08 of GOG; the memory is only read.
bool g_trace = false;

template <typename T>
T peek(const char* at) {
    T value;
    std::memcpy(static_cast<void*>(&value), at, sizeof value);
    return value;
}

void trace_robots() {
    static std::map<const char*, std::string> last;
    for (const char* r = peek<const char*>(reinterpret_cast<const char*>(0x00c234d0)); r;
         r = peek<const char*>(r + 8)) {
        const char* legs = peek<const char*>(r + 0x20);
        if (!legs) continue;
        char line[160];
        std::snprintf(line, sizeof line, "player %d x %.3f y %.3f heading %d next %d sel %d frame %d z %.3f morph %d",
                      peek<int>(r + 0x414), peek<float>(r + 0x44c), peek<float>(r + 0x450), peek<uint8_t>(r + 0x46c),
                      peek<int>(legs + 0x6c), peek<uint8_t>(r + 0x39d), peek<int>(legs + 0x14), peek<float>(r + 0x454),
                      peek<signed char>(r + 0x3a5));
        std::snprintf(line + std::strlen(line), sizeof line - std::strlen(line), " hp %d", peek<int>(r + 0x478));
        if (last[r] == line) continue;
        last[r] = line;
        say("robot %p %s", r, line);
    }
}

// The rockets in flight, one line per rocket and picture, from the list of all objects of the game. Their ammunition
// (firepower and speed) is read through the pointer each rocket holds, or for the trailed ones from its own entry.
void trace_rockets() {
    for (const char* r = peek<const char*>(reinterpret_cast<const char*>(0x00a7d6e0)); r;
         r = peek<const char*>(r + 0x14)) {
        const uint32_t type = peek<uint32_t>(r);
        // The alien head: its rocket (with the yaw its mesh has on top of the heading) and the small ones it sheds.
        const bool alien = type == 0x0052f780, shed = type == 0x0052f720;
        const bool guided = type == 0x0052f660 || alien || shed, trailed = type == 0x0052f6c0 || type == 0x0052f6f0;
        if (!guided && !trailed) continue;
        if (alien || shed)
            say("alien %p %s age %d yaw %d x %.3f y %.3f z %.3f", r, alien ? "rocket" : "small", peek<int>(r + 0x40),
                peek<int>(r + 0x78), peek<float>(r + 0x18), peek<float>(r + 0x1c), peek<float>(r + 0x20));
        const char* ammo = guided ? peek<const char*>(r + 0x58) : reinterpret_cast<const char*>(0x00b9abc8);
        say("rocket %p %s x %.3f y %.3f z %.3f speed %.3f fp %d hs %.3f owner %p heading %d side %g split %d", r,
            guided ? "guided" : "trailed", peek<float>(r + 0x18), peek<float>(r + 0x1c), peek<float>(r + 0x20),
            peek<float>(r + 0x50), peek<int>(ammo), peek<float>(ammo + 4), peek<const char*>(r + 0x68),
            peek<int>(r + 0x28) & 255, static_cast<double>(peek<float>(r + 0x7c)), peek<int>(r + 0x84));
    }
}

// The triangles rr_soft.exe 1.08 of GOG hands to its rasteriser, for one picture: the entry of that function is turned
// to log_triangle, which calls on. Only the oracle does this, to the running original in memory.
using Triangle = void(__cdecl*)(const float*, const float*, const float*);
constexpr uintptr_t kTriangle = 0x004c1060;
constexpr size_t kStolen = 8;  // four pushes and a load from the stack, none of them relative
Triangle g_triangle = nullptr;
unsigned g_triangles_at = 0xFFFFFFFF;  // the picture whose triangles are logged

void __cdecl log_triangle(const float* a, const float* b, const float* c) {
    if (g_frame == g_triangles_at) {
        const auto word = [](uintptr_t at) { return peek<uint32_t>(reinterpret_cast<const char*>(at)); };
        say("tri texture %u flags %x  %.4f %.4f %.3f %.3f  %.4f %.4f %.3f %.3f  %.4f %.4f %.3f %.3f  z %.6f color %08x",
            word(0x00530630), word(0x00c42f68), a[0], a[1], a[9], a[10], b[0], b[1], b[9], b[10], c[0], c[1], c[9],
            c[10], a[8], word(0x00c42f5c));
    }
    g_triangle(a, b, c);
}

void jump(uint8_t* at, const void* to) {
    at[0] = 0xE9;
    const int32_t offset = static_cast<int32_t>(reinterpret_cast<uintptr_t>(to) - reinterpret_cast<uintptr_t>(at + 5));
    std::memcpy(at + 1, &offset, sizeof offset);
}

void log_triangles() {
    g_triangles_at = g_frame;
    if (g_triangle) return;
    auto* entry = reinterpret_cast<uint8_t*>(kTriangle);
    auto* copy = static_cast<uint8_t*>(VirtualAlloc(nullptr, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    DWORD old = 0;
    if (!copy || !VirtualProtect(entry, kStolen, PAGE_EXECUTE_READWRITE, &old)) {
        say("tris: cannot hook the game");
        return;
    }
    std::memcpy(copy, entry, kStolen);
    jump(copy + kStolen, entry + kStolen);
    g_triangle = reinterpret_cast<Triangle>(copy);
    jump(entry, reinterpret_cast<const void*>(&log_triangle));
    VirtualProtect(entry, kStolen, old, &old);
    FlushInstructionCache(GetCurrentProcess(), entry, kStolen);
}

// An address of the game: hex, "a*b" reads the pointer at a and adds b, so "ac3c00*30*70" is a field of the second
// object of a list. Null if a pointer on the way is null.
const char* resolve(const char* address) {
    char* rest = nullptr;
    const char* at = reinterpret_cast<const char*>(std::strtoul(address, &rest, 16));
    while (*rest == '*') {
        const char* pointer = peek<const char*>(at);
        if (!pointer) return nullptr;
        at = pointer + std::strtoul(rest + 1, &rest, 16);
    }
    return at;
}

// Words of the memory of the game as they are now, in hex and as float.
void peek_words(const char* address, int count) {
    const char* at = resolve(address);
    if (!at) return say("peek %s: null pointer", address);
    for (int i = 0; i < count; ++i, at += 4)
        say("peek %p %08x %.9g", at, peek<uint32_t>(at), static_cast<double>(peek<float>(at)));
}

// Writes one word, to give a probe what no mission offers.
void poke_word(const char* address, int value) {
    char* at = const_cast<char*>(resolve(address));
    if (!at) return say("poke %s: null pointer", address);
    std::memcpy(at, &value, sizeof value);
    say("poke %p %d", at, value);
}

// Copies one word of the memory of the game, "from to".
void copy_word(const std::string& addresses) {
    const size_t space = addresses.find(' ');
    const char* from = resolve(addresses.substr(0, space).c_str());
    const char* to = resolve(addresses.substr(space + 1).c_str());
    if (!from || !to) return say("copy %s: null pointer", addresses.c_str());
    poke_word(addresses.substr(space + 1).c_str(), peek<int>(from));
}

void run_steps(const uint16_t* front) {
    while (g_frame >= g_wait_until && !g_steps.empty()) {
        const Step s = g_steps.front();
        g_steps.pop_front();
        if (s.cmd == "wait") {
            g_wait_until = g_frame + s.a;
        } else if (s.cmd == "shot") {
            write_shot(s.name, front);
        } else if (s.cmd == "tris") {
            log_triangles();
        } else if (s.cmd == "peek") {
            peek_words(s.name.c_str(), s.a);
        } else if (s.cmd == "poke") {
            poke_word(s.name.c_str(), s.a);
        } else if (s.cmd == "copy") {
            copy_word(s.name);
        } else if (s.cmd == "trace") {
            g_trace = true;
        } else if (s.cmd == "move") {
            g_mouse = {s.a, s.b};
            PostMessageA(g_window, WM_MOUSEMOVE, g_keys[VK_LBUTTON] ? MK_LBUTTON : 0, mouse_lparam());
        } else if (s.cmd == "ldown" || s.cmd == "lup") {
            button("left", s.cmd == "ldown", s.cmd == "ldown" ? WM_LBUTTONDOWN : WM_LBUTTONUP, VK_LBUTTON, MK_LBUTTON);
        } else if (s.cmd == "rdown" || s.cmd == "rup") {
            button("right", s.cmd == "rdown", s.cmd == "rdown" ? WM_RBUTTONDOWN : WM_RBUTTONUP, VK_RBUTTON, MK_RBUTTON);
        } else if (s.cmd == "keydown" || s.cmd == "keyup") {
            const bool down = s.cmd == "keydown";
            const LPARAM scan = static_cast<LPARAM>(MapVirtualKeyA(s.a, MAPVK_VK_TO_VSC)) << 16;
            g_keys[s.a & 255] = down;
            say("key %d %s", s.a, down ? "down" : "up");
            PostMessageA(g_window, down ? WM_KEYDOWN : WM_KEYUP, s.a, down ? scan | 1 : scan | 0xC0000001);
        } else {  // quit
            say("quit (%lu frames without a picture)", g_idle_frames);
            ExitProcess(0);
        }
    }
}

const uint16_t* g_front = nullptr;  // the last presented picture
DWORD g_polls = 0, g_thread = 0;

// The game also waits in loops that present nothing (for a button to come up). Counted by polls, not by
// time, so two runs take the same number of steps; such a loop counts as frames, or it would never end.
void polled() {
    if (!g_front || GetCurrentThreadId() != g_thread || ++g_polls < 20000) return;
    g_polls = 0;
    ++g_idle_frames;
    ++g_frame;
    run_steps(g_front);
}

// Every picture that reaches the screen of the original ends here.
void present(const uint16_t* front) {
    g_front = front;
    g_polls = 0;
    static DWORD last = 0;
    const DWORD since = GetTickCount() - last;
    if (since < g_frame_ms) Sleep(g_frame_ms - since);
    last = GetTickCount();
    ++g_frame;
    if (g_frame % 600 == 0) say("frame (game time %lu ms)", game_time());
    if (g_trace) trace_robots(), trace_rockets();
    run_steps(front);
}

// ---- DirectDraw on plain memory ----
void describe(DDSURFACEDESC* d, int width, int height, int pitch, DWORD caps) {
    const DWORD size = d->dwSize;
    std::memset(d, 0, size);
    d->dwSize = size;
    d->dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT;
    d->dwWidth = width;
    d->dwHeight = height;
    d->lPitch = pitch;
    d->ddsCaps.dwCaps = caps;
    d->ddpfPixelFormat.dwSize = sizeof(DDPIXELFORMAT);
    d->ddpfPixelFormat.dwFlags = DDPF_RGB;
    d->ddpfPixelFormat.dwRGBBitCount = 16;
    d->ddpfPixelFormat.dwRBitMask = 0xF800;
    d->ddpfPixelFormat.dwGBitMask = 0x07E0;
    d->ddpfPixelFormat.dwBBitMask = 0x001F;
}

HRESULT missing(const char* what) {
    say("not implemented: %s", what);
    return DDERR_UNSUPPORTED;
}

class Surface final : public IDirectDrawSurface {
public:
    Surface(int width, int height, DWORD caps)
        : width_(width), height_(height), caps_(caps), pixels_(static_cast<size_t>(width) * height) {}
    ~Surface() {
        if (back_) back_->Release();
    }
    Surface(const Surface&) = delete;
    Surface& operator=(const Surface&) = delete;

    void attach_back() { back_ = new Surface(width_, height_, DDSCAPS_BACKBUFFER | DDSCAPS_FLIP); }

    HRESULT WINAPI QueryInterface(REFIID iid, void** out) override {
        if (iid != IID_IUnknown && iid != IID_IDirectDrawSurface) {
            say("surface: unknown interface %08lx", iid.Data1);
            *out = nullptr;
            return E_NOINTERFACE;
        }
        *out = this;
        AddRef();
        return S_OK;
    }
    ULONG WINAPI AddRef() override { return ++refs_; }
    ULONG WINAPI Release() override {
        const ULONG left = --refs_;
        if (!left) delete this;
        return left;
    }
    HRESULT WINAPI Blt(RECT* to, IDirectDrawSurface* from, RECT* part, DWORD flags, DDBLTFX* fx) override {
        const RECT d = to ? *to : RECT{0, 0, width_, height_};
        Surface* src = static_cast<Surface*>(from);
        if (flags & DDBLT_COLORFILL) {
            for (int y = d.top; y < d.bottom; ++y)
                for (int x = d.left; x < d.right; ++x) put(x, y, static_cast<uint16_t>(fx->dwFillColor));
        } else if (src) {
            const RECT s = part ? *part : RECT{0, 0, src->width_, src->height_};
            const int dw = d.right - d.left, dh = d.bottom - d.top;
            const bool keyed = (flags & DDBLT_KEYSRC) && src->has_key_;
            for (int y = 0; y < dh; ++y)
                for (int x = 0; x < dw; ++x) {
                    const uint16_t p =
                        src->get(s.left + x * (s.right - s.left) / dw, s.top + y * (s.bottom - s.top) / dh);
                    if (!keyed || p != src->key_) put(d.left + x, d.top + y, p);
                }
        } else {
            say("Blt without source, flags %08lx", flags);
        }
        shown();
        return DD_OK;
    }
    HRESULT WINAPI BltFast(DWORD x, DWORD y, IDirectDrawSurface* from, RECT* part, DWORD flags) override {
        Surface* src = static_cast<Surface*>(from);
        const RECT s = part ? *part : RECT{0, 0, src->width_, src->height_};
        const bool keyed = (flags & DDBLTFAST_SRCCOLORKEY) && src->has_key_;
        for (int sy = s.top; sy < s.bottom; ++sy)
            for (int sx = s.left; sx < s.right; ++sx) {
                const uint16_t p = src->get(sx, sy);
                if (!keyed || p != src->key_)
                    put(static_cast<int>(x) + sx - s.left, static_cast<int>(y) + sy - s.top, p);
            }
        shown();
        return DD_OK;
    }
    HRESULT WINAPI Flip(IDirectDrawSurface*, DWORD) override {
        if (!back_) return DDERR_NOTFLIPPABLE;
        pixels_.swap(back_->pixels_);
        present(pixels_.data());
        return DD_OK;
    }
    HRESULT WINAPI GetAttachedSurface(DDSCAPS*, IDirectDrawSurface** out) override {
        if (!back_) return DDERR_NOTFOUND;
        back_->AddRef();
        *out = back_;
        return DD_OK;
    }
    HRESULT WINAPI Lock(RECT* part, DDSURFACEDESC* desc, DWORD, HANDLE) override {
        describe(desc, width_, height_, width_ * 2, caps_);
        desc->dwFlags |= DDSD_LPSURFACE;
        desc->lpSurface = pixels_.data() + (part ? part->top * width_ + part->left : 0);
        return DD_OK;
    }
    HRESULT WINAPI Unlock(LPVOID) override {
        shown();
        return DD_OK;
    }
    HRESULT WINAPI GetSurfaceDesc(DDSURFACEDESC* desc) override {
        describe(desc, width_, height_, width_ * 2, caps_);
        return DD_OK;
    }
    HRESULT WINAPI GetPixelFormat(DDPIXELFORMAT* format) override {
        DDSURFACEDESC d{};
        d.dwSize = sizeof(d);
        describe(&d, width_, height_, width_ * 2, caps_);
        *format = d.ddpfPixelFormat;
        return DD_OK;
    }
    HRESULT WINAPI GetCaps(DDSCAPS* caps) override {
        caps->dwCaps = caps_;
        return DD_OK;
    }
    HRESULT WINAPI SetColorKey(DWORD flags, DDCOLORKEY* key) override {
        if (!(flags & DDCKEY_SRCBLT)) return missing("SetColorKey other than source");
        has_key_ = key != nullptr;
        if (key) key_ = static_cast<uint16_t>(key->dwColorSpaceLowValue);
        return DD_OK;
    }
    HRESULT WINAPI GetBltStatus(DWORD) override { return DD_OK; }
    HRESULT WINAPI GetFlipStatus(DWORD) override { return DD_OK; }
    HRESULT WINAPI IsLost() override { return DD_OK; }
    HRESULT WINAPI Restore() override { return DD_OK; }
    HRESULT WINAPI SetClipper(IDirectDrawClipper*) override { return DD_OK; }
    HRESULT WINAPI SetPalette(IDirectDrawPalette*) override { return DD_OK; }
    HRESULT WINAPI AddAttachedSurface(IDirectDrawSurface*) override { return missing("AddAttachedSurface"); }
    HRESULT WINAPI AddOverlayDirtyRect(RECT*) override { return missing("AddOverlayDirtyRect"); }
    HRESULT WINAPI BltBatch(DDBLTBATCH*, DWORD, DWORD) override { return missing("BltBatch"); }
    HRESULT WINAPI DeleteAttachedSurface(DWORD, IDirectDrawSurface*) override { return missing("DeleteAttached"); }
    HRESULT WINAPI EnumAttachedSurfaces(LPVOID, LPDDENUMSURFACESCALLBACK) override { return missing("EnumAttached"); }
    HRESULT WINAPI EnumOverlayZOrders(DWORD, LPVOID, LPDDENUMSURFACESCALLBACK) override { return missing("EnumZ"); }
    HRESULT WINAPI GetClipper(IDirectDrawClipper**) override { return missing("GetClipper"); }
    HRESULT WINAPI GetColorKey(DWORD, DDCOLORKEY*) override { return missing("GetColorKey"); }
    HRESULT WINAPI GetDC(HDC*) override { return missing("GetDC"); }
    HRESULT WINAPI GetOverlayPosition(LPLONG, LPLONG) override { return missing("GetOverlayPosition"); }
    HRESULT WINAPI GetPalette(IDirectDrawPalette**) override { return missing("GetPalette"); }
    HRESULT WINAPI Initialize(IDirectDraw*, DDSURFACEDESC*) override { return missing("Initialize"); }
    HRESULT WINAPI ReleaseDC(HDC) override { return missing("ReleaseDC"); }
    HRESULT WINAPI SetOverlayPosition(LONG, LONG) override { return missing("SetOverlayPosition"); }
    HRESULT WINAPI UpdateOverlay(RECT*, IDirectDrawSurface*, RECT*, DWORD, DDOVERLAYFX*) override {
        return missing("UpdateOverlay");
    }
    HRESULT WINAPI UpdateOverlayDisplay(DWORD) override { return missing("UpdateOverlayDisplay"); }
    HRESULT WINAPI UpdateOverlayZOrder(DWORD, IDirectDrawSurface*) override { return missing("UpdateZOrder"); }

private:
    uint16_t get(int x, int y) const {
        return x >= 0 && y >= 0 && x < width_ && y < height_ ? pixels_[static_cast<size_t>(y) * width_ + x] : 0;
    }
    void put(int x, int y, uint16_t p) {
        if (x >= 0 && y >= 0 && x < width_ && y < height_) pixels_[static_cast<size_t>(y) * width_ + x] = p;
    }
    // Drawing straight into the primary surface is a picture on the screen too.
    void shown() {
        if (caps_ & DDSCAPS_PRIMARYSURFACE) present(pixels_.data());
    }

    int width_, height_;
    DWORD caps_;
    std::vector<uint16_t> pixels_;
    Surface* back_ = nullptr;
    uint16_t key_ = 0;
    bool has_key_ = false;
    ULONG refs_ = 1;
};

HRESULT create_surface(DDSURFACEDESC* d, IDirectDrawSurface** out) {
    const DWORD caps = d->ddsCaps.dwCaps;
    const bool primary = (caps & DDSCAPS_PRIMARYSURFACE) != 0;
    Surface* s = new Surface(primary ? kWidth : static_cast<int>(d->dwWidth),
                             primary ? kHeight : static_cast<int>(d->dwHeight), caps);
    if (primary && (d->dwFlags & DDSD_BACKBUFFERCOUNT)) s->attach_back();
    say("surface %lux%lu caps %08lx", primary ? kWidth : d->dwWidth, primary ? kHeight : d->dwHeight, caps);
    *out = s;
    return DD_OK;
}

// IDirectDraw and IDirectDraw2 differ in SetDisplayMode and one more method; the game asks for the second.
class Draw2 final : public IDirectDraw2 {
public:
    HRESULT WINAPI QueryInterface(REFIID iid, void** out) override {
        if (iid != IID_IUnknown && iid != IID_IDirectDraw2) return E_NOINTERFACE;
        *out = this;
        return S_OK;
    }
    ULONG WINAPI AddRef() override { return 2; }  // one static object
    ULONG WINAPI Release() override { return 1; }
    HRESULT WINAPI CreateSurface(DDSURFACEDESC* d, IDirectDrawSurface** out, IUnknown*) override {
        return create_surface(d, out);
    }
    HRESULT WINAPI SetCooperativeLevel(HWND window, DWORD flags) override {
        say("cooperative level %08lx", flags);
        g_window = window;
        return DD_OK;
    }
    HRESULT WINAPI SetDisplayMode(DWORD w, DWORD h, DWORD bpp, DWORD, DWORD) override {
        say("display mode %lux%lux%lu (ignored)", w, h, bpp);
        return DD_OK;
    }
    HRESULT WINAPI GetDisplayMode(DDSURFACEDESC* d) override {
        describe(d, kWidth, kHeight, kWidth * 2, 0);
        return DD_OK;
    }
    HRESULT WINAPI RestoreDisplayMode() override { return DD_OK; }
    HRESULT WINAPI FlipToGDISurface() override { return DD_OK; }
    HRESULT WINAPI WaitForVerticalBlank(DWORD, HANDLE) override { return DD_OK; }
    HRESULT WINAPI GetVerticalBlankStatus(LPBOOL blank) override {
        *blank = TRUE;
        return DD_OK;
    }
    HRESULT WINAPI Compact() override { return DD_OK; }
    HRESULT WINAPI CreateClipper(DWORD, IDirectDrawClipper**, IUnknown*) override { return missing("Clipper"); }
    HRESULT WINAPI CreatePalette(DWORD, PALETTEENTRY*, IDirectDrawPalette**, IUnknown*) override {
        return missing("CreatePalette");
    }
    HRESULT WINAPI DuplicateSurface(IDirectDrawSurface*, IDirectDrawSurface**) override { return missing("Dup"); }
    HRESULT WINAPI EnumDisplayModes(DWORD, DDSURFACEDESC*, LPVOID, LPDDENUMMODESCALLBACK) override {
        return missing("EnumDisplayModes");
    }
    HRESULT WINAPI EnumSurfaces(DWORD, DDSURFACEDESC*, LPVOID, LPDDENUMSURFACESCALLBACK) override {
        return missing("EnumSurfaces");
    }
    HRESULT WINAPI GetCaps(DDCAPS*, DDCAPS*) override { return missing("GetCaps"); }
    HRESULT WINAPI GetFourCCCodes(LPDWORD, LPDWORD) override { return missing("GetFourCCCodes"); }
    HRESULT WINAPI GetGDISurface(IDirectDrawSurface**) override { return missing("GetGDISurface"); }
    HRESULT WINAPI GetMonitorFrequency(LPDWORD hz) override {
        *hz = 60;
        return DD_OK;
    }
    HRESULT WINAPI GetScanLine(LPDWORD line) override {
        *line = 0;
        return DD_OK;
    }
    HRESULT WINAPI Initialize(GUID*) override { return DD_OK; }
    HRESULT WINAPI GetAvailableVidMem(DDSCAPS*, LPDWORD total, LPDWORD free) override {
        if (total) *total = 16 << 20;
        if (free) *free = 16 << 20;
        return DD_OK;
    }
};
Draw2 g_draw2;

class Draw final : public IDirectDraw {
public:
    HRESULT WINAPI QueryInterface(REFIID iid, void** out) override {
        if (iid == IID_IDirectDraw2) {
            *out = &g_draw2;
            return S_OK;
        }
        if (iid != IID_IUnknown && iid != IID_IDirectDraw) return E_NOINTERFACE;
        *out = this;
        return S_OK;
    }
    ULONG WINAPI AddRef() override { return 2; }
    ULONG WINAPI Release() override { return 1; }
    HRESULT WINAPI CreateSurface(DDSURFACEDESC* d, IDirectDrawSurface** out, IUnknown*) override {
        return create_surface(d, out);
    }
    HRESULT WINAPI SetCooperativeLevel(HWND w, DWORD flags) override { return g_draw2.SetCooperativeLevel(w, flags); }
    HRESULT WINAPI SetDisplayMode(DWORD w, DWORD h, DWORD bpp) override {
        return g_draw2.SetDisplayMode(w, h, bpp, 0, 0);
    }
    HRESULT WINAPI GetDisplayMode(DDSURFACEDESC* d) override { return g_draw2.GetDisplayMode(d); }
    HRESULT WINAPI RestoreDisplayMode() override { return DD_OK; }
    HRESULT WINAPI FlipToGDISurface() override { return DD_OK; }
    HRESULT WINAPI WaitForVerticalBlank(DWORD, HANDLE) override { return DD_OK; }
    HRESULT WINAPI GetVerticalBlankStatus(LPBOOL blank) override { return g_draw2.GetVerticalBlankStatus(blank); }
    HRESULT WINAPI Compact() override { return DD_OK; }
    HRESULT WINAPI CreateClipper(DWORD, IDirectDrawClipper**, IUnknown*) override { return missing("Clipper"); }
    HRESULT WINAPI CreatePalette(DWORD, PALETTEENTRY*, IDirectDrawPalette**, IUnknown*) override {
        return missing("CreatePalette");
    }
    HRESULT WINAPI DuplicateSurface(IDirectDrawSurface*, IDirectDrawSurface**) override { return missing("Dup"); }
    HRESULT WINAPI EnumDisplayModes(DWORD, DDSURFACEDESC*, LPVOID, LPDDENUMMODESCALLBACK) override {
        return missing("EnumDisplayModes");
    }
    HRESULT WINAPI EnumSurfaces(DWORD, DDSURFACEDESC*, LPVOID, LPDDENUMSURFACESCALLBACK) override {
        return missing("EnumSurfaces");
    }
    HRESULT WINAPI GetCaps(DDCAPS*, DDCAPS*) override { return missing("GetCaps"); }
    HRESULT WINAPI GetFourCCCodes(LPDWORD, LPDWORD) override { return missing("GetFourCCCodes"); }
    HRESULT WINAPI GetGDISurface(IDirectDrawSurface**) override { return missing("GetGDISurface"); }
    HRESULT WINAPI GetMonitorFrequency(LPDWORD hz) override { return g_draw2.GetMonitorFrequency(hz); }
    HRESULT WINAPI GetScanLine(LPDWORD line) override { return g_draw2.GetScanLine(line); }
    HRESULT WINAPI Initialize(GUID*) override { return DD_OK; }
};
Draw g_draw;

// ---- nothing may be heard, shown or changed ----
HRESULT WINAPI no_DirectSoundCreate(const GUID*, IDirectSound**, IUnknown*) {
    say("DirectSoundCreate refused");
    return DSERR_NODRIVER;
}
MCIERROR WINAPI no_mciSendCommandA(MCIDEVICEID, UINT message, DWORD_PTR, DWORD_PTR) {
    say("mciSendCommand %04x refused", message);
    return MCIERR_DEVICE_NOT_INSTALLED;
}
UINT WINAPI no_devices() {
    return 0;
}
MMRESULT WINAPI no_mixerOpen(LPHMIXER, UINT, DWORD_PTR, DWORD_PTR, DWORD) {
    return MMSYSERR_NODRIVER;
}
MMRESULT WINAPI no_auxSetVolume(UINT, DWORD) {
    return MMSYSERR_NODRIVER;
}
MMRESULT WINAPI no_mixerSetControlDetails(HMIXEROBJ, LPMIXERCONTROLDETAILS, DWORD) {
    return MMSYSERR_NODRIVER;
}
// Videos need the Indeo 5 codec and play in their own time: every one of them "fails to open".
HRESULT WINAPI no_AVIFileOpenA(PAVIFILE*, LPCSTR name, UINT, LPCLSID) {
    say("video skipped: %s", name);
    return AVIERR_FILEOPEN;
}
HIC WINAPI no_ICLocate(DWORD, DWORD, LPBITMAPINFOHEADER, LPBITMAPINFOHEADER, WORD) {
    return nullptr;
}
UINT WINAPI no_WinExec(LPCSTR command, UINT) {
    say("WinExec refused: %s", command);
    return 33;
}
int WINAPI no_MessageBoxA(HWND, LPCSTR text, LPCSTR title, UINT type) {
    say("MessageBox [%s] %s", title ? title : "", text ? text : "");
    return (type & 0xF) == MB_YESNO ? IDNO : IDOK;
}
INT_PTR WINAPI no_DialogBoxParamA(HINSTANCE, LPCSTR, HWND, DLGPROC, LPARAM) {
    say("dialog refused");
    return -1;
}
BOOL WINAPI no_SetForegroundWindow(HWND) {
    return TRUE;
}
HWND WINAPI no_SetCapture(HWND) {
    return nullptr;
}
HWND WINAPI my_CreateWindowExA(DWORD ex, LPCSTR cls, LPCSTR title, DWORD style, int, int, int, int, HWND parent,
                               HMENU menu, HINSTANCE instance, LPVOID param) {
    say("window %s \"%s\"", HIWORD(cls) ? cls : "(atom)", title ? title : "");
    HWND h =
        CreateWindowExA(ex & ~WS_EX_TOPMOST, cls, title, style, 0, 0, kWidth, kHeight, parent, menu, instance, param);
    if (!g_window) g_window = h;
    return h;
}

// Redirects an import of the exe. Matched by address, so imports by ordinal work too.
void redirect(const char* module, const char* name, void* replacement) {
    BYTE* base = reinterpret_cast<BYTE*>(GetModuleHandleA(nullptr));
    const auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    const void* target = reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA(module), name));
    int found = 0;
    for (auto* d = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); d->Name; ++d) {
        for (auto* t = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->FirstThunk); t->u1.Function; ++t) {
            if (reinterpret_cast<void*>(t->u1.Function) != target) continue;
            DWORD old = 0;
            VirtualProtect(t, sizeof(*t), PAGE_READWRITE, &old);
            t->u1.Function = reinterpret_cast<uintptr_t>(replacement);
            VirtualProtect(t, sizeof(*t), old, &old);
            ++found;
        }
    }
    if (!found) {
        // An import that could not be redirected could make a noise or a window: do not run at all.
        say("import not found: %s!%s", module, name);
        ExitProcess(5);
    }
}

#define REDIRECT(module, name, replacement) redirect(module, #name, reinterpret_cast<void*>(replacement))

void install() {
    REDIRECT("kernel32.dll", GetTickCount, my_GetTickCount);
    REDIRECT("kernel32.dll", Sleep, my_Sleep);
    REDIRECT("kernel32.dll", GetLocalTime, my_GetLocalTime);
    REDIRECT("kernel32.dll", WinExec, no_WinExec);
    REDIRECT("user32.dll", GetCursorPos, my_GetCursorPos);
    REDIRECT("user32.dll", SetCursorPos, my_SetCursorPos);
    REDIRECT("user32.dll", GetAsyncKeyState, my_GetAsyncKeyState);
    REDIRECT("user32.dll", PeekMessageA, my_PeekMessageA);
    REDIRECT("user32.dll", CreateWindowExA, my_CreateWindowExA);
    REDIRECT("user32.dll", SetForegroundWindow, no_SetForegroundWindow);
    REDIRECT("user32.dll", SetCapture, no_SetCapture);
    REDIRECT("user32.dll", MessageBoxA, no_MessageBoxA);
    REDIRECT("user32.dll", DialogBoxParamA, no_DialogBoxParamA);
    REDIRECT("winmm.dll", timeGetTime, my_timeGetTime);
    REDIRECT("winmm.dll", mciSendCommandA, no_mciSendCommandA);
    REDIRECT("winmm.dll", mixerGetNumDevs, no_devices);
    REDIRECT("winmm.dll", auxGetNumDevs, no_devices);
    REDIRECT("winmm.dll", mixerOpen, no_mixerOpen);
    REDIRECT("winmm.dll", auxSetVolume, no_auxSetVolume);
    REDIRECT("winmm.dll", mixerSetControlDetails, no_mixerSetControlDetails);
    REDIRECT("avifil32.dll", AVIFileOpenA, no_AVIFileOpenA);
    REDIRECT("msvfw32.dll", ICLocate, no_ICLocate);
    REDIRECT("dsound.dll", DirectSoundCreate, no_DirectSoundCreate);
}

const char* env(const char* name) {
    const char* v = std::getenv(name);
    return v ? v : "";
}

}  // namespace

extern "C" HRESULT WINAPI DirectDrawCreate(GUID*, IDirectDraw** out, IUnknown*) {
    say("DirectDrawCreate");
    *out = &g_draw;
    return DD_OK;
}

// Runs before the entry point of the game. Without the runner's variables the library refuses to load.
BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    g_out = env("ORACLE_OUT");
    if (g_out.empty()) return FALSE;
    g_log = std::fopen((g_out + "\\game.log").c_str(), "w");
    g_thread = GetCurrentThreadId();
    g_virtual_clock = std::strcmp(env("ORACLE_CLOCK"), "real") != 0;
    const int fps = std::atoi(env("ORACLE_FPS"));
    g_frame_ms = 1000 / (fps > 0 ? fps : 60);
    const int rate = std::atoi(env("ORACLE_RATE"));
    g_rate = rate > 0 ? rate : 60;
    say("clock %s, %lu frames per second of game time, one frame per %lu ms", g_virtual_clock ? "virtual" : "real",
        g_rate, g_frame_ms);
    install();
    read_scenario(env("ORACLE_SCENARIO"));
    return TRUE;
}

// Direct3D 9 with pretransformed corners and one small pixel shader, loaded at run time so the program also starts
// without DirectX 9.
#include <windows.h>

#include <d3d9.h>

#include <cstring>
#include <utility>
#include <vector>

#include "gfx/light_ps.h"
#include "gfx/renderer.h"

namespace rr {
namespace {

template <class T>
class ComPtr {  // the XP SDK has no wrl/client.h
public:
    ComPtr() = default;
    ComPtr(ComPtr&& other) noexcept : p_(other.p_) { other.p_ = nullptr; }
    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;
    ~ComPtr() {
        if (p_) p_->Release();
    }
    T* get() const { return p_; }
    T* operator->() const { return p_; }
    T** put() { return &p_; }

private:
    T* p_ = nullptr;
};

struct D3dVertex {
    float x, y, z, rhw, u, v;
    float r, g, b;  // the light, 1 leaves the texel as it is
};
constexpr DWORD kFormat = D3DFVF_XYZRHW | D3DFVF_TEX2 | D3DFVF_TEXCOORDSIZE2(0) | D3DFVF_TEXCOORDSIZE3(1);

struct Library {
    HMODULE module = LoadLibraryW(L"d3d9.dll");
    Library() = default;
    Library(const Library&) = delete;
    Library& operator=(const Library&) = delete;
    ~Library() {
        if (module) FreeLibrary(module);
    }
};

class D3d9Renderer final : public Renderer {
public:
    explicit D3d9Renderer(HWND window) : window_(window) {}

    bool create() {
        if (!library_.module) return false;
        using Create = IDirect3D9*(WINAPI*)(UINT);
        const auto create_d3d = reinterpret_cast<Create>(GetProcAddress(library_.module, "Direct3DCreate9"));
        if (!create_d3d) return false;
        *d3d_.put() = create_d3d(D3D_SDK_VERSION);
        if (!d3d_.get()) return false;
        RECT client = {};
        GetClientRect(window_, &client);
        params_.Windowed = TRUE;
        params_.SwapEffect = D3DSWAPEFFECT_DISCARD;
        // Fixed, so a frame reads back as 32 bit. A desktop that cannot convert it falls back to GDI.
        params_.BackBufferFormat = D3DFMT_X8R8G8B8;
        params_.BackBufferWidth = client.right > 0 ? client.right : 1;
        params_.BackBufferHeight = client.bottom > 0 ? client.bottom : 1;
        params_.hDeviceWindow = window_;
        params_.EnableAutoDepthStencil = TRUE;
        params_.AutoDepthStencilFormat = D3DFMT_D24X8;
        // The menu is one 640x480 texture drawn with wrapping coordinates: old cards that only take powers of two
        // fall back to GDI.
        D3DCAPS9 caps = {};
        if (FAILED(d3d_->GetDeviceCaps(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, &caps)) ||
            (caps.TextureCaps & D3DPTEXTURECAPS_POW2) || caps.PixelShaderVersion < D3DPS_VERSION(2, 0))
            return false;
        // FPU_PRESERVE: otherwise Direct3D drops all double arithmetic of the game to single precision.
        return SUCCEEDED(d3d_->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window_,
                                            D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE, &params_,
                                            device_.put())) &&
               // A shader survives Reset.
               SUCCEEDED(device_->CreatePixelShader(reinterpret_cast<const DWORD*>(kLightShader), shader_.put()));
    }

    const char* name() const override { return "d3d9"; }

    int add_texture(const Image& image) override {
        ComPtr<IDirect3DTexture9> texture;
        // Managed pool: survives Reset.
        // A failed one stays null and is skipped by update_texture.
        device_->CreateTexture(image.width, image.height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, texture.put(),
                               nullptr);
        textures_.push_back(std::move(texture));
        nudges_.push_back({kTexelNudge / image.width, kTexelNudge / image.height});
        const int id = static_cast<int>(textures_.size()) - 1;
        update_texture(id, image);
        return id;
    }

    void update_texture(int texture, const Image& image) override {
        IDirect3DTexture9* target = textures_[texture].get();
        D3DLOCKED_RECT lock;
        if (!target || FAILED(target->LockRect(0, &lock, nullptr, 0))) return;
        for (int y = 0; y < image.height; ++y)
            std::memcpy(static_cast<char*>(lock.pBits) + y * lock.Pitch,
                        image.pixels.data() + static_cast<size_t>(y) * image.width, image.width * size_t{4});
        target->UnlockRect(0);
    }

    bool begin_frame(int width, int height, uint32_t clear) override {
        if (width <= 0 || height <= 0) return false;
        const HRESULT state = device_->TestCooperativeLevel();
        if (state == D3DERR_DEVICELOST) return false;
        if (state == D3DERR_DEVICENOTRESET || static_cast<UINT>(width) != params_.BackBufferWidth ||
            static_cast<UINT>(height) != params_.BackBufferHeight) {
            params_.BackBufferWidth = width;
            params_.BackBufferHeight = height;
            if (FAILED(device_->Reset(&params_))) return false;
        }
        device_->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, clear, 0.0f, 0);
        if (FAILED(device_->BeginScene())) return false;
        // Set every frame: Reset drops the states.
        device_->SetRenderState(D3DRS_LIGHTING, FALSE);
        device_->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        device_->SetRenderState(D3DRS_ZENABLE, TRUE);
        device_->SetRenderState(D3DRS_ZFUNC, D3DCMP_GREATEREQUAL);
        device_->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
        device_->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
        set_adding(false);
        device_->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
        device_->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
        device_->SetPixelShader(shader_.get());
        device_->SetFVF(kFormat);
        return true;
    }

    void clear_depth() override { device_->Clear(0, nullptr, D3DCLEAR_ZBUFFER, 0, 0.0f, 0); }

    void set_adding(bool on) override {
        device_->SetRenderState(D3DRS_ALPHABLENDENABLE, on ? TRUE : FALSE);
        device_->SetRenderState(D3DRS_ZWRITEENABLE, on ? FALSE : TRUE);
    }

    void draw(int texture, const Vertex* vertices, int count) override {
        if (count < 3) return;
        batch_.clear();
        const std::pair<float, float> nudge = nudges_[texture];
        // Direct3D 9 puts pixel centres on whole coordinates, the interface on halves.
        for (int i = 0; i < count; ++i) {
            const Vertex& v = vertices[i];
            const float rhw = v.depth > 0 ? 1.0f / v.depth : 1.0f;
            const auto channel = [&](int shift) { return static_cast<float>(v.light >> shift & 255) / 255; };
            batch_.push_back({snap(v.x) - 0.5f, snap(v.y) - 0.5f, depth_value(v.depth), rhw, v.u + nudge.first,
                              v.v + nudge.second, channel(16), channel(8), channel(0)});
        }
        device_->SetTexture(0, textures_[texture].get());
        device_->DrawPrimitiveUP(D3DPT_TRIANGLELIST, count / 3, batch_.data(), sizeof(D3dVertex));
    }

    bool end_frame(Image* readback) override {
        device_->EndScene();
        if (readback && !read(*readback)) return false;
        return SUCCEEDED(device_->Present(nullptr, nullptr, nullptr, nullptr));
    }

private:
    bool read(Image& out) {
        ComPtr<IDirect3DSurface9> back, copy;
        D3DLOCKED_RECT lock;
        const int width = static_cast<int>(params_.BackBufferWidth);
        const int height = static_cast<int>(params_.BackBufferHeight);
        if (FAILED(device_->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, back.put())) ||
            FAILED(device_->CreateOffscreenPlainSurface(width, height, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, copy.put(),
                                                        nullptr)) ||
            FAILED(device_->GetRenderTargetData(back.get(), copy.get())) ||
            FAILED(copy->LockRect(&lock, nullptr, D3DLOCK_READONLY)))
            return false;
        out.width = width;
        out.height = height;
        out.pixels.resize(static_cast<size_t>(width) * height);
        for (int y = 0; y < height; ++y)
            std::memcpy(out.pixels.data() + static_cast<size_t>(y) * width,
                        static_cast<const char*>(lock.pBits) + y * lock.Pitch, width * size_t{4});
        copy->UnlockRect();
        for (uint32_t& pixel : out.pixels) pixel |= 0xFF000000u;
        return true;
    }

    // Declaration order is release order backwards: textures, device, d3d, then the DLL.
    Library library_;
    ComPtr<IDirect3D9> d3d_;
    ComPtr<IDirect3DDevice9> device_;
    ComPtr<IDirect3DPixelShader9> shader_;
    std::vector<ComPtr<IDirect3DTexture9>> textures_;
    std::vector<std::pair<float, float>> nudges_;  // kTexelNudge in each texture's widths and heights
    std::vector<D3dVertex> batch_;
    D3DPRESENT_PARAMETERS params_ = {};
    HWND window_;
};

}  // namespace

std::unique_ptr<Renderer> make_d3d9_renderer(HWND__* window) {
    if (!window) return nullptr;
    auto renderer = std::make_unique<D3d9Renderer>(window);
    if (!renderer->create()) return nullptr;
    return renderer;
}

}  // namespace rr

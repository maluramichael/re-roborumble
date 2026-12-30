// Direct3D 9 with pretransformed corners and one small pixel shader, loaded at run time so the program also starts
// without DirectX 9.
#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

#include "gfx/com_ptr.h"
#include "gfx/d3d9_overlay.h"
#include "gfx/gamma.h"
#include "gfx/glow_lit_ps.h"
#include "gfx/glow_ps.h"
#include "gfx/light_ps.h"
#include "gfx/renderer.h"

namespace rr {
namespace {

struct D3dVertex {
    float x, y, z, rhw, u, v;
    float column, pair;  // for light.hlsl
    float r, g, b;       // the light, 1 leaves the texel as it is
    // For the glow: where in the frame (0 to 1) times depth, and depth. Their quotient is linear on screen.
    float sx, sy, sw;
};
constexpr DWORD kFormat =
    D3DFVF_XYZRHW | D3DFVF_TEX3 | D3DFVF_TEXCOORDSIZE4(0) | D3DFVF_TEXCOORDSIZE3(1) | D3DFVF_TEXCOORDSIZE3(2);

// A corner of a row: a D3dVertex without what only the glow needs.
struct RowVertex {
    float x, y, z, rhw, u, v, column, pair, r, g, b;
};
constexpr DWORD kRowFormat = D3DFVF_XYZRHW | D3DFVF_TEX2 | D3DFVF_TEXCOORDSIZE4(0) | D3DFVF_TEXCOORDSIZE3(1);
// The rows the vertex buffer holds: their corners are counted in 16 bits.
constexpr int kBufferRows = 65536 / 4;

// A channel of a light, 1 leaves the texel as it is.
float level(uint32_t channel) {
    static const std::array<float, 256> table = [] {
        std::array<float, 256> out{};
        for (int i = 0; i < 256; ++i) out[i] = static_cast<float>(i) / 255;
        return out;
    }();
    return table[channel & 255];
}

// Whether two triangles share no pixel: all of one lies beyond a side of the other, or on it (the fill rule gives a
// pixel on a shared side to one of them).
bool apart(const D3dVertex* a, const D3dVertex* b) {
    const auto beyond = [](const D3dVertex* one, const D3dVertex* other) {
        for (int i = 0; i < 3; ++i) {
            const D3dVertex &p = one[i], &q = one[(i + 1) % 3], &third = one[(i + 2) % 3];
            const auto side = [&](const D3dVertex& v) {
                return double(q.x - p.x) * (v.y - p.y) - double(q.y - p.y) * (v.x - p.x);
            };
            const double in = side(third);
            if (side(other[0]) * in <= 0 && side(other[1]) * in <= 0 && side(other[2]) * in <= 0) return true;
        }
        return false;
    };
    return beyond(a, b) || beyond(b, a);
}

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
        return SUCCEEDED(d3d_->CreateDevice(
                   D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window_,
                   // In software a frame of the mission takes twice as long: it has 150,000
                   // corners, for the rows of its triangles.
                   (caps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT ? D3DCREATE_HARDWARE_VERTEXPROCESSING
                                                                  : D3DCREATE_SOFTWARE_VERTEXPROCESSING) |
                       D3DCREATE_FPU_PRESERVE,
                   &params_, device_.put())) &&
               // Shaders and the managed table survive Reset.
               SUCCEEDED(device_->CreatePixelShader(reinterpret_cast<const DWORD*>(kLightShader), shader_.put())) &&
               SUCCEEDED(device_->CreatePixelShader(reinterpret_cast<const DWORD*>(kGlowShader), glow_.put())) &&
               SUCCEEDED(device_->CreatePixelShader(reinterpret_cast<const DWORD*>(kGlowLitShader), glow_lit_.put())) &&
               create_bits() && create_corners();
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
        images_.emplace_back();
        const int id = static_cast<int>(textures_.size()) - 1;
        update_texture(id, image);
        return id;
    }

    size_t texture_count() const override { return textures_.size(); }
    void drop_textures(size_t keep) override {
        textures_.resize(keep);
        nudges_.resize(keep);
        images_.resize(keep);
    }

    void update_texture(int texture, const Image& image) override {
        images_[texture] = image;
        upload(texture);
    }

    void set_gamma(float gamma) override {
        if (gamma == gamma_.value()) return;
        gamma_ = Gamma(gamma);
        for (size_t i = 0; i < images_.size(); ++i) upload(static_cast<int>(i));
    }

    bool begin_frame(int width, int height, uint32_t clear) override {
        if (width <= 0 || height <= 0) return false;
        const HRESULT state = device_->TestCooperativeLevel();
        if (state == D3DERR_DEVICELOST) return false;
        if (state == D3DERR_DEVICENOTRESET || static_cast<UINT>(width) != params_.BackBufferWidth ||
            static_cast<UINT>(height) != params_.BackBufferHeight) {
            params_.BackBufferWidth = width;
            params_.BackBufferHeight = height;
            // The default pool has to be empty.
            below_.reset();
            rows_.reset();
            if (FAILED(device_->Reset(&params_))) return false;
        }
        device_->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, clear, 0.0f, 0);
        if (FAILED(device_->BeginScene())) return false;
        // Set every frame: Reset drops the states.
        device_->SetRenderState(D3DRS_LIGHTING, FALSE);
        device_->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        device_->SetRenderState(D3DRS_ZENABLE, TRUE);
        device_->SetRenderState(D3DRS_ZFUNC, D3DCMP_GREATEREQUAL);
        device_->SetRenderState(D3DRS_ALPHAREF, 0);
        device_->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
        set_blend(Blend::kCover);
        set_filtering(false);
        // The copy of the frame and the table of the glow.
        for (const DWORD stage : {1, 2}) {
            device_->SetSamplerState(stage, D3DSAMP_MINFILTER, D3DTEXF_POINT);
            device_->SetSamplerState(stage, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
            device_->SetSamplerState(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            device_->SetSamplerState(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        }
        device_->SetPixelShader(shader_.get());
        device_->SetFVF(kFormat);
        return true;
    }

    void clear_depth() override { device_->Clear(0, nullptr, D3DCLEAR_ZBUFFER, 0, 0.0f, 0); }

    void set_blend(Blend blend) override {
        const bool darken = blend == Blend::kDarken;
        device_->SetRenderState(D3DRS_ALPHABLENDENABLE, blend == Blend::kCover ? FALSE : TRUE);
        device_->SetRenderState(D3DRS_ZWRITEENABLE, blend == Blend::kCover ? TRUE : FALSE);
        device_->SetRenderState(D3DRS_SRCBLEND, darken ? D3DBLEND_ZERO : D3DBLEND_ONE);
        device_->SetRenderState(D3DRS_DESTBLEND, darken ? D3DBLEND_INVSRCCOLOR : D3DBLEND_ONE);
    }

    void set_filtering(bool on) override {
        filtering_ = on;
        sample(on ? D3DTEXF_LINEAR : D3DTEXF_POINT);
    }

    void draw(int texture, const Vertex* vertices, int count) override {
        if (count < 3) return;
        fill(texture, vertices, count);
        device_->SetTexture(0, textures_[texture].get());
        // Alpha 0 is a hole, as in the software renderer.
        device_->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
        device_->DrawPrimitiveUP(D3DPT_TRIANGLELIST, count / 3, batch_.data(), sizeof(D3dVertex));
        device_->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    }

    void draw_rows(int texture, const Row* rows, int count) override {
        if (count < 1) return;
        if (!rows_.get()) {
            rows_used_ = 0;
            if (FAILED(device_->CreateVertexBuffer(kBufferRows * 4 * sizeof(RowVertex),
                                                   D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, kRowFormat, D3DPOOL_DEFAULT,
                                                   rows_.put(), nullptr)))
                return;
        }
        device_->SetTexture(0, textures_[texture].get());
        device_->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
        device_->SetFVF(kRowFormat);
        device_->SetStreamSource(0, rows_.get(), 0, sizeof(RowVertex));
        device_->SetIndices(corners_.get());
        for (int done = 0; done < count;) {
            // A full buffer begins anew, the card keeps the old one until it has drawn it.
            if (rows_used_ == kBufferRows) rows_used_ = 0;
            const int part = std::min(count - done, kBufferRows - rows_used_);
            void* to = nullptr;
            if (FAILED(rows_->Lock(rows_used_ * 4 * sizeof(RowVertex), part * 4 * sizeof(RowVertex), &to,
                                   rows_used_ == 0 ? D3DLOCK_DISCARD : D3DLOCK_NOOVERWRITE)))
                break;
            fill_rows(static_cast<RowVertex*>(to), texture, rows + done, part);
            rows_->Unlock();
            device_->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, rows_used_ * 4, 0, part * 4, 0, part * 2);
            rows_used_ += part, done += part;
        }
        device_->SetFVF(kFormat);
        device_->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    }

    // Direct3D 9 cannot combine bits while blending: the shader reads a copy of the frame. A copy and a call for each
    // run of triangles that share no pixel, so that each sees the ones before it as in the software renderer.
    void draw_glow(int texture, const Vertex* vertices, int count, bool lit) override {
        if (count < 3) return;
        const LONG width = static_cast<LONG>(params_.BackBufferWidth);
        const LONG height = static_cast<LONG>(params_.BackBufferHeight);
        if (!below_.get() && FAILED(device_->CreateTexture(width, height, 1, D3DUSAGE_RENDERTARGET, D3DFMT_X8R8G8B8,
                                                           D3DPOOL_DEFAULT, below_.put(), nullptr)))
            return;
        ComPtr<IDirect3DSurface9> back, copy;
        if (FAILED(device_->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, back.put())) ||
            FAILED(below_->GetSurfaceLevel(0, copy.put())))
            return;
        fill(texture, vertices, count);
        if (filtering_) sample(D3DTEXF_POINT);
        device_->SetTexture(0, textures_[texture].get());
        device_->SetTexture(2, bits_.get());
        device_->SetPixelShader((lit ? glow_lit_ : glow_).get());
        device_->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        const int corners = count - count % 3;
        for (int first = 0, end = 0; first < corners; first = end) {
            const auto alone = [&](int next) {
                for (int i = first; i < next; i += 3)
                    if (!apart(&batch_[i], &batch_[next])) return false;
                return true;
            };
            for (end = first + 3; end < corners && alone(end);) end += 3;
            float left = batch_[first].x, top = batch_[first].y, right = left, bottom = top;
            for (int i = first + 1; i < end; ++i) {
                left = std::min(left, batch_[i].x), right = std::max(right, batch_[i].x);
                top = std::min(top, batch_[i].y), bottom = std::max(bottom, batch_[i].y);
            }
            const RECT box{std::max<LONG>(static_cast<LONG>(std::floor(left)), 0),
                           std::max<LONG>(static_cast<LONG>(std::floor(top)), 0),
                           std::min<LONG>(static_cast<LONG>(std::ceil(right)) + 1, width),
                           std::min<LONG>(static_cast<LONG>(std::ceil(bottom)) + 1, height)};
            if (box.left >= box.right || box.top >= box.bottom) continue;
            device_->SetTexture(1, nullptr);
            device_->StretchRect(back.get(), &box, copy.get(), &box, D3DTEXF_NONE);
            device_->SetTexture(1, below_.get());
            device_->DrawPrimitiveUP(D3DPT_TRIANGLELIST, (end - first) / 3, &batch_[first], sizeof(D3dVertex));
        }
        device_->SetTexture(1, nullptr);
        device_->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
        device_->SetPixelShader(shader_.get());
        if (filtering_) sample(D3DTEXF_LINEAR);
    }

    bool end_frame(Image* readback) override {
        device_->EndScene();
        if (readback && !read(*readback)) return false;
        if (overlay_) over_.draw(device_.get(), *overlay_);
        return SUCCEEDED(device_->Present(nullptr, nullptr, nullptr, nullptr));
    }

private:
    void sample(D3DTEXTUREFILTERTYPE filter) {
        device_->SetSamplerState(0, D3DSAMP_MINFILTER, filter);
        device_->SetSamplerState(0, D3DSAMP_MAGFILTER, filter);
    }

    void upload(int texture) {
        const Image& image = images_[texture];
        IDirect3DTexture9* target = textures_[texture].get();
        D3DLOCKED_RECT lock;
        if (!target || FAILED(target->LockRect(0, &lock, nullptr, 0))) return;
        for (int y = 0; y < image.height; ++y) {
            const uint32_t* from = image.pixels.data() + static_cast<size_t>(y) * image.width;
            uint32_t* to = reinterpret_cast<uint32_t*>(static_cast<char*>(lock.pBits) + y * lock.Pitch);
            if (gamma_.changes())
                std::transform(from, from + image.width, to, gamma_);
            else
                std::memcpy(to, from, image.width * size_t{4});
        }
        target->UnlockRect(0);
    }

    void fill(int texture, const Vertex* vertices, int count) {
        // Only grows: what was written before is overwritten, not cleared.
        if (batch_.size() < static_cast<size_t>(count)) batch_.resize(count);
        const std::pair<float, float> nudge = nudges_[texture];
        const float wide = static_cast<float>(params_.BackBufferWidth);
        const float high = static_cast<float>(params_.BackBufferHeight);
        // Direct3D 9 puts pixel centres on whole coordinates, the interface on halves. rhw is 1 for every vertex: the
        // software renderer of the original maps textures without perspective correction.
        D3dVertex* out = batch_.data();
        for (int i = 0; i < count; ++i, ++out) {
            const Vertex& v = vertices[i];
            const float x = snap(v.x), y = snap(v.y);
            *out = {x - 0.5f,
                    y - 0.5f,
                    depth_value(v.depth),
                    1.0f,
                    v.u + nudge.first,
                    v.v + nudge.second,
                    x / 2,
                    v.pair,
                    level(v.light >> 16),
                    level(v.light >> 8),
                    level(v.light),
                    x / wide,
                    y / high,
                    1.0f};
        }
    }

    // The corners of each row: left upper, right upper, right lower, left lower. As fill() makes them; `to` is memory
    // of the card, written in its order and never read.
    void fill_rows(RowVertex* to, int texture, const Row* rows, int count) const {
        const std::pair<float, float> nudge = nudges_[texture];
        for (const Row* row = rows; row != rows + count; ++row, to += 4) {
            const auto corner = [&](int column, int y, const Row::End& end) {
                const float x = static_cast<float>(column);
                return RowVertex{x - 0.5f,
                                 static_cast<float>(y) - 0.5f,
                                 depth_value(end.depth),
                                 1.0f,
                                 end.u + nudge.first,
                                 end.v + nudge.second,
                                 x / 2,
                                 row->pair,
                                 level(end.light >> 16),
                                 level(end.light >> 8),
                                 level(end.light)};
            };
            RowVertex left = corner(row->from, row->y, row->first), right = corner(row->to, row->y, row->last);
            to[0] = left, to[1] = right;
            left.y = right.y = static_cast<float>(row->y + 1) - 0.5f;
            to[2] = right, to[3] = left;
        }
    }

    // Which corners the two triangles of each row take.
    bool create_corners() {
        void* to = nullptr;
        constexpr UINT kBytes = kBufferRows * 6 * sizeof(uint16_t);
        if (FAILED(device_->CreateIndexBuffer(kBytes, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED,
                                              corners_.put(), nullptr)) ||
            FAILED(corners_->Lock(0, kBytes, &to, 0)))
            return false;
        uint16_t* out = static_cast<uint16_t*>(to);
        for (int row = 0; row < kBufferRows; ++row)
            for (const int corner : {0, 1, 2, 0, 2, 3}) *out++ = static_cast<uint16_t>(4 * row + corner);
        return SUCCEEDED(corners_->Unlock());
    }

    // bits[x, y] = x | y, for the glow.
    bool create_bits() {
        D3DLOCKED_RECT lock;
        if (FAILED(device_->CreateTexture(64, 64, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_MANAGED, bits_.put(), nullptr)) ||
            FAILED(bits_->LockRect(0, &lock, nullptr, 0)))
            return false;
        for (int y = 0; y < 64; ++y) {
            uint32_t* row = reinterpret_cast<uint32_t*>(static_cast<char*>(lock.pBits) + y * lock.Pitch);
            for (int x = 0; x < 64; ++x) row[x] = static_cast<uint32_t>(x | y) << 16;
        }
        return SUCCEEDED(bits_->UnlockRect(0));
    }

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
    ComPtr<IDirect3DPixelShader9> shader_, glow_, glow_lit_;
    ComPtr<IDirect3DTexture9> bits_, below_;  // below_: a copy of the frame, for the glow
    ComPtr<IDirect3DIndexBuffer9> corners_;
    ComPtr<IDirect3DVertexBuffer9> rows_;
    int rows_used_ = 0;  // of rows_, by what was drawn since it began anew
    std::vector<ComPtr<IDirect3DTexture9>> textures_;
    D3d9Overlay over_;
    std::vector<Image> images_;  // as they came, for another gamma
    Gamma gamma_;
    bool filtering_ = false;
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

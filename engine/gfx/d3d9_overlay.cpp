#include <windows.h>

#include "gfx/d3d9_overlay.h"

#include <cstring>

#include "re/perf.h"

namespace rr {

bool D3d9Overlay::upload(IDirect3DDevice9* device, const re::perf::Image& image) {
    if (!texture_.get() || width_ != image.width || height_ != image.height) {
        texture_.reset();
        if (FAILED(device->CreateTexture(image.width, image.height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED,
                                         texture_.put(), nullptr)))
            return false;
        width_ = image.width, height_ = image.height, revision_ = 0;
    }
    if (revision_ == image.revision) return true;
    D3DLOCKED_RECT lock;
    if (FAILED(texture_->LockRect(0, &lock, nullptr, 0))) return false;
    for (int y = 0; y < height_; ++y)
        std::memcpy(static_cast<char*>(lock.pBits) + y * lock.Pitch, image.pixels + static_cast<size_t>(y) * width_,
                    width_ * size_t{4});
    texture_->UnlockRect(0);
    revision_ = image.revision;
    return true;
}

void D3d9Overlay::draw(IDirect3DDevice9* device, const re::perf::Image& image) {
    if (!upload(device, image) || FAILED(device->BeginScene())) return;  // the game goes on without it
    // Direct3D 9 puts pixel centres on whole coordinates.
    const float left = static_cast<float>(image.x) - 0.5f, top = static_cast<float>(image.y) - 0.5f;
    const float right = left + static_cast<float>(image.width * image.scale);
    const float bottom = top + static_cast<float>(image.height * image.scale);
    struct Corner {
        float x, y, z, rhw, u, v;
    };
    const Corner quad[] = {
        {left, top, 0, 1, 0, 0}, {right, top, 0, 1, 1, 0}, {left, bottom, 0, 1, 0, 1}, {right, bottom, 0, 1, 1, 1}};
    device->SetPixelShader(nullptr);
    device->SetRenderState(D3DRS_ZENABLE, FALSE);
    device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
    device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
    device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    device->SetTexture(0, texture_.get());
    device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
    device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(Corner));
    device->EndScene();
}

}  // namespace rr

// The pixel shader of the Direct3D 9 backend: texel times light, the light blended like a texture coordinate (the fixed
// function blends colours coarser than the software renderer). It rounds to whole steps itself: what a card does when it
// writes the frame may be off by more than half a step. light_ps.h holds it compiled; after a change run
//   fxc /nologo /T ps_2_0 /E main /Vn kLightShader /Fh engine/gfx/light_ps.h engine/gfx/light.hlsl
// and put "// clang-format off" back on top.
sampler image : register(s0);

// uv.z is half the column of the frame, uv.w Vertex::pair: taken off v on the even columns.
float4 main(float4 uv : TEXCOORD0, float3 light : TEXCOORD1) : COLOR {
    float4 texel = tex2D(image, float2(uv.x, uv.y - uv.w * step(frac(uv.z), 0.5)));
    // Above one half by kLightNudge of renderer.h.
    float3 value = texel.rgb * light * 255 + 0.5 + 1.0 / 1024;
    return float4((value - frac(value)) / 255, texel.a);
}

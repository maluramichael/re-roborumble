// The pixel shader of the glow (Renderer::draw_glow): the texel ORed into the frame in 16 bit colour. Shader model 2
// has no bit operations, so a table gives x | y. glow_ps.h holds it compiled; after a change run
//   fxc /nologo /T ps_2_0 /E main /Vn kGlowShader /Fh engine/gfx/glow_ps.h engine/gfx/glow.hlsl
// and put "// clang-format off" back on top.
sampler image : register(s0);
sampler below : register(s1);  // the frame
sampler bits : register(s2);   // 64 x 64, red = x | y

float4 combine(float3 a, float3 at) {
    const float3 step = float3(8, 4, 8);
    float3 b = tex2Dproj(below, float4(at.xy, 0, at.z)).rgb * 255 + 0.5;
    a = (a / step - frac(a / step) + 0.5) / 64;
    b = (b / step - frac(b / step) + 0.5) / 64;
    float3 c;
    c.r = tex2D(bits, float2(a.r, b.r)).r;
    c.g = tex2D(bits, float2(a.g, b.g)).r;
    c.b = tex2D(bits, float2(a.b, b.b)).r;
    // 5 or 6 bits spread over 8, as rgb565() does it.
    c = c * 255 + 0.5;
    c -= frac(c);
    const float3 high = float3(4, 16, 4);
    float3 value = c * step + (c / high - frac(c / high)) + 1.0 / 1024;
    return float4(value / 255, 1);
}

float4 main(float2 uv : TEXCOORD0, float3 at : TEXCOORD2) : COLOR {
    return combine(tex2D(image, uv).rgb * 255 + 0.5, at);
}

// The texel times the light first, rounded as light.hlsl does (the liquids). glow_lit_ps.h holds it compiled:
//   fxc /nologo /T ps_2_0 /E lit /Vn kGlowLitShader /Fh engine/gfx/glow_lit_ps.h engine/gfx/glow.hlsl
float4 lit(float2 uv : TEXCOORD0, float3 light : TEXCOORD1, float3 at : TEXCOORD2) : COLOR {
    float3 value = tex2D(image, uv).rgb * light * 255 + 0.5 + 1.0 / 1024;
    return combine(value - frac(value) + 0.5, at);
}

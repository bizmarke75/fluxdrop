// @name Solaris Vortex
// @category FEEDBACK
// @accent MilkDrop Neon Swirl
// @decay 0.945

#include "_common.hlsli"

float4 main(PSInput i) : SV_TARGET {
    float2 uv = i.uv;
    float2 p = aspectUV(uv);
    float r = length(p);
    float a = atan2(p.y, p.x);

    float t = uTime.x;
    float bt = uTime.z;
    float bass = uBands.x;
    float mid = uBands.y;
    float treb = uBands.z;
    float beat = uBeat.x;

    // Classic MilkDrop radial zoom + audio-modulated swirl feedback
    float zoom = 0.968 - bass * 0.018 - beat * 0.014 + 0.008 * sin(r * 5.0 - bt * 2.0);
    float twist = (0.016 + mid * 0.022) * sin(t * 0.37) + 0.014 * beat * cos(r * 3.0);

    float2 wp = mul(rot2(twist), p * zoom);
    // Subtle fluid curl displacement
    wp += 0.006 * float2(sin(p.y * 4.5 + bt), cos(p.x * 4.5 - bt)) * (0.5 + mid);
    float2 warpUV = unaspectUV(wp);

    float3 prev = samplePrevChromatic(warpUV, 0.0045 + beat * 0.006);
    // Slight hue rotation inside the feedback trail
    prev = lerp(prev, prev.gbr, 0.025 + treb * 0.02);
    float decay = 0.925 + 0.03 * saturate(uBands.w);
    float3 col = prev * decay;

    // Dual phase-shifted neon MilkDrop waveforms
    float w1 = wave(uv.x) * (0.34 + bass * 0.16);
    float w2 = wave(1.0 - uv.x) * (0.24 + mid * 0.14);
    float d1 = abs(p.y - w1 * cos(t * 0.4) - 0.12 * sin(p.x * 3.0 + bt));
    float d2 = abs(p.y + w2 * sin(t * 0.35) + 0.12 * cos(p.x * 3.5 - bt));

    float3 c1 = palette(t * 0.08 + uv.x * 0.5, float3(0.5,0.5,0.5), float3(0.5,0.5,0.5), float3(1.0,1.0,1.0), float3(0.00, 0.33, 0.67));
    float3 c2 = palette(t * 0.09 + 0.45 + uBeat.w * 0.3, float3(0.5,0.5,0.5), float3(0.5,0.5,0.5), float3(1.0,0.8,0.6), float3(0.15, 0.45, 0.80));

    col += glowLine(d1, 0.007, 0.85 + bass * 0.6) * c1;
    col += glowLine(d2, 0.006, 0.65 + treb * 0.5) * c2;

    // Beat shockwave ring & polar frequency corona
    float s = spec(abs(a) / PI * 0.85);
    float ringR = 0.32 + s * 0.32 + beat * 0.12;
    float dRing = abs(r - ringR);
    float3 ringCol = hsv2rgb(float3(frac(t * 0.05 + a / TAU + s * 0.25), 0.85, 1.0));
    col += glowLine(dRing, 0.006 + beat * 0.005, 0.75 + beat * 1.1) * ringCol;

    // Soft vignette so edges stay clean on 4K TV
    col *= smoothstep(2.05, 0.35, r);
    return float4(min(col, 4.0), 1.0);
}

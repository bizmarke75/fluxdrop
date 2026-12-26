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

    float3 prev = samplePrevChromatic(warpUV, 0.0032 + beat * 0.0045);
    prev = lerp(prev, prev.gbr, 0.018 + treb * 0.015);
    // Respect Trail Calmness (uExtra.w) + subtle black floor so trails stay clean, never busy soup
    float decay = clamp(uExtra.w, 0.72, 0.94);
    float3 col = max(prev * decay - 0.003, 0.0);

    // Clean dual phase-shifted neon MilkDrop waveforms
    float w1 = wave(uv.x) * (0.30 + bass * 0.16);
    float w2 = wave(1.0 - uv.x) * (0.20 + mid * 0.12);
    float d1 = abs(p.y - w1 * cos(t * 0.35) - 0.10 * sin(p.x * 2.8 + bt));
    float d2 = abs(p.y + w2 * sin(t * 0.30) + 0.10 * cos(p.x * 3.1 - bt));

    float3 c1 = palette(t * 0.06 + uv.x * 0.45, float3(0.45,0.45,0.50), float3(0.48,0.48,0.50), float3(1.0,1.0,1.0), float3(0.00, 0.33, 0.67));
    float3 c2 = palette(t * 0.07 + 0.45 + uBeat.w * 0.25, float3(0.45,0.45,0.50), float3(0.48,0.48,0.50), float3(1.0,0.8,0.6), float3(0.15, 0.45, 0.80));

    col += glowLine(d1, 0.0055, 0.72 + bass * 0.55) * c1;
    col += glowLine(d2, 0.0045, 0.48 + treb * 0.42) * c2;

    // Beat shockwave ring & polar frequency corona
    float s = spec(abs(a) / PI * 0.85);
    float ringR = 0.30 + s * 0.28 + beat * 0.14;
    float dRing = abs(r - ringR);
    float3 ringCol = hsv2rgb(float3(frac(t * 0.04 + a / TAU + s * 0.22), 0.82, 1.0));
    col += glowLine(dRing, 0.0048 + beat * 0.004, 0.58 + beat * 0.95) * ringCol;

    col *= smoothstep(1.95, 0.30, r);
    col = col / (1.0 + col * 0.20);
    return float4(min(col, 3.2), 1.0);
}

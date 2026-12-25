// @name Kaleido Prism
// @category FEEDBACK
// @accent 8-Fold Crystal Mirror
// @decay 0.94

#include "_common.hlsli"

float4 main(PSInput i) : SV_TARGET {
    float2 p = aspectUV(i.uv);
    float t = uTime.x;
    float bt = uTime.z;
    float bass = uBands.x;
    float mid = uBands.y;
    float treb = uBands.z;
    float beat = uBeat.x;

    // 8-fold kaleidoscope mirror folding
    float r = length(p);
    float a = atan2(p.y, p.x) + t * 0.14;
    float slices = 8.0;
    float sector = TAU / slices;
    a = abs(fmod(abs(a), sector) - sector * 0.5);
    float2 kp = float2(cos(a), sin(a)) * r;

    // Feedback warp pulls outward into fractal stained-glass trails
    float2 fp = mul(rot2(0.012 * sin(t * 0.5) + beat * 0.02), p * (0.974 - bass * 0.015));
    fp += 0.008 * float2(cos(r * 7.0 - bt * 2.2), sin(r * 7.0 - bt * 2.2));
    float3 prev = samplePrevChromatic(unaspectUV(fp), 0.005 + treb * 0.005);
    float3 col = prev * 0.915;

    // Audio-reactive crystal prism arcs inside folded space
    float sp1 = spec(frac(r * 0.65));
    float sp2 = spec(frac(a * 1.5 + 0.1));
    float wv  = wave(frac(r * 0.8 + 0.1));

    float hexD = abs(sdHex(mul(rot2(-bt * 0.35), kp), 0.38 + bass * 0.20 + beat * 0.12));
    float arcD = abs(kp.y - 0.18 * sin(kp.x * 8.0 + bt * 1.8) - wv * 0.15);
    float nodeD = length(kp - float2(0.42 + sp1 * 0.25, 0.14 * sin(bt + sp2 * 4.0))) - (0.025 + beat * 0.03);

    float3 prismCol1 = palette(r * 0.7 - t * 0.09, float3(0.5,0.5,0.5), float3(0.5,0.5,0.5), float3(1.0,1.0,1.0), float3(0.05, 0.25, 0.55));
    float3 prismCol2 = palette(a * 2.0 + t * 0.11 + sp1 * 0.4, float3(0.55,0.45,0.6), float3(0.45,0.55,0.4), float3(1.0,1.0,0.8), float3(0.60, 0.15, 0.35));

    col += glowLine(hexD, 0.006, 0.85 + beat * 1.1) * prismCol1;
    col += glowLine(arcD, 0.005, 0.55 + mid * 0.7) * prismCol2;
    col += glowLine(nodeD, 0.012, 0.7 + treb * 0.9) * float3(1.1, 0.95, 1.3);

    col *= smoothstep(2.1, 0.4, r);
    return float4(min(col, 4.0), 1.0);
}

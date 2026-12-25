// @name Liquid Plasma
// @category FEEDBACK
// @accent Curl-Flow Oil Slick
// @decay 0.95

#include "_common.hlsli"

float4 main(PSInput i) : SV_TARGET {
    float2 uv = i.uv;
    float2 p = aspectUV(uv);
    float t = uTime.x;
    float bt = uTime.z;
    float bass = uBands.x;
    float mid = uBands.y;
    float treb = uBands.z;
    float beat = uBeat.x;

    // Analytic curl-like fluid flow field for silky oil-slick trails
    float2 q = p * 1.65;
    float n1 = fbm(q + float2(t * 0.16, -t * 0.12));
    float n2 = fbm(q + float2(-t * 0.14, t * 0.18) + n1 * 1.8);
    float angle = n2 * TAU * 1.5 + bt * 0.45;
    float2 flow = float2(cos(angle), sin(angle)) * (0.0045 + bass * 0.0055 + beat * 0.005);

    float2 sampleUV = uv - flow * float2(uRes.y * uRes.z, 1.0);
    // Gentle outward breathe
    sampleUV = (sampleUV - 0.5) * (0.992 - bass * 0.008) + 0.5;

    float3 prev = samplePrevChromatic(sampleUV, 0.003 + beat * 0.004);
    float3 col = prev * 0.94;

    // Inject glowing spectral plasma filaments along fluid ridges
    float ridge = abs(frac(n2 * 3.5 + t * 0.12) - 0.5) * 2.0;
    float filament = pow(saturate(1.0 - ridge * 4.5), 3.0);
    float s = spec(saturate(n1));

    float3 fluidCol = palette(n2 * 0.9 + t * 0.04 + uBeat.w * 0.25,
                              float3(0.42, 0.45, 0.55),
                              float3(0.48, 0.45, 0.45),
                              float3(1.0, 0.9, 0.8),
                              float3(0.02, 0.28, 0.58));

    col += filament * fluidCol * (0.22 + s * 0.85 + beat * 0.45);

    // Center harmonic ribbon pulsing through the liquid
    float wv = wave(uv.x);
    float ribbonD = abs(p.y - (wv * 0.42 + 0.2 * sin(p.x * 2.4 + bt * 1.1)));
    col += glowLine(ribbonD, 0.005, 0.45 + mid * 0.75) * lerp(fluidCol, float3(1.0, 0.92, 0.8), 0.45);

    // Subtle treble sparkles
    float spk = pow(saturate(noise2(p * 18.0 + t * 2.5)), 12.0) * treb;
    col += spk * float3(0.7, 0.95, 1.3) * 1.6;

    return float4(min(col, 3.8), 1.0);
}

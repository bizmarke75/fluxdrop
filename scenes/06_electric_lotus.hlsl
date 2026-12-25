// @name Electric Lotus
// @category FEEDBACK
// @accent Sacred Geometry Mandala
// @decay 0.935

#include "_common.hlsli"

float4 main(PSInput i) : SV_TARGET {
    float2 p = aspectUV(i.uv);
    float r = length(p);
    float a = atan2(p.y, p.x);

    float t = uTime.x;
    float bt = uTime.z;
    float bass = uBands.x;
    float mid = uBands.y;
    float treb = uBands.z;
    float beat = uBeat.x;

    // Breathing geometric zoom feedback
    float2 wp = mul(rot2(-0.011 * cos(t * 0.4)), p * (0.972 - bass * 0.016));
    float3 prev = samplePrevChromatic(unaspectUV(wp), 0.0035 + beat * 0.005);
    float3 col = prev * 0.92;

    // Dual counter-rotating sacred lotus petal rings
    float petals1 = 6.0;
    float petals2 = 12.0;
    float s1 = spec(frac(abs(a) / PI * 0.8));
    float s2 = spec(frac(abs(a) / PI * 0.5 + 0.35));

    float r1 = 0.28 + 0.16 * abs(cos(a * petals1 * 0.5 + bt * 0.7)) + s1 * 0.24 + beat * 0.08;
    float r2 = 0.42 + 0.18 * abs(sin(a * petals2 * 0.5 - bt * 0.55)) + s2 * 0.22;

    float d1 = abs(r - r1);
    float d2 = abs(r - r2);

    float3 lotus1 = palette(t * 0.07 + r * 0.9, float3(0.5,0.45,0.55), float3(0.5,0.45,0.45), float3(1.0,1.0,0.9), float3(0.85, 0.15, 0.45));
    float3 lotus2 = palette(t * 0.08 + 0.5 - r * 0.7, float3(0.4,0.55,0.6), float3(0.4,0.45,0.4), float3(1.0,0.9,1.0), float3(0.10, 0.50, 0.75));

    col += glowLine(d1, 0.0055, 0.9 + bass * 0.75) * lotus1;
    col += glowLine(d2, 0.0045, 0.75 + treb * 0.85) * lotus2;

    // Inner waveform jewel
    float wv = wave(frac(a / TAU + 0.5));
    float dJewel = abs(r - (0.14 + wv * 0.07 + mid * 0.05));
    col += glowLine(dJewel, 0.004, 0.7 + beat * 0.9) * float3(1.2, 1.05, 0.85);

    col *= smoothstep(2.05, 0.35, r);
    return float4(min(col, 4.0), 1.0);
}

// @name Aurora Ribbons
// @category 3D
// @accent Spectral Northern Lights Curtains
// @decay 0.80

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

    // Deep arctic OLED night sky
    float3 col = lerp(float3(0.005, 0.012, 0.028), float3(0.002, 0.004, 0.012), uv.y);

    // 5 layered 3D aurora silk curtains driven by the 512-bin spectrum
    for (int k = 0; k < 5; ++k) {
        float fk = (float)k;
        float depth = 0.7 + fk * 0.35;
        float xNorm = saturate(uv.x * 0.85 + fk * 0.03);
        float sVal = specSmooth(xNorm);
        float wVal = wave(uv.x);

        float waveY = -0.35 + fk * 0.16
                    + 0.14 * sin(p.x * (1.8 + fk * 0.45) + bt * (0.55 + fk * 0.12) + fk * 2.0)
                    + 0.07 * cos(p.x * 4.2 - t * 0.9 + fk)
                    + wVal * 0.08 * (1.0 - fk * 0.14);

        float dy = p.y - waveY;
        // Vertical glowing aurora curtain extending upward from the ribbon spine
        float curtainH = 0.22 + sVal * 0.52 + bass * 0.14;
        float vertical = smoothstep(0.04, -0.02, dy) * exp(-max(-dy, 0.0) / max(curtainH, 0.05));
        float spine = exp(-abs(dy) * 32.0);

        // Shimmering vertical striations
        float shimmer = 0.55 + 0.45 * sin(p.x * (18.0 + fk * 6.0) + noise2(float2(p.x * 3.0, t * 0.6 + fk)) * 5.0);

        float3 ribbonCol = palette(fk * 0.18 + uv.x * 0.45 + t * 0.03,
                                   float3(0.18, 0.52, 0.48),
                                   float3(0.45, 0.45, 0.50),
                                   float3(0.9, 1.0, 1.0),
                                   float3(0.28, 0.08, 0.52));

        col += (vertical * shimmer * 0.55 + spine * 0.75) * ribbonCol * (0.45 + sVal * 1.15 + beat * 0.35) / depth;
    }

    // Subtle treble starlight dust
    float2 sc = floor(p * 42.0);
    float sr = hash21(sc);
    if (sr > 0.985) {
        float tw = 0.5 + 0.5 * sin(t * 5.0 + sr * 80.0);
        col += float3(0.7, 1.0, 1.2) * tw * (0.35 + treb * 0.9);
    }

    // Silky upward drift persistence
    float3 prev = tPrev.SampleLevel(sLinearClamp, uv + float2(0.0, 0.0025), 0).rgb;
    col = max(col, prev * 0.76);

    return float4(min(col, 3.8), 1.0);
}

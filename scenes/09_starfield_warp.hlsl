// @name Quantum Starfield
// @category 3D
// @accent Plane9 Multi-Layer Deep Space
// @decay 0.75

#include "_common.hlsli"

float3 starLayer(float2 uv, float depth, float speed, float bass, float treb) {
    float2 g = uv * depth;
    float2 id = floor(g);
    float2 f = frac(g) - 0.5;

    float3 acc = 0.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            float2 offs = float2(x, y);
            float2 cell = id + offs;
            float2 rnd = hash22(cell);
            float2 starPos = offs + (rnd - 0.5) * 0.75;
            float d = length(f - starPos);

            float size = (0.014 + rnd.x * 0.022) * (1.0 + treb * 0.45);
            float flare = size / (d + 0.008);
            flare *= smoothstep(0.45, 0.05, d);

            // Subtle diffraction cross on bright stars
            float2 df = abs(f - starPos);
            float crossGlow = max(0.0, 1.0 - df.x * 16.0) * max(0.0, 1.0 - df.y * 2.2)
                            + max(0.0, 1.0 - df.y * 16.0) * max(0.0, 1.0 - df.x * 2.2);

            float3 starCol = hsv2rgb(float3(frac(rnd.y * 0.65 + 0.52), 0.45, 1.0));
            acc += (flare * 0.55 + crossGlow * 0.14 * step(0.7, rnd.x)) * starCol;
        }
    }
    return acc;
}

float4 main(PSInput i) : SV_TARGET {
    float2 p = aspectUV(i.uv);
    float t = uTime.x;
    float bt = uTime.z;
    float bass = uBands.x;
    float mid = uBands.y;
    float treb = uBands.z;
    float beat = uBeat.x;

    // Gentle 3D camera roll
    float2 rp = mul(rot2(t * 0.06), p);

    // Deep cosmic nebula backdrop driven by low/mid spectrum
    float neb1 = fbm(rp * 1.4 + float2(t * 0.05, -t * 0.04));
    float neb2 = fbm(rp * 2.6 - float2(t * 0.07, t * 0.03) + neb1);
    float3 nebCol = palette(neb2 * 0.8 + t * 0.025,
                            float3(0.08, 0.05, 0.18),
                            float3(0.32, 0.25, 0.48),
                            float3(1.0, 0.85, 1.0),
                            float3(0.58, 0.22, 0.78));
    float3 col = nebCol * pow(saturate(neb2), 2.1) * (0.45 + bass * 0.75 + mid * 0.45);

    // 5 parallax depth layers flying smoothly toward the viewer
    for (int l = 0; l < 5; ++l) {
        float fl = (float)l / 5.0;
        float z = frac(fl - bt * 0.14);
        float scale = lerp(11.0, 1.3, z);
        float fade = smoothstep(0.0, 0.25, z) * smoothstep(1.0, 0.82, z);
        float2 layerUV = mul(rot2(fl * 2.1), rp) + float2(sin(t * 0.12 + fl), cos(t * 0.1 + fl)) * 0.2;
        col += starLayer(layerUV, scale, bt, bass, treb) * fade * (0.45 + z * 0.75);
    }

    // Center warp shockwave halo on big bass hits
    float r = length(p);
    float s = spec(saturate(r * 0.85));
    col += exp(-abs(r - (0.28 + beat * 0.35)) * 18.0) * float3(0.25, 0.85, 1.4) * (beat * 0.75 + s * 0.35);

    // Hyperspace zoom persistence trail
    float2 trailUV = (i.uv - 0.5) * (0.986 - bass * 0.012 - beat * 0.014) + 0.5;
    float3 prev = samplePrevChromatic(trailUV, 0.0025 + beat * 0.005);
    col = max(col, prev * 0.72);

    return float4(min(col, 4.0), 1.0);
}

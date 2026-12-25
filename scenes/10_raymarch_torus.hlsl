// @name Flux Core 3D
// @category 3D
// @accent Iris Xe Raymarched Gyroid Torus
// @decay 0.65

#include "_common.hlsli"

float mapCore(float3 pos, float t, float bt, float bass, float mid, float beat) {
    // Rotate object in 3D
    pos.xz = mul(rot2(bt * 0.42), pos.xz);
    pos.xy = mul(rot2(t * 0.31), pos.xy);

    // Torus base SDF
    float majorR = 0.78 + bass * 0.16 + beat * 0.08;
    float minorR = 0.26 + mid * 0.08;
    float2 q = float2(length(pos.xz) - majorR, pos.y);
    float torus = length(q) - minorR;

    // Harmonic gyroid surface carving
    float freq = 5.2 + bass * 1.2;
    float gyroid = dot(sin(pos * freq + bt), cos(pos.yzx * freq - t)) / freq;
    float disp = 0.075 * sin(pos.x * 7.0 + bt * 2.0) * cos(pos.y * 7.0 - bt * 1.6);

    float coreSphere = length(pos) - (0.34 + beat * 0.14);
    float carvedTorus = max(torus, abs(gyroid) - 0.065) + disp * 0.35;
    return min(carvedTorus, coreSphere);
}

float3 calcNormal(float3 p, float t, float bt, float bass, float mid, float beat) {
    float2 e = float2(0.004, -0.004);
    return normalize(
        e.xyy * mapCore(p + e.xyy, t, bt, bass, mid, beat) +
        e.yyx * mapCore(p + e.yyx, t, bt, bass, mid, beat) +
        e.yxy * mapCore(p + e.yxy, t, bt, bass, mid, beat) +
        e.xxx * mapCore(p + e.xxx, t, bt, bass, mid, beat)
    );
}

float4 main(PSInput i) : SV_TARGET {
    float2 p = aspectUV(i.uv);
    float t = uTime.x;
    float bt = uTime.z;
    float bass = uBands.x;
    float mid = uBands.y;
    float treb = uBands.z;
    float beat = uBeat.x;

    // Camera setup
    float3 ro = float3(0.0, 0.0, -2.55 + bass * 0.22);
    float3 rd = normalize(float3(p, 1.45));

    // Bounded 38-step raymarch tuned for 60 FPS on Intel Iris Xe
    float dist = 0.0;
    float glowAcc = 0.0;
    bool hit = false;
    float3 hitPos = ro;

    for (int s = 0; s < 38; ++s) {
        hitPos = ro + rd * dist;
        float d = mapCore(hitPos, t, bt, bass, mid, beat);
        glowAcc += 0.018 / (abs(d) + 0.025);
        if (d < 0.004) {
            hit = true;
            break;
        }
        dist += d * 0.85;
        if (dist > 6.0) break;
    }

    float3 col = float3(0.008, 0.01, 0.02);
    float3 glowCol = palette(t * 0.06 + length(p) * 0.4,
                             float3(0.45, 0.45, 0.55),
                             float3(0.50, 0.45, 0.45),
                             float3(1.0, 0.9, 1.0),
                             float3(0.05, 0.35, 0.72));

    if (hit) {
        float3 n = calcNormal(hitPos, t, bt, bass, mid, beat);
        float3 lightDir = normalize(float3(0.8, 1.0, -0.7));
        float diff = saturate(dot(n, lightDir));
        float fresnel = pow(1.0 - saturate(dot(n, -rd)), 3.0);
        float specLight = pow(saturate(dot(reflect(-lightDir, n), -rd)), 24.0);

        float3 baseCol = palette(dot(n, float3(0.3, 0.5, 0.2)) * 0.6 + t * 0.08,
                                 float3(0.25, 0.28, 0.42),
                                 float3(0.45, 0.45, 0.55),
                                 float3(1.0, 1.0, 0.9),
                                 float3(0.10, 0.42, 0.78));

        col = baseCol * (0.22 + diff * 0.75)
            + fresnel * glowCol * (1.2 + beat * 1.1)
            + specLight * float3(1.2, 1.15, 1.3) * (0.6 + treb * 0.8);
    }

    // Volumetric neon halo around core
    col += glowAcc * glowCol * (0.042 + bass * 0.032 + beat * 0.035);

    // Subtle persistence for silky motion
    float3 prev = tPrev.SampleLevel(sLinearClamp, i.uv, 0).rgb;
    col = lerp(col, max(col, prev * 0.58), 0.35);

    return float4(min(col, 4.0), 1.0);
}

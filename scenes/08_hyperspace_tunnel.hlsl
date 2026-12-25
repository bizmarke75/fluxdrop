// @name Hyperdrive Tunnel
// @category 3D
// @accent Plane9 Hexagonal Warp Core
// @decay 0.72

#include "_common.hlsli"

float4 main(PSInput i) : SV_TARGET {
    float2 p = aspectUV(i.uv);
    float t = uTime.x;
    float bt = uTime.z;
    float bass = uBands.x;
    float mid = uBands.y;
    float treb = uBands.z;
    float beat = uBeat.x;

    // Sway camera smoothly through twisting 3D tunnel
    float2 camOff = float2(sin(t * 0.65), cos(t * 0.48)) * (0.14 + bass * 0.08);
    p -= camOff;

    float r = max(length(p), 0.001);
    float a = atan2(p.y, p.x);

    // 6-sided hexagonal tunnel depth projection
    float sides = 6.0;
    float sector = TAU / sides;
    float hexAngle = fmod(abs(a + t * 0.25 + r * 0.35 * sin(t * 0.3)), sector) - sector * 0.5;
    float hexR = r * cos(hexAngle);

    float z = 0.85 / max(hexR, 0.035);
    float zMove = z + bt * 3.8;

    // Tunnel ribs + longitudinal light conduits
    float ribFreq = 1.65;
    float rib = abs(frac(zMove * ribFreq) - 0.5);
    float ribGlow = smoothstep(0.14, 0.0, rib);

    float panelA = abs(frac((a + t * 0.25) / sector) - 0.5);
    float edgeGlow = smoothstep(0.08, 0.0, panelA);

    float sVal = spec(saturate(frac(zMove * 0.12)));
    float depthFade = exp(-z * 0.11);

    float3 cRib = palette(zMove * 0.08 - t * 0.09,
                          float3(0.45, 0.45, 0.55),
                          float3(0.50, 0.48, 0.45),
                          float3(1.0, 1.0, 0.9),
                          float3(0.00, 0.35, 0.72));
    float3 cEdge = hsv2rgb(float3(frac(t * 0.06 + uBeat.w * 0.4), 0.82, 1.0));

    float3 col = float3(0.008, 0.01, 0.024);
    col += ribGlow * cRib * (0.65 + sVal * 1.6 + beat * 1.1) * depthFade;
    col += edgeGlow * cEdge * (0.45 + mid * 0.9) * depthFade;

    // High-speed warp streaks shooting past camera
    float streakCell = floor((a + PI) / TAU * 48.0);
    float rnd = hash21(float2(streakCell, 17.3));
    float streakPos = frac(z * 0.16 + bt * (1.2 + rnd * 1.5) + rnd * 10.0);
    float streak = smoothstep(0.92, 1.0, streakPos) * smoothstep(0.04, 0.35, r);
    col += streak * float3(0.85, 1.15, 1.5) * (0.5 + treb * 1.2) * depthFade;

    // Distant warp core singularity
    col += exp(-r * 6.5) * lerp(cRib, float3(1.2, 1.15, 1.4), 0.6) * (0.5 + bass * 0.9 + beat * 0.8);

    // Light radial zoom motion blur from previous frame
    float2 blurUV = (i.uv - 0.5) * (0.985 - beat * 0.012) + 0.5;
    float3 prev = tPrev.SampleLevel(sLinearClamp, blurUV, 0).rgb;
    col = max(col, prev * 0.62);

    return float4(min(col, 4.0), 1.0);
}

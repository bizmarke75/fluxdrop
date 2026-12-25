// @name Synthwave Horizon
// @category 3D
// @accent Plane9 Outrun Terrain Grid
// @decay 0.60

#include "_common.hlsli"

float4 main(PSInput i) : SV_TARGET {
    float2 p = aspectUV(i.uv);
    // Flip Y so +Y is sky, -Y is ground
    p.y = -p.y;

    float t = uTime.x;
    float bt = uTime.z;
    float bass = uBands.x;
    float mid = uBands.y;
    float treb = uBands.z;
    float beat = uBeat.x;

    float horizon = 0.08 + 0.03 * sin(t * 0.45);
    float3 col = float3(0.01, 0.005, 0.03);

    // Sky gradient + Retro Sliced Neon Sun + Distant Audio Mountain Silhouette
    if (p.y >= horizon) {
        float sy = saturate((p.y - horizon) / 1.15);
        col = lerp(float3(0.28, 0.04, 0.32), float3(0.015, 0.008, 0.05), pow(sy, 0.65));

        // Twinkling 3D sky stars
        float2 starCell = floor((p + float2(t * 0.015, 0.0)) * 55.0);
        float starRnd = hash21(starCell);
        if (starRnd > 0.985) {
            float twinkle = 0.4 + 0.6 * sin(t * 4.0 + starRnd * 99.0);
            col += float3(0.7, 0.85, 1.2) * twinkle * (0.5 + treb * 0.9) * smoothstep(0.05, 0.4, sy);
        }

        // Giant beat-pulsing retro sun
        float2 sunCenter = float2(0.0, horizon + 0.33);
        float sunR = 0.29 + bass * 0.04 + beat * 0.03;
        float dSun = length(p - sunCenter);
        if (dSun < sunR) {
            float sunGrad = saturate((p.y - (sunCenter.y - sunR)) / (2.0 * sunR));
            float3 sunCol = lerp(float3(1.5, 0.12, 0.55), float3(1.55, 0.88, 0.15), sunGrad);
            // Iconic horizontal scanline slices near bottom of sun
            float sliceFreq = 26.0;
            float slice = sin((p.y - horizon) * sliceFreq * PI - t * 3.0);
            float sliceMask = step(-0.2 - sunGrad * 0.95, slice);
            col = lerp(col, sunCol, sliceMask);
        }
        // Sun atmospheric halo
        col += exp(-max(dSun - sunR * 0.8, 0.0) * 5.0) * float3(1.0, 0.18, 0.52) * (0.45 + beat * 0.45);

        // Spectrum-sculpted mountain silhouette on horizon
        float mx = abs(p.x) * 0.55;
        float sVal = spec(saturate(mx * 0.85));
        float mtnH = horizon + (0.03 + sVal * 0.22) * smoothstep(0.10, 0.55, abs(p.x))
                             + 0.04 * noise2(float2(p.x * 4.5, 1.7));
        if (p.y < mtnH) {
            float rim = smoothstep(0.014, 0.0, mtnH - p.y);
            col = float3(0.02, 0.008, 0.04) + rim * float3(0.15, 0.95, 1.45) * (0.8 + treb * 0.9);
        }
    } else {
        // Infinite 3D Perspective Neon Highway & Audio Valley Grid
        float dy = max(horizon - p.y, 0.003);
        float z = 0.42 / dy;
        float x = p.x * z;

        // Valley hills outside highway road
        float roadMask = smoothstep(0.75, 1.8, abs(x));
        float sp = spec(saturate(abs(x) * 0.12));
        float zScroll = z + bt * 2.8;

        // Crisp anti-aliased perspective grid lines
        float gx = abs(frac(x * 0.65 + 0.5) - 0.5) / max(fwidth(x * 0.65), 0.001);
        float gz = abs(frac(zScroll * 0.55) - 0.5) / max(fwidth(zScroll * 0.55), 0.001);
        float grid = 1.0 - min(min(gx, gz), 1.0);
        grid = saturate(grid);

        float fog = exp(-z * 0.085);
        float3 gridCol = lerp(float3(0.08, 0.95, 1.45), float3(1.45, 0.14, 0.88), roadMask);
        // Highway center pulse lines
        float centerGlow = exp(-abs(x) * 3.5) * (0.5 + bass * 0.8);

        col = float3(0.015, 0.006, 0.035);
        col += grid * gridCol * (0.85 + bass * 0.65 + sp * 0.8) * fog;
        col += centerGlow * float3(1.3, 0.25, 0.85) * fog;
        // Horizon neon bloom
        col += exp(-dy * 18.0) * float3(1.25, 0.22, 0.68) * (0.55 + beat * 0.5);
    }

    // Subtle motion-trail persistence so 3D feels ultra-silky
    float3 prev = tPrev.SampleLevel(sLinearClamp, i.uv, 0).rgb;
    col = lerp(col, max(col, prev * 0.55), 0.35);

    return float4(min(col, 4.0), 1.0);
}

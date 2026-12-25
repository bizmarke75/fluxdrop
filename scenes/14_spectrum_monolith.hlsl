// @name Spectrum Monolith
// @category 3D
// @accent Plane9 Reflective Obsidian Pillars
// @decay 0.62

#include "_common.hlsli"

float4 main(PSInput i) : SV_TARGET {
    float2 p = aspectUV(i.uv);
    // +Y up
    p.y = -p.y;

    float t = uTime.x;
    float bt = uTime.z;
    float bass = uBands.x;
    float mid = uBands.y;
    float treb = uBands.z;
    float beat = uBeat.x;

    float floorY = -0.18;
    bool isFloor = (p.y < floorY);

    // Mirror Y for glossy obsidian floor reflection
    float2 ep = p;
    float reflAtten = 1.0;
    if (isFloor) {
        float depth = floorY - p.y;
        ep.y = floorY + depth * 1.15;
        // Subtle floor ripple distortion on bass
        ep.x += sin(depth * 45.0 - bt * 4.0) * 0.008 * (0.4 + bass);
        reflAtten = exp(-depth * 2.8) * 0.58;
    }

    // Background volumetric beat spotlight cones
    float3 col = float3(0.006, 0.008, 0.016);
    float beam1 = exp(-abs(ep.x - sin(t * 0.55) * 0.85 - (ep.y - floorY) * 0.35) * 6.5);
    float beam2 = exp(-abs(ep.x + cos(t * 0.42) * 0.85 + (ep.y - floorY) * 0.35) * 6.5);
    float3 c1 = hsv2rgb(float3(frac(t * 0.04), 0.80, 1.0));
    float3 c2 = hsv2rgb(float3(frac(t * 0.04 + 0.45), 0.80, 1.0));
    col += (beam1 * c1 + beam2 * c2) * (0.14 + beat * 0.28 + bass * 0.18);

    // 32 3D-extruded neon monolith spectrum pillars arranged symmetrically
    float numPillars = 32.0;
    float halfSpan = 1.55;
    float ax = abs(ep.x);
    if (ax < halfSpan) {
        float u = ax / halfSpan;
        float idx = floor(u * numPillars);
        float cellX = frac(u * numPillars);
        float bin = (idx + 0.5) / numPillars;

        float amp = spec(bin * 0.85);
        float h = 0.06 + amp * (0.82 + bass * 0.25) + beat * 0.06 * (1.0 - bin);
        float yRel = ep.y - floorY;

        float pillarMask = smoothstep(0.10, 0.16, cellX) * smoothstep(0.90, 0.84, cellX);
        float inHeight = smoothstep(h + 0.008, h - 0.008, yRel) * step(0.0, yRel);

        // 3D beveled shading across pillar width
        float bevel = 0.55 + 0.45 * sin(cellX * PI);
        float gradY = saturate(yRel / max(h, 0.01));

        float3 pCol = palette(bin * 0.75 + t * 0.06,
                              float3(0.35, 0.42, 0.55),
                              float3(0.55, 0.48, 0.45),
                              float3(1.0, 0.9, 1.0),
                              float3(0.02, 0.32, 0.68));
        float3 litPillar = lerp(pCol * 0.55, pCol * 1.45 + 0.25, pow(gradY, 1.4)) * bevel;

        // Bright neon cap at top of each monolith
        float cap = exp(-abs(yRel - h) * 65.0) * pillarMask;
        // Horizontal LED segments inside each pillar
        float seg = 0.82 + 0.18 * step(0.18, frac(yRel * 24.0));

        col = lerp(col, litPillar * seg, pillarMask * inHeight);
        col += cap * (pCol + float3(0.65, 0.65, 0.75)) * (0.9 + beat * 0.7);
    }

    // Horizon laser bar separating pillars & obsidian reflection floor
    float horizonLine = exp(-abs(p.y - floorY) * 90.0);
    col = col * reflAtten + horizonLine * lerp(c1, float3(1.0, 1.0, 1.0), 0.5) * (0.75 + beat * 0.8);

    // Subtle floor grid perspective sheen
    if (isFloor) {
        float z = 0.3 / max(floorY - p.y, 0.01);
        float gx = abs(frac(p.x * z * 0.8) - 0.5);
        float gz = abs(frac(z * 0.6 + bt * 1.2) - 0.5);
        float gLine = (smoothstep(0.04, 0.0, gx) + smoothstep(0.04, 0.0, gz)) * exp(-z * 0.16);
        col += gLine * c2 * (0.18 + treb * 0.35);
    }

    float3 prev = tPrev.SampleLevel(sLinearClamp, i.uv, 0).rgb;
    col = max(col, prev * 0.48);

    return float4(min(col, 4.0), 1.0);
}

// FluxDrop Native DirectX 11 MilkDrop (.milk) Core Pixel Shader
// Ultra-lightweight single-pass GPU implementation tuned for Intel Iris Xe @ 4K

#include "_common.hlsli"

cbuffer cbMilk : register(b1) {
    float4 mMotion;     // x=zoom, y=rot, z=dx, w=dy
    float4 mCenter;     // x=cx, y=cy, z=sx, w=sy
    float4 mWarp;       // x=warp, y=warpSpeed, z=warpScale, w=decay
    float4 mEcho;       // x=echoZoom, y=echoAlpha, z=echoOrient, w=gammaAdj
    float4 mWaveCol;    // r, g, b, a
    float4 mWaveCfg;    // x=waveMode, y=waveScale, z=waveX, w=waveY
    float4 mFlags;      // x=waveMystery, y=darkenCenter, z=solarize, w=invert
    float4 mBorderO;    // r, g, b, size*alpha
    float4 mBorderI;    // r, g, b, size*alpha
    float4 mShapePos[4];  // x, y, rad, ang
    float4 mShapeCol[4];  // r, g, b, a
    float4 mShapeCol2[4]; // r2, g2, b2, sides
};

float sdPolygon(float2 p, float r, float sides) {
    float n = max(3.0, floor(sides + 0.5));
    float an = PI / n;
    float he = r * cos(an);
    float a = atan2(p.y, p.x);
    float bn = fmod(abs(a), 2.0 * an) - an;
    float2 q = length(p) * float2(cos(bn), abs(sin(bn)));
    q.x -= he;
    q.y -= clamp(q.y, 0.0, r * sin(an));
    return length(q) * sign(q.x);
}

float4 main(PSInput i) : SV_TARGET {
    float2 uv = i.uv;
    float t = uTime.x;
    float aspect = uRes.x * uRes.w;

    // 1. Authentic MilkDrop coordinate transform (center -> scale/zoom -> rotate -> translate -> organic warp)
    float2 c = mCenter.xy;
    float2 rel = uv - c;
    rel.x *= aspect;

    float invZoom = 1.0 / max(mMotion.x, 0.1);
    rel.x /= max(mCenter.z, 0.1);
    rel.y /= max(mCenter.w, 0.1);
    rel *= invZoom;
    rel = mul(rot2(-mMotion.y), rel);
    rel.x /= aspect;

    float2 warpUV = rel + c - float2(mMotion.z, mMotion.w);

    // Organic MilkDrop sinusoidal per-pixel warp
    float wAmt = mWarp.x * 0.0085;
    float wTime = t * mWarp.y * 0.65;
    float wScale = mWarp.z * 3.14159;
    if (wAmt > 0.0001) {
        warpUV.x += wAmt * (sin(wTime * 1.13 + warpUV.y * wScale) + 0.5 * cos(wTime * 0.77 - warpUV.x * wScale * 1.3));
        warpUV.y += wAmt * (cos(wTime * 1.07 + warpUV.x * wScale) + 0.5 * sin(wTime * 0.89 + warpUV.y * wScale * 1.3));
    }

    float3 prev = samplePrevChromatic(warpUV, 0.0022 + uBeat.x * 0.003);
    float3 col = prev * mWarp.w;

    // 2. Classic MilkDrop Video Echo (zoom + flip orientation 0..3)
    if (mEcho.y > 0.005) {
        float2 euv = (uv - 0.5) / max(mEcho.x, 0.2) + 0.5;
        int orient = (int)(mEcho.z + 0.5);
        if (orient == 1 || orient == 3) euv.x = 1.0 - euv.x;
        if (orient == 2 || orient == 3) euv.y = 1.0 - euv.y;
        float3 echoCol = tPrev.SampleLevel(sLinearClamp, euv, 0).rgb;
        col = lerp(col, max(col, echoCol), mEcho.y * 0.65);
    }

    // 3. MilkDrop Custom Shapes (up to 4 shapes per preset)
    for (int s = 0; s < 4; ++s) {
        float rad = mShapePos[s].z;
        if (rad > 0.001 && mShapeCol[s].a > 0.01) {
            float2 sp = uv - mShapePos[s].xy;
            sp.x *= aspect;
            sp = mul(rot2(mShapePos[s].w), sp);
            float d = sdPolygon(sp, rad * 0.55, mShapeCol2[s].w);
            float fill = smoothstep(0.012, -0.012, d);
            float rim = glowLine(d, 0.005, 0.85);
            float grad = saturate(length(sp) / max(rad * 0.55, 0.01));
            float3 sc = lerp(mShapeCol[s].rgb, mShapeCol2[s].rgb, grad);
            col += (fill * 0.45 + rim * 0.85) * sc * mShapeCol[s].a;
        }
    }

    // 4. Authentic 8-Mode MilkDrop Waveform Renderer
    float2 wp = uv - mWaveCfg.zw;
    wp.x *= aspect;
    float r = length(wp);
    float a = atan2(wp.y, wp.x);
    int wMode = (int)(mWaveCfg.x + 0.5);
    float waveScale = mWaveCfg.y;
    float wMyst = mFlags.x;
    float waveGlow = 0.0;

    if (wMode == 0) {
        // Mode 0: Classic Centered Polar Circle Wave
        float u = frac(a / TAU + 0.5 + wMyst * 0.25);
        float targetR = (0.28 + wMyst * 0.12) + wave(u) * 0.18 * waveScale;
        waveGlow = glowLine(r - targetR, 0.0055, 1.1);
    } else if (wMode == 1) {
        // Mode 1: Radial Audio-Blossom / X-Y Spiral
        float u = frac(a / TAU + 0.5);
        float targetR = 0.22 + (0.14 * sin(a * (3.0 + floor(abs(wMyst) * 5.0)) + uTime.z)) + wave(u) * 0.16 * waveScale;
        waveGlow = glowLine(r - targetR, 0.0055, 1.05);
    } else if (wMode == 2 || wMode == 3) {
        // Mode 2/3: Sweeping Twin Oscilloscope Ribbon
        float w1 = wave(uv.x) * 0.28 * waveScale;
        float w2 = wave(1.0 - uv.x) * 0.22 * waveScale;
        waveGlow = glowLine(wp.y - w1, 0.0055, 0.95) + glowLine(wp.y + w2 * (0.5 + 0.5 * wMyst), 0.0045, 0.65);
    } else if (wMode == 4) {
        // Mode 4: Centered Mirrored Spectrum Blade
        float sp = spec(abs(uv.x - 0.5) * 1.85) * 0.42 * waveScale;
        waveGlow = glowLine(abs(wp.y) - sp, 0.005, 1.15);
    } else if (wMode == 5) {
        // Mode 5: Polar Spectrum Corona Ring
        float sp = spec(abs(a) / PI * 0.85) * 0.32 * waveScale;
        float targetR = 0.20 + sp + uBeat.x * 0.06;
        waveGlow = glowLine(r - targetR, 0.0055, 1.15);
    } else if (wMode == 6) {
        // Mode 6: Horizontal Full-Width Waveform Line
        float w1 = wave(uv.x) * 0.34 * waveScale;
        waveGlow = glowLine(wp.y - w1, 0.006, 1.15);
    } else {
        // Mode 7: Dual Parallel Energy Rails
        float w1 = wave(uv.x) * 0.22 * waveScale;
        float offset = 0.18 + uBands.x * 0.10;
        waveGlow = glowLine(wp.y - offset - w1, 0.005, 0.95) + glowLine(wp.y + offset + w1, 0.005, 0.95);
    }

    float3 wRgb = mWaveCol.rgb * (0.85 + 0.45 * uBeat.x);
    col += waveGlow * wRgb * mWaveCol.a;

    // 5. Outer & Inner Borders
    float edgeDist = min(min(uv.x, 1.0 - uv.x), min(uv.y, 1.0 - uv.y));
    if (mBorderO.a > 0.0005 && edgeDist < mBorderO.a * 0.45) {
        col = lerp(col, mBorderO.rgb, 0.65);
    }
    if (mBorderI.a > 0.0005 && edgeDist > mBorderO.a * 0.45 && edgeDist < (mBorderO.a + mBorderI.a) * 0.45) {
        col = lerp(col, mBorderI.rgb, 0.55);
    }

    // 6. Optional MilkDrop post-flags (DarkenCenter, Solarize, Invert)
    if (mFlags.y > 0.5) {
        col *= lerp(0.84, 1.0, smoothstep(0.0, 0.35, length(uv - 0.5)));
    }
    if (mFlags.z > 0.5) {
        col = abs(col - 0.5) * 2.0;
    }
    if (mFlags.w > 0.5) {
        col = saturate(1.0 - col);
    }

    // Subtle gamma lift
    col *= lerp(0.85, 1.12, saturate((mEcho.w - 1.0) * 0.5));
    return float4(min(col, 4.0), 1.0);
}

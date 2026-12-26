// FluxDrop Native DirectX 11 MilkDrop (.milk / .milk2) Core Pixel Shader
// Evaluates MilkDrop warp, video echo, custom shapes, 8 classic wave modes, AND 4 custom waves!

#include "_common.hlsli"

cbuffer cbMilk : register(b1) {
    float4 mMotion;       // x=zoom, y=rot, z=dx, w=dy
    float4 mCenter;       // x=cx, y=cy, z=sx, w=sy
    float4 mWarp;         // x=warp, y=warpSpeed, z=warpScale, w=decay
    float4 mEcho;         // x=echoZoom, y=echoAlpha, z=echoOrient, w=gammaAdj
    float4 mWaveCol;      // r, g, b, a
    float4 mWaveCfg;      // x=waveMode, y=waveScale, z=waveX, w=waveY
    float4 mFlags;        // x=waveMystery, y=darkenCenter, z=solarize, w=invert
    float4 mBorderO;      // r, g, b, size*alpha
    float4 mBorderI;      // r, g, b, size*alpha
    float4 mShapePos[4];  // x, y, rad, ang
    float4 mShapeCol[4];  // r, g, b, a
    float4 mShapeCol2[4]; // r2, g2, b2, sides
    float4 mCWaveCol[4];  // r, g, b, a
    float4 mCWaveCfg[4];  // spectrum(0/1), scaling, phaseOffset, yOffset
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

    // 1. MilkDrop coordinate warp (center -> scale/zoom -> rotate -> translate -> organic warp)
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

    float wAmt = mWarp.x * 0.0075;
    float wTime = t * mWarp.y * 0.65;
    float wScale = mWarp.z * 3.14159;
    if (wAmt > 0.0001) {
        warpUV.x += wAmt * (sin(wTime * 1.13 + warpUV.y * wScale) + 0.5 * cos(wTime * 0.77 - warpUV.x * wScale * 1.3));
        warpUV.y += wAmt * (cos(wTime * 1.07 + warpUV.x * wScale) + 0.5 * sin(wTime * 0.89 + warpUV.y * wScale * 1.3));
    }

    float3 prev = samplePrevChromatic(warpUV, 0.0018 + uBeat.x * 0.0028);
    // Clean decay with subtle noise-floor subtraction so dark areas stay velvety, never muddy
    float3 col = max(prev * mWarp.w - 0.0025, 0.0);

    // 2. Classic MilkDrop Video Echo
    if (mEcho.y > 0.005) {
        float2 euv = (uv - 0.5) / max(mEcho.x, 0.2) + 0.5;
        int orient = (int)(mEcho.z + 0.5);
        if (orient == 1 || orient == 3) euv.x = 1.0 - euv.x;
        if (orient == 2 || orient == 3) euv.y = 1.0 - euv.y;
        float3 echoCol = tPrev.SampleLevel(sLinearClamp, euv, 0).rgb;
        col = lerp(col, max(col, echoCol * 0.85), mEcho.y * 0.55);
    }

    // 3. MilkDrop Custom Shapes (driven by shape_N_per_frame equations)
    for (int s = 0; s < 4; ++s) {
        float rad = mShapePos[s].z;
        if (rad > 0.002 && mShapeCol[s].a > 0.01) {
            float2 sp = uv - mShapePos[s].xy;
            sp.x *= aspect;
            sp = mul(rot2(mShapePos[s].w), sp);
            float d = sdPolygon(sp, rad * 0.52, mShapeCol2[s].w);
            float fill = smoothstep(0.012, -0.012, d);
            float rim = glowLine(d, 0.0045, 0.75);
            float grad = saturate(length(sp) / max(rad * 0.52, 0.01));
            float3 sc = lerp(mShapeCol[s].rgb, mShapeCol2[s].rgb, grad);
            col += (fill * 0.32 + rim * 0.72) * sc * mShapeCol[s].a;
        }
    }

    // 4. Main MilkDrop Waveform (8 classic modes)
    float2 wp = uv - mWaveCfg.zw;
    wp.x *= aspect;
    float r = length(wp);
    float a = atan2(wp.y, wp.x);
    int wMode = (int)(mWaveCfg.x + 0.5);
    float waveScale = mWaveCfg.y;
    float wMyst = mFlags.x;

    if (mWaveCol.a > 0.01) {
        float waveGlow = 0.0;
        if (wMode == 0) {
            float u = frac(a / TAU + 0.5 + wMyst * 0.25);
            float targetR = (0.26 + wMyst * 0.10 + uBands.x * 0.06) + wave(u) * 0.19 * waveScale;
            waveGlow = glowLine(r - targetR, 0.0048, 0.95);
        } else if (wMode == 1) {
            float u = frac(a / TAU + 0.5);
            float targetR = 0.21 + (0.12 * sin(a * (3.0 + floor(abs(wMyst) * 5.0)) + uTime.z)) + wave(u) * 0.17 * waveScale;
            waveGlow = glowLine(r - targetR, 0.0048, 0.92);
        } else if (wMode == 2 || wMode == 3) {
            float w1 = wave(uv.x) * 0.28 * waveScale;
            float w2 = wave(1.0 - uv.x) * 0.22 * waveScale;
            waveGlow = glowLine(wp.y - w1, 0.0048, 0.85) + glowLine(wp.y + w2 * (0.5 + 0.5 * wMyst), 0.004, 0.55);
        } else if (wMode == 4) {
            float sp = spec(abs(uv.x - 0.5) * 1.85) * 0.42 * waveScale;
            waveGlow = glowLine(abs(wp.y) - sp, 0.0045, 0.98);
        } else if (wMode == 5) {
            float sp = spec(abs(a) / PI * 0.85) * 0.34 * waveScale;
            float targetR = 0.18 + sp + uBeat.x * 0.07;
            waveGlow = glowLine(r - targetR, 0.0048, 0.98);
        } else if (wMode == 6) {
            float w1 = wave(uv.x) * 0.34 * waveScale;
            waveGlow = glowLine(wp.y - w1, 0.0052, 0.98);
        } else {
            float w1 = wave(uv.x) * 0.22 * waveScale;
            float offset = 0.16 + uBands.x * 0.11;
            waveGlow = glowLine(wp.y - offset - w1, 0.0045, 0.85) + glowLine(wp.y + offset + w1, 0.0045, 0.85);
        }
        float3 wRgb = mWaveCol.rgb * (0.78 + 0.55 * uBeat.x + 0.25 * uBands.x);
        col += waveGlow * wRgb * mWaveCol.a;
    }

    // 5. MilkDrop 2/3 Custom Waves (wavecode_0..3) — brings MilkDrop2077 / Royal Mashup presets to life!
    for (int cw = 0; cw < 4; ++cw) {
        if (mCWaveCol[cw].a > 0.01) {
            float isSpec = mCWaveCfg[cw].x;
            float sc = mCWaveCfg[cw].y;
            float ph = mCWaveCfg[cw].z;
            float yOff = mCWaveCfg[cw].w;
            float glow = 0.0;
            if (isSpec > 0.5) {
                float u = frac(abs(a) / PI * 0.85 + ph);
                float targetR = 0.22 + (float)cw * 0.06 + spec(u) * 0.26 * sc;
                glow = glowLine(r - targetR, 0.0042, 0.88);
            } else {
                float wVal = wave(frac(uv.x + ph)) * 0.26 * sc;
                glow = glowLine((wp.y - yOff) - wVal, 0.0042, 0.82);
            }
            col += glow * mCWaveCol[cw].rgb * mCWaveCol[cw].a * (0.8 + uBeat.x * 0.5);
        }
    }

    // 6. Outer & Inner Borders
    float edgeDist = min(min(uv.x, 1.0 - uv.x), min(uv.y, 1.0 - uv.y));
    if (mBorderO.a > 0.0005 && edgeDist < mBorderO.a * 0.40) {
        col = lerp(col, mBorderO.rgb, 0.55);
    }
    if (mBorderI.a > 0.0005 && edgeDist > mBorderO.a * 0.40 && edgeDist < (mBorderO.a + mBorderI.a) * 0.40) {
        col = lerp(col, mBorderI.rgb, 0.48);
    }

    // 7. Post-flags & Soft Energy Ceiling (prevents busy blown-out white soup!)
    if (mFlags.y > 0.5) col *= lerp(0.84, 1.0, smoothstep(0.0, 0.35, length(uv - 0.5)));
    if (mFlags.z > 0.5) col = abs(col - 0.5) * 2.0;
    if (mFlags.w > 0.5) col = saturate(1.0 - col);

    // Gentle soft knee keeps colors rich and crisp on 4K TV
    col = col / (1.0 + col * 0.22);
    return float4(min(col, 3.2), 1.0);
}

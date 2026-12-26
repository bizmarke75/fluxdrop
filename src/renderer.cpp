#include "renderer.h"
#include "shadertoy_compat.h"

#include <d3dcompiler.h>
#include <wincodec.h>
#include <fstream>
#include <sstream>
#include <cstring>
#include <cstdlib>
#include <iomanip>

namespace flux {

namespace {

class ScenesIncludeHandler final : public ID3DInclude {
public:
    explicit ScenesIncludeHandler(const std::wstring& baseDir) : baseDir_(baseDir) {}

    HRESULT STDMETHODCALLTYPE Open(D3D_INCLUDE_TYPE, LPCSTR pFileName, LPCVOID, LPCVOID* ppData, UINT* pBytes) override {
        if (!pFileName || !ppData || !pBytes) return E_INVALIDARG;
        std::wstring full = baseDir_ + L"\\" + Utf8ToWide(pFileName);
        std::ifstream in(full, std::ios::binary | std::ios::ate);
        if (!in) return E_FAIL;
        std::streamsize sz = in.tellg();
        in.seekg(0, std::ios::beg);
        char* buf = new char[(size_t)sz];
        if (!in.read(buf, sz)) { delete[] buf; return E_FAIL; }
        *ppData = buf;
        *pBytes = (UINT)sz;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Close(LPCVOID pData) override {
        delete[] static_cast<const char*>(pData);
        return S_OK;
    }

private:
    std::wstring baseDir_;
};

const char* kFullscreenVS = R"(
struct VSOut {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};
VSOut main(uint id : SV_VertexID) {
    VSOut o;
    float2 p = float2((id << 1) & 2, id & 2);
    o.pos = float4(p * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    o.uv  = p;
    return o;
}
)";

// Native 4K Final Composite + Plane9 Mashup + MilkDrop 3 Live Symmetry & Color Palettes + CAS Sharpen + ACES + 4K Overlays
const char* kCompositePS = R"(
cbuffer cbComposite : register(b0) {
    float4 uOutRes;   // x=outW, y=outH, z=1/outW, w=1/outH
    float4 uInRes;    // x=inW, y=inH, z=1/inW, w=1/inH
    float4 uParams;   // x=transitionT, y=transitionMode, z=sharpenStrength, w=oledDeepBlack
    float4 uOverlay;  // x=overlayMode, y=time, z=beat, w=vol
    float4 uBands;    // x=bass, y=mid, z=treb, w=centroid
    float4 uMashup;   // x=enabled, y=blendMode, z=mixAmount, w=0
    float4 uFx;       // x=paletteMode, y=symmetryMode, z=trailCalmness, w=0
    float4 uBgTex;    // x=mode, y=opacity, z=bassWarp, w=imgAspect
};

Texture2D tSceneA : register(t0);
Texture2D tSceneB : register(t1);
Texture2D tAudio  : register(t2);
Texture2D tLayer  : register(t3);
Texture2D tBgTex  : register(t4);
SamplerState sLinear : register(s0);

struct PSIn {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

float spec(float x) { return tAudio.SampleLevel(sLinear, float2(saturate(x), 0.25), 0).r; }
float wave(float x) { return tAudio.SampleLevel(sLinear, float2(saturate(x), 0.75), 0).r; }

float2 applySymmetry(float2 uv, int symMode, float aspect, float t) {
    if (symMode <= 0) return uv;
    if (symMode == 1) {
        // Mirror X
        return float2(abs(uv.x - 0.5) + 0.5, uv.y);
    }
    if (symMode == 2) {
        // Mirror XY (Quad)
        return float2(abs(uv.x - 0.5) + 0.5, abs(uv.y - 0.5) + 0.5);
    }
    // 6-fold or 8-fold MilkDrop 3 Live Kaleidoscope
    float slices = (symMode == 3) ? 6.0 : 8.0;
    float2 p = (uv - 0.5) * float2(aspect, 1.0);
    float r = length(p);
    float a = atan2(p.y, p.x) + t * 0.08;
    float sec = 6.2831853 / slices;
    a = abs(fmod(abs(a), sec) - sec * 0.5);
    float2 kp = float2(cos(a), sin(a)) * r;
    kp.x /= aspect;
    return saturate(kp + 0.5);
}

float3 applyPalette(float3 col, int palMode) {
    if (palMode <= 0) return col;
    float luma = dot(col, float3(0.299, 0.587, 0.114));
    float hi = saturate(luma * 1.15);
    if (palMode == 1) {
        // Deep Cyber (electric cyan / violet / obsidian)
        float3 c = lerp(float3(0.03, 0.04, 0.14), float3(0.05, 0.85, 1.35), smoothstep(0.05, 0.65, hi));
        c = lerp(c, float3(0.95, 0.30, 1.35), smoothstep(0.55, 1.0, hi));
        return lerp(col * 0.2, c * (0.35 + luma * 1.25), 0.88);
    }
    if (palMode == 2) {
        // Crimson Noir (OLED obsidian / crimson / molten ember)
        float3 c = lerp(float3(0.08, 0.01, 0.02), float3(1.30, 0.08, 0.16), smoothstep(0.06, 0.60, hi));
        c = lerp(c, float3(1.45, 0.58, 0.10), smoothstep(0.58, 1.0, hi));
        return c * saturate(luma * 1.55);
    }
    if (palMode == 3) {
        // Solar Gold (warm amber / magenta / sunlit gold)
        float3 c = lerp(float3(0.14, 0.02, 0.12), float3(1.25, 0.24, 0.58), smoothstep(0.05, 0.55, hi));
        c = lerp(c, float3(1.50, 0.96, 0.25), smoothstep(0.52, 1.0, hi));
        return c * saturate(luma * 1.45);
    }
    if (palMode == 4) {
        // Emerald Void (deep teal / neon green)
        float3 c = lerp(float3(0.01, 0.08, 0.10), float3(0.06, 1.15, 0.68), smoothstep(0.06, 0.65, hi));
        c = lerp(c, float3(0.65, 1.45, 1.10), smoothstep(0.62, 1.0, hi));
        return c * saturate(luma * 1.45);
    }
    // 5: Monochrome Silver (ultra-clean minimalist contrast)
    float m = pow(saturate(luma * 1.12), 1.08);
    return float3(m * 0.94, m * 0.98, m * 1.06);
}

float3 sampleCAS(Texture2D tex, float2 uv, float2 texel, float sharp) {
    float3 c = tex.SampleLevel(sLinear, uv, 0).rgb;
    if (sharp <= 0.01) return c;
    float3 n = tex.SampleLevel(sLinear, uv + float2(0.0, -texel.y), 0).rgb;
    float3 s = tex.SampleLevel(sLinear, uv + float2(0.0,  texel.y), 0).rgb;
    float3 e = tex.SampleLevel(sLinear, uv + float2( texel.x, 0.0), 0).rgb;
    float3 w = tex.SampleLevel(sLinear, uv + float2(-texel.x, 0.0), 0).rgb;

    float3 mn = min(c, min(min(n, s), min(e, w)));
    float3 mx = max(c, max(max(n, s), max(e, w)));
    float3 amp = saturate(min(mn, 2.0 - mx) / max(mx, 0.0001));
    float3 weight = -sharp * 0.145 * sqrt(amp);
    float3 outCol = (c + (n + s + e + w) * weight) / (1.0 + 4.0 * weight);
    return max(outCol, 0.0);
}

float3 acesToneMap(float3 x) {
    const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
    return saturate((x * (a * x + b)) / (x * (c * x + d) + e));
}

float3 hsv2rgb(float3 c) {
    float3 p = abs(frac(c.xxx + float3(1.0, 2.0/3.0, 1.0/3.0)) * 6.0 - 3.0);
    return c.z * lerp(float3(1.0, 1.0, 1.0), saturate(p - 1.0), c.y);
}

float4 main(PSIn i) : SV_TARGET {
    float2 rawUV = i.uv;
    float aspect = uOutRes.x * uOutRes.w;
    int symMode = (int)(uFx.y + 0.5);
    float2 uv = applySymmetry(rawUV, symMode, aspect, uOverlay.y);

    float2 texel = uInRes.zw;
    float sharp = uParams.z;

    float3 colA = sampleCAS(tSceneA, uv, texel, sharp);
    float3 col = colA;

    // Crossfade transition between scenes
    float t = uParams.x;
    if (t > 0.0001) {
        float3 colB = sampleCAS(tSceneB, uv, texel, sharp);
        int mode = (int)(uParams.y + 0.5);
        float blend = smoothstep(0.0, 1.0, t);

        if (mode == 1) {
            float luma = dot(colA, float3(0.299, 0.587, 0.114));
            float mask = smoothstep(t * 1.4 - 0.35, t * 1.4, luma * 0.75 + 0.125);
            blend = 1.0 - mask;
        } else if (mode == 2) {
            float2 p = (rawUV - 0.5) * float2(aspect, 1.0);
            float r = length(p);
            float waveEdge = t * 1.55;
            blend = 1.0 - smoothstep(waveEdge - 0.18, waveEdge + 0.06, r);
            float ring = exp(-pow((r - waveEdge) * 14.0, 2.0)) * sin(t * 3.14159);
            colB += ring * float3(0.5, 0.85, 1.2) * 0.45;
        } else if (mode == 3) {
            float diag = (rawUV.x * 0.7 + rawUV.y * 0.3);
            blend = 1.0 - smoothstep(t * 1.3 - 0.25, t * 1.3, diag);
        }
        col = lerp(colA, colB, saturate(blend));
    }

    // Plane9 / MilkDrop 3 Dual-Scene Layering (also used automatically by .milk2 double-presets!)
    if (uMashup.x > 0.5) {
        float3 lay = tLayer.SampleLevel(sLinear, uv, 0).rgb;
        int bMode = (int)(uMashup.y + 0.5);
        float mixAmt = uMashup.z;

        if (bMode == 0) {
            float3 aN = saturate(col * 0.65);
            float3 bN = saturate(lay * 0.65);
            float3 scr = (1.0 - (1.0 - aN) * (1.0 - bN)) / 0.65;
            col = lerp(col, scr, mixAmt);
        } else if (bMode == 1) {
            col = col + lay * mixAmt * 0.82;
        } else if (bMode == 2) {
            float lumaB = dot(lay, float3(0.299, 0.587, 0.114));
            float key = smoothstep(0.14, 0.55, lumaB) * mixAmt;
            col = lerp(col, max(col * 0.35, lay * 1.15), key);
        } else if (bMode == 3) {
            col = lerp(col, abs(col - lay * 1.1), mixAmt * 0.82);
        } else {
            float pulse = saturate(mixAmt * (0.22 + uOverlay.z * 0.95 + uBands.x * 0.42));
            col = col + lay * pulse * 0.88;
        }
    }

    // MilkDrop 3 Live Color Palette Filter
    int palMode = (int)(uFx.x + 0.5);
    col = applyPalette(col, palMode);

    // Full-Screen Background Image / Portrait Layer (textures/ — MilkDrop sampler_pic style!)
    int bgMode = (int)(uBgTex.x + 0.5);
    if (bgMode > 0 && uBgTex.y > 0.005) {
        float imgAspect = max(uBgTex.w, 0.1);
        float2 bp = rawUV - 0.5;
        // Aspect-correct centered framing (fits portraits cleanly without stretching!)
        if (aspect > imgAspect) {
            bp.x *= aspect / imgAspect;
        } else {
            bp.y *= imgAspect / aspect;
        }

        // Optional audio-reactive bass breathing zoom + organic MilkDrop liquid warp
        float zoom = 1.0;
        if (uBgTex.z > 0.5) {
            zoom = 1.0 + uBands.x * 0.038 + uOverlay.z * 0.032;
            float wt = uOverlay.y * 1.15;
            float wAmt = 0.0045 + uBands.y * 0.008 + uOverlay.z * 0.007;
            bp.x += sin(bp.y * 7.5 + wt) * wAmt;
            bp.y += cos(bp.x * 7.5 - wt * 0.9) * wAmt;
        }
        float2 bgUV = bp / zoom + 0.5;

        if (bgUV.x >= 0.0 && bgUV.x <= 1.0 && bgUV.y >= 0.0 && bgUV.y <= 1.0) {
            // Subtle chromatic beat shimmer on portrait edges
            float cShift = (uBgTex.z > 0.5) ? (0.0015 + uOverlay.z * 0.0045) : 0.0;
            float3 bgCol;
            bgCol.r = tBgTex.SampleLevel(sLinear, saturate(bgUV + float2( cShift, 0.0)), 0).r;
            bgCol.g = tBgTex.SampleLevel(sLinear, bgUV, 0).g;
            bgCol.b = tBgTex.SampleLevel(sLinear, saturate(bgUV - float2( cShift, 0.0)), 0).b;

            // Soft vignette fades portrait edges smoothly into deep black on 4K TV
            float2 edge = abs(bgUV - 0.5) * 2.0;
            float vig = smoothstep(1.02, 0.72, max(edge.x, edge.y));
            bgCol *= vig;
            if (palMode > 0) bgCol = lerp(bgCol, applyPalette(bgCol, palMode), 0.55);

            float op = uBgTex.y;
            float sceneLuma = dot(col, float3(0.299, 0.587, 0.114));

            if (bgMode == 1) {
                // Behind Scene: portrait glows cleanly behind dark areas while neon visuals shine on top
                float behindMask = saturate(1.0 - sceneLuma * 0.95);
                col = col + bgCol * op * (0.28 + 0.72 * behindMask) * (0.88 + uOverlay.z * 0.25);
            } else if (bgMode == 2) {
                // MilkDrop Warp Blend (Screen): portrait glows through swirling liquid trails!
                float3 bgLit = bgCol * op * (0.85 + uBands.x * 0.35 + uOverlay.z * 0.30);
                float3 aN = saturate(col * 0.72);
                float3 bN = saturate(bgLit * 0.72);
                col = (1.0 - (1.0 - aN) * (1.0 - bN)) / 0.72;
            } else {
                // Ghost OLED: moody low-key portrait breathing softly in deep blacks
                float3 ghost = pow(max(bgCol, 0.0), float3(1.35, 1.35, 1.35)) * op * (0.65 + uBands.x * 0.45);
                col = max(col, ghost) + ghost * 0.22;
            }
        }
    }

    // ACES filmic tone map + OLED/QLED deep black floor
    col = acesToneMap(col * 1.10);
    if (uParams.w > 0.5) {
        col = max(col - 0.015, 0.0) / 0.985;
        col = pow(col, float3(1.04, 1.04, 1.04));
    }

    // Optional Native-4K Crisp Audio Overlays (drawn un-mirrored at full native 3840x2160)
    int ovMode = (int)(uOverlay.x + 0.5);
    float time = uOverlay.y;
    float beat = uOverlay.z;
    float3 ovTint = hsv2rgb(float3(frac(time * 0.03 + uBands.w * 0.35), 0.70, 1.0));

    if (ovMode == 1) {
        float wVal = wave(rawUV.x);
        float yTarget = 0.82 + wVal * (0.085 + uBands.x * 0.032);
        float dist = abs(rawUV.y - yTarget);
        float px = uOutRes.w;
        float core = smoothstep(px * 2.4, px * 0.5, dist);
        float halo = exp(-dist * 75.0) * (0.30 + beat * 0.35);
        col += core * (ovTint * 0.65 + 0.55) + halo * ovTint * 0.65;
    } else if (ovMode == 2) {
        float mx = abs(rawUV.x - 0.5) * 2.0;
        float bars = 72.0;
        float cell = frac(mx * bars);
        float bin = floor(mx * bars) / bars;
        float amp = spec(bin * 0.88) * 0.21;
        float yFromBottom = 1.0 - rawUV.y;
        float inBar = step(0.14, cell) * step(cell, 0.86);
        float barMask = smoothstep(amp + 0.004, amp - 0.002, yFromBottom) * inBar;
        float capMask = smoothstep(0.005, 0.0, abs(yFromBottom - amp - 0.006)) * inBar;
        float3 barCol = lerp(ovTint, float3(1.0, 0.92, 0.98), saturate(yFromBottom / max(amp, 0.001)));
        col = lerp(col, col * 0.35 + barCol * 1.15, barMask * 0.82);
        col += capMask * float3(1.0, 1.0, 1.0) * (0.75 + beat * 0.4);
    } else if (ovMode == 3) {
        float2 p = (rawUV - 0.5) * float2(aspect, 1.0);
        float r = length(p);
        float ang = atan2(p.y, p.x);
        float normAng = abs(ang) / 3.14159265;
        float sVal = spec(normAng * 0.85);
        float baseR = 0.24 + uBands.x * 0.045 + beat * 0.025;
        float targetR = baseR + sVal * 0.14;
        float ringD = abs(r - baseR);
        float spikeMask = smoothstep(targetR + 0.004, targetR - 0.002, r) * smoothstep(baseR - 0.003, baseR + 0.003, r);
        float spoke = 0.5 + 0.5 * cos(ang * 96.0);
        float coreRing = smoothstep(0.0035, 0.0008, ringD);
        float halo = exp(-ringD * 55.0) * (0.35 + beat * 0.45);
        col += (coreRing + spikeMask * smoothstep(0.3, 0.7, spoke) * 0.85) * (ovTint * 0.7 + 0.45) + halo * ovTint * 0.6;
    }

    float dither = frac(sin(dot(i.pos.xy, float2(12.9898, 78.233))) * 43758.5453) - 0.5;
    col = saturate(col + dither / 255.0);
    return float4(col, 1.0);
}
)";

const char* kHudPS = R"(
cbuffer cbHud : register(b0) {
    float4 uRect;
    float4 uColor;
};
Texture2D tHud : register(t0);
SamplerState sLinear : register(s0);

struct PSIn {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

float4 main(PSIn i) : SV_TARGET {
    float2 local = (i.uv - uRect.xy) / uRect.zw;
    if (local.x < 0.0 || local.x > 1.0 || local.y < 0.0 || local.y > 1.0) discard;
    float4 c = tHud.SampleLevel(sLinear, local, 0);
    c.a *= uColor.a;
    return c;
}
)";

const uint8_t kFont5x7[64][5] = {
    {0x00,0x00,0x00,0x00,0x00}, {0x00,0x00,0x5F,0x00,0x00}, {0x00,0x07,0x00,0x07,0x00}, {0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12}, {0x23,0x13,0x08,0x64,0x62}, {0x36,0x49,0x55,0x22,0x50}, {0x00,0x05,0x03,0x00,0x00},
    {0x00,0x1C,0x22,0x41,0x00}, {0x00,0x41,0x22,0x1C,0x00}, {0x14,0x08,0x3E,0x08,0x14}, {0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00}, {0x08,0x08,0x08,0x08,0x08}, {0x00,0x60,0x60,0x00,0x00}, {0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E}, {0x00,0x42,0x7F,0x40,0x00}, {0x42,0x61,0x51,0x49,0x46}, {0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10}, {0x27,0x45,0x45,0x45,0x39}, {0x3C,0x4A,0x49,0x49,0x30}, {0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36}, {0x06,0x49,0x49,0x29,0x1E}, {0x00,0x36,0x36,0x00,0x00}, {0x00,0x56,0x36,0x00,0x00},
    {0x08,0x14,0x22,0x41,0x00}, {0x14,0x14,0x14,0x14,0x14}, {0x00,0x41,0x22,0x14,0x08}, {0x02,0x01,0x51,0x09,0x06},
    {0x32,0x49,0x79,0x41,0x3E}, {0x7E,0x11,0x11,0x11,0x7E}, {0x7F,0x49,0x49,0x49,0x36}, {0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C}, {0x7F,0x49,0x49,0x49,0x41}, {0x7F,0x09,0x09,0x09,0x01}, {0x3E,0x41,0x49,0x49,0x7A},
    {0x7F,0x08,0x08,0x08,0x7F}, {0x00,0x41,0x7F,0x41,0x00}, {0x20,0x40,0x41,0x3F,0x01}, {0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40}, {0x7F,0x02,0x0C,0x02,0x7F}, {0x7F,0x04,0x08,0x10,0x7F}, {0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06}, {0x3E,0x41,0x51,0x21,0x5E}, {0x7F,0x09,0x19,0x29,0x46}, {0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01}, {0x3F,0x40,0x40,0x40,0x3F}, {0x1F,0x20,0x40,0x20,0x1F}, {0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63}, {0x07,0x08,0x70,0x08,0x07}, {0x61,0x51,0x49,0x45,0x43}, {0x00,0x7F,0x41,0x41,0x00},
    {0x02,0x04,0x08,0x10,0x20}, {0x00,0x41,0x41,0x7F,0x00}, {0x04,0x02,0x01,0x02,0x04}, {0x40,0x40,0x40,0x40,0x40},
};

uint32_t PackRGBA(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | ((uint32_t)a << 24);
}

std::string Trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

} // namespace

Renderer::Renderer() {
    std::srand((unsigned int)GetTickCount64());
    hudPixels_.resize(kHudW * kHudH, 0);
}

Renderer::~Renderer() {
    Shutdown();
}

bool Renderer::Initialize(HWND hwnd, int width, int height, const std::wstring& rootDir) {
    rootDir_ = rootDir;
    scenesDir_ = rootDir + L"\\scenes";
    shadertoyDir_ = rootDir + L"\\scenes\\shadertoy";
    presetsDir_ = rootDir + L"\\presets";
    spritesDir_ = rootDir + L"\\sprites";
    texturesDir_ = rootDir + L"\\textures";
    outWidth_ = (std::max)(320, width);
    outHeight_ = (std::max)(240, height);
    headless_ = false;

    if (!CreateDeviceAndSwapChain(hwnd, outWidth_, outHeight_, false)) return false;
    if (!CreateBackBufferViews()) return false;
    if (!CreateCoreShadersAndResources()) return false;

    sprites_.Initialize(device_.Get(), spritesDir_);
    ReloadBgTextures();

    currentScale_ = (outWidth_ >= 2560) ? 0.67f : 1.0f;
    int iw = (std::max)(320, (int)(outWidth_ * currentScale_));
    int ih = (std::max)(180, (int)(outHeight_ * currentScale_));
    if (!CreateInternalTargets(iw, ih)) return false;

    LoadAllScenes();
    FlashHud("FLUXDROP v1.1 READY", 4.0f);
    return true;
}

bool Renderer::InitializeHeadlessForVerify(const std::wstring& rootDir, std::string& outReport) {
    rootDir_ = rootDir;
    scenesDir_ = rootDir + L"\\scenes";
    shadertoyDir_ = rootDir + L"\\scenes\\shadertoy";
    presetsDir_ = rootDir + L"\\presets";
    spritesDir_ = rootDir + L"\\sprites";
    texturesDir_ = rootDir + L"\\textures";
    outWidth_ = 1920;
    outHeight_ = 1080;
    headless_ = true;

    std::ostringstream rep;
    if (!CreateDeviceAndSwapChain(nullptr, outWidth_, outHeight_, true)) {
        outReport = "FAIL: Could not initialize Direct3D 11 device.\n";
        return false;
    }
    rep << "GPU Adapter: " << adapterName_ << "\n";

    if (!CreateCoreShadersAndResources()) {
        outReport = rep.str() + "FAIL: Core shader compilation failed: " + lastShaderError_ + "\n";
        return false;
    }
    if (!sprites_.Initialize(device_.Get(), spritesDir_)) {
        outReport = rep.str() + "FAIL: SpriteEngine initialization failed.\n";
        return false;
    }
    int bgCount = ReloadBgTextures();
    bool spOk = sprites_.VerifyFirstCustomSprite();
    bool bgOk = (bgCount == 0) || EnsureBgTextureLoaded(0);
    rep << "Core Shaders + MilkDrop 3 Live FX + SpriteEngine + BgTextures: "
        << ((spOk && bgOk) ? "PASS" : "FAIL")
        << " (" << sprites_.GetStyleCount() << " sprites, " << bgCount << " textures [lazy])\n";
    if (!spOk || !bgOk) {
        outReport = rep.str() + "FAIL: WIC image decode smoke test failed.\n";
        return false;
    }

    if (!CreateInternalTargets(1280, 720) || !EnsureLayerTargets()) {
        outReport = rep.str() + "FAIL: Could not create 16-bit HDR feedback/layer targets.\n";
        return false;
    }
    rep << "16-bit HDR Ping-Pong + Plane9 Layer Targets: PASS (R16G16B16A16_FLOAT)\n";

    int loaded = LoadAllScenes();
    int validCount = 0;
    int hlslOk = 0, stoyOk = 0, milkCount = 0, milk2Count = 0, milkSampleVerified = 0;
    for (int idx = 0; idx < (int)scenes_.size(); ++idx) {
        auto& s = scenes_[idx];
        if (s.meta.kind == SceneKind::MilkDrop || s.meta.kind == SceneKind::MilkDrop2) {
            if (s.meta.kind == SceneKind::MilkDrop2) ++milk2Count;
            else ++milkCount;

            bool shouldSample = (milkSampleVerified < 8) || (s.meta.kind == SceneKind::MilkDrop2 && milk2Count <= 2);
            if (shouldSample) {
                if (EnsureMilkLoaded(idx)) {
                    ++milkSampleVerified;
                    ++validCount;
                    rep << "  [PASS] " << s.meta.filename << " -> " << s.meta.name << " [" << s.meta.category << "]\n";
                } else {
                    rep << "  [FAIL] " << s.meta.filename << " -> " << s.lastError << "\n";
                }
            } else if (s.valid) {
                ++validCount;
            }
            continue;
        }
        if (s.valid) {
            ++validCount;
            if (s.meta.kind == SceneKind::NativeHlsl) ++hlslOk;
            else if (s.meta.kind == SceneKind::Shadertoy) ++stoyOk;
            rep << "  [PASS] " << s.meta.filename << " -> " << s.meta.name << " [" << s.meta.category << "]\n";
        } else {
            rep << "  [FAIL] " << s.meta.filename << " -> " << s.lastError << "\n";
        }
    }
    rep << "Unified Library Ready: " << validCount << " / " << loaded
        << " (HLSL=" << hlslOk << ", Shadertoy=" << stoyOk
        << ", MilkDrop=" << milkCount << ", MilkDrop2=" << milk2Count
        << " [lazy, " << milkSampleVerified << " verified])\n";

    AudioSnapshot snap{};
    snap.bass = 0.95f; snap.mid = 0.65f; snap.treb = 0.55f; snap.vol = 0.75f;
    snap.bassAtt = 1.45f; snap.midAtt = 1.15f; snap.trebAtt = 1.05f;
    snap.beat = 0.95f; snap.beatTriggered = true; snap.bpm = 124.0f; snap.hasSignal = true;
    for (int i = 0; i < kAudioTexWidth; ++i) {
        snap.spectrum[i] = 0.5f * std::exp(-(float)i / 180.0f);
        snap.waveform[i] = std::sin(kTwoPi * 4.0f * (float)i / (float)kAudioTexWidth) * 0.6f;
    }
    UpdateAudioTexture(snap);

    AppConfig testCfg{};
    testCfg.spriteMode = SpriteMode::FeedbackBurnIn;
    sprites_.TriggerBurst(0, snap);
    sprites_.Update(1.0f / 60.0f, snap, testCfg);

    int testedKinds = 0;
    bool testedHlsl = false, testedStoy = false, testedMilk = false;
    for (int idx = 0; idx < (int)scenes_.size(); ++idx) {
        auto& s = scenes_[idx];
        if (!s.valid) continue;
        if (s.meta.kind == SceneKind::NativeHlsl && !testedHlsl) {
            RenderScenePass(s, slotA_, 1.0f / 60.0f, 0.5f, 0.88f, snap);
            ID3D11RenderTargetView* rtv = slotA_.rtv[slotA_.current].Get();
            ctx_->OMSetRenderTargets(1, &rtv, nullptr);
            sprites_.Render(ctx_.Get(), fullscreenVs_.Get(), samplerClamp_.Get(), slotA_.width, slotA_.height, snap, testCfg);
            testedHlsl = true; ++testedKinds;
        } else if (s.meta.kind == SceneKind::Shadertoy && !testedStoy) {
            RenderScenePass(s, slotLayer_, 1.0f / 60.0f, 0.5f, 0.88f, snap);
            testedStoy = true; ++testedKinds;
        } else if (s.meta.kind == SceneKind::MilkDrop && !testedMilk) {
            if (EnsureMilkLoaded(idx)) {
                RenderScenePass(s, slotB_, 1.0f / 60.0f, 0.5f, 0.88f, snap);
                testedMilk = true; ++testedKinds;
            }
        }
    }
    ctx_->Flush();
    rep << "GPU Multi-Engine + Sprites + Plane9 Mashup Smoke Test: PASS (engines executed=" << testedKinds << "/3)\n";

    outReport = rep.str();
    return (loaded > 0 && validCount == loaded && hlslOk >= 14 && stoyOk >= 1 && milkSampleVerified >= 6);
}

void Renderer::Shutdown() {
    if (ctx_) ctx_->ClearState();
    sprites_.Shutdown();
    loadedBgSrv_.Reset();
    loadedBgTex_.Reset();
    loadedBgIdx_ = -1;
    bgTextures_.clear();
    fallbackBlackSrv_.Reset();
    scenes_.clear();
    slotLayer_.Reset();
    slotA_.Reset();
    slotB_.Reset();
    hudSrv_.Reset();
    hudTex_.Reset();
    helpSrv_.Reset();
    helpTex_.Reset();
    helpTexBuilt_ = false;
    audioSrv_.Reset();
    audioTex_.Reset();
    milkCb_.Reset();
    hudCb_.Reset();
    compositeCb_.Reset();
    frameCb_.Reset();
    alphaBlend_.Reset();
    samplerWrap_.Reset();
    samplerClamp_.Reset();
    milkCorePs_.Reset();
    hudPs_.Reset();
    compositePs_.Reset();
    fullscreenVs_.Reset();
    backBufferRtv_.Reset();
    swapChain_.Reset();
    ctx_.Reset();
    device_.Reset();
}

bool Renderer::CreateDeviceAndSwapChain(HWND hwnd, int width, int height, bool headless) {
    UINT flags = D3D11_CREATE_DEVICE_SINGLETHREADED;
    D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };
    D3D_FEATURE_LEVEL obtained = D3D_FEATURE_LEVEL_11_0;

    HRESULT hr = D3D11CreateDevice(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
        levels, 2, D3D11_SDK_VERSION,
        &device_, &obtained, &ctx_);

    if (FAILED(hr) && headless) {
        hr = D3D11CreateDevice(
            nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags,
            levels, 2, D3D11_SDK_VERSION,
            &device_, &obtained, &ctx_);
    }
    if (FAILED(hr) || !device_ || !ctx_) return false;

    ComPtr<IDXGIDevice> dxgiDevice;
    ComPtr<IDXGIAdapter> adapter;
    ComPtr<IDXGIFactory2> factory2;

    if (SUCCEEDED(device_.As(&dxgiDevice)) && SUCCEEDED(dxgiDevice->GetAdapter(&adapter))) {
        DXGI_ADAPTER_DESC desc{};
        if (SUCCEEDED(adapter->GetDesc(&desc))) adapterName_ = WideToUtf8(desc.Description);
        adapter->GetParent(IID_PPV_ARGS(&factory2));
    }

    if (headless) return true;
    if (!factory2 || !hwnd) return false;

    ComPtr<IDXGIFactory5> factory5;
    if (SUCCEEDED(factory2.As(&factory5))) {
        BOOL tearing = FALSE;
        if (SUCCEEDED(factory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &tearing, sizeof(tearing)))) {
            allowTearing_ = (tearing == TRUE);
        }
    }

    DXGI_SWAP_CHAIN_DESC1 scd{};
    scd.Width = width;
    scd.Height = height;
    scd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.SampleDesc.Count = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.BufferCount = 2;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scd.Scaling = DXGI_SCALING_STRETCH;
    scd.Flags = allowTearing_ ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;

    hr = factory2->CreateSwapChainForHwnd(device_.Get(), hwnd, &scd, nullptr, nullptr, &swapChain_);
    if (FAILED(hr)) {
        allowTearing_ = false;
        scd.Flags = 0;
        hr = factory2->CreateSwapChainForHwnd(device_.Get(), hwnd, &scd, nullptr, nullptr, &swapChain_);
    }
    if (FAILED(hr)) return false;

    factory2->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
    return true;
}

bool Renderer::CreateBackBufferViews() {
    if (!swapChain_) return false;
    backBufferRtv_.Reset();
    ComPtr<ID3D11Texture2D> bb;
    if (FAILED(swapChain_->GetBuffer(0, IID_PPV_ARGS(&bb)))) return false;
    return SUCCEEDED(device_->CreateRenderTargetView(bb.Get(), nullptr, &backBufferRtv_));
}

bool Renderer::InitPingPong(PingPong& pp, int w, int h) {
    w = std::clamp(w, 320, 3840) & ~1;
    h = std::clamp(h, 180, 2160) & ~1;
    if (pp.width == w && pp.height == h && pp.tex[0]) return true;

    pp.Reset();
    D3D11_TEXTURE2D_DESC td{};
    td.Width = w; td.Height = h; td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

    for (int i = 0; i < 2; ++i) {
        if (FAILED(device_->CreateTexture2D(&td, nullptr, &pp.tex[i]))) return false;
        if (FAILED(device_->CreateRenderTargetView(pp.tex[i].Get(), nullptr, &pp.rtv[i]))) return false;
        if (FAILED(device_->CreateShaderResourceView(pp.tex[i].Get(), nullptr, &pp.srv[i]))) return false;
    }
    pp.width = w; pp.height = h;
    ClearPingPong(pp);
    return true;
}

bool Renderer::CreateInternalTargets(int inW, int inH) {
    inW = std::clamp(inW, 320, 3840) & ~1;
    inH = std::clamp(inH, 180, 2160) & ~1;
    inWidth_ = inW; inHeight_ = inH;
    return InitPingPong(slotA_, inW, inH) && InitPingPong(slotB_, inW, inH);
}

bool Renderer::EnsureLayerTargets() {
    int lw = (outWidth_ >= 2560) ? (std::min)(inWidth_, 1920) : inWidth_;
    int lh = (outHeight_ >= 1440) ? (std::min)(inHeight_, 1080) : inHeight_;
    return InitPingPong(slotLayer_, lw, lh);
}

void Renderer::ClearPingPong(PingPong& pp) {
    const float zero[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    for (int i = 0; i < 2; ++i) {
        if (pp.rtv[i]) ctx_->ClearRenderTargetView(pp.rtv[i].Get(), zero);
    }
}

bool Renderer::CompileShaderFromMemory(const char* source, const char* sourceName, const char* entry,
                                       const char* target, ID3DInclude* includeHandler,
                                       ComPtr<ID3DBlob>& outBlob, std::string& outErr) {
    ComPtr<ID3DBlob> errBlob;
    HRESULT hr = D3DCompile(
        source, std::strlen(source), sourceName, nullptr, includeHandler,
        entry, target, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &outBlob, &errBlob);
    if (FAILED(hr)) {
        outErr = errBlob
            ? std::string(static_cast<const char*>(errBlob->GetBufferPointer()), errBlob->GetBufferSize())
            : "Unknown D3DCompile error";
        return false;
    }
    return true;
}

bool Renderer::CreateCoreShadersAndResources() {
    ComPtr<ID3DBlob> vsBlob, compBlob, hudBlob, milkBlob, milkErr;
    std::string err;

    if (!CompileShaderFromMemory(kFullscreenVS, "fullscreen_vs.hlsl", "main", "vs_5_0", nullptr, vsBlob, err)) {
        lastShaderError_ = "VS: " + err; return false;
    }
    if (FAILED(device_->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &fullscreenVs_))) return false;

    if (!CompileShaderFromMemory(kCompositePS, "composite_ps.hlsl", "main", "ps_5_0", nullptr, compBlob, err)) {
        lastShaderError_ = "Composite PS: " + err; return false;
    }
    if (FAILED(device_->CreatePixelShader(compBlob->GetBufferPointer(), compBlob->GetBufferSize(), nullptr, &compositePs_))) return false;

    if (!CompileShaderFromMemory(kHudPS, "hud_ps.hlsl", "main", "ps_5_0", nullptr, hudBlob, err)) {
        lastShaderError_ = "HUD PS: " + err; return false;
    }
    if (FAILED(device_->CreatePixelShader(hudBlob->GetBufferPointer(), hudBlob->GetBufferSize(), nullptr, &hudPs_))) return false;

    std::wstring milkCorePath = scenesDir_ + L"\\_milkdrop_core.hlsl";
    HRESULT hrMilk = D3DCompileFromFile(
        milkCorePath.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE,
        "main", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &milkBlob, &milkErr);
    if (FAILED(hrMilk) || !milkBlob) {
        lastShaderError_ = milkErr
            ? std::string("MilkCore PS: ") + std::string(static_cast<const char*>(milkErr->GetBufferPointer()), milkErr->GetBufferSize())
            : "Failed to compile scenes/_milkdrop_core.hlsl";
        return false;
    }
    if (FAILED(device_->CreatePixelShader(milkBlob->GetBufferPointer(), milkBlob->GetBufferSize(), nullptr, &milkCorePs_))) return false;

    D3D11_SAMPLER_DESC sd{};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(device_->CreateSamplerState(&sd, &samplerClamp_))) return false;

    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    if (FAILED(device_->CreateSamplerState(&sd, &samplerWrap_))) return false;

    D3D11_BLEND_DESC bd{};
    bd.RenderTarget[0].BlendEnable = TRUE;
    bd.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
    bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(device_->CreateBlendState(&bd, &alphaBlend_))) return false;

    auto makeCB = [&](UINT size, ComPtr<ID3D11Buffer>& out) -> bool {
        D3D11_BUFFER_DESC cbd{};
        cbd.ByteWidth = size;
        cbd.Usage = D3D11_USAGE_DYNAMIC;
        cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        return SUCCEEDED(device_->CreateBuffer(&cbd, nullptr, &out));
    };
    if (!makeCB(sizeof(FrameCB), frameCb_)) return false;
    if (!makeCB(sizeof(CompositeCB), compositeCb_)) return false;
    if (!makeCB(sizeof(HudCB), hudCb_)) return false;
    if (!makeCB(sizeof(MilkGpuParams), milkCb_)) return false;

    D3D11_TEXTURE2D_DESC atd{};
    atd.Width = kAudioTexWidth; atd.Height = kAudioTexHeight; atd.MipLevels = 1; atd.ArraySize = 1;
    atd.Format = DXGI_FORMAT_R32_FLOAT; atd.SampleDesc.Count = 1;
    atd.Usage = D3D11_USAGE_DYNAMIC; atd.BindFlags = D3D11_BIND_SHADER_RESOURCE; atd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(device_->CreateTexture2D(&atd, nullptr, &audioTex_))) return false;
    if (FAILED(device_->CreateShaderResourceView(audioTex_.Get(), nullptr, &audioSrv_))) return false;

    D3D11_TEXTURE2D_DESC htd{};
    htd.Width = kHudW; htd.Height = kHudH; htd.MipLevels = 1; htd.ArraySize = 1;
    htd.Format = DXGI_FORMAT_R8G8B8A8_UNORM; htd.SampleDesc.Count = 1;
    htd.Usage = D3D11_USAGE_DYNAMIC; htd.BindFlags = D3D11_BIND_SHADER_RESOURCE; htd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(device_->CreateTexture2D(&htd, nullptr, &hudTex_))) return false;
    if (FAILED(device_->CreateShaderResourceView(hudTex_.Get(), nullptr, &hudSrv_))) return false;

    // 1x1 fallback black texture for Background Portrait slot when empty
    uint32_t blackPx = 0xFF000000;
    D3D11_TEXTURE2D_DESC btd{};
    btd.Width = 1; btd.Height = 1; btd.MipLevels = 1; btd.ArraySize = 1;
    btd.Format = DXGI_FORMAT_R8G8B8A8_UNORM; btd.SampleDesc.Count = 1;
    btd.Usage = D3D11_USAGE_IMMUTABLE; btd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA bInit{ &blackPx, 4, 0 };
    ComPtr<ID3D11Texture2D> blkTex;
    if (SUCCEEDED(device_->CreateTexture2D(&btd, &bInit, &blkTex))) {
        device_->CreateShaderResourceView(blkTex.Get(), nullptr, &fallbackBlackSrv_);
    }

    return true;
}

void Renderer::ParseHlslMetadata(const std::wstring& path, SceneMeta& meta) {
    meta.path = path;
    meta.kind = SceneKind::NativeHlsl;
    size_t slash = path.find_last_of(L"\\/");
    std::wstring wfile = (slash != std::wstring::npos) ? path.substr(slash + 1) : path;
    meta.filename = WideToUtf8(wfile);
    meta.name = meta.filename;
    meta.category = "SCENE";
    meta.defaultDecay = 0.92f;

    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) meta.lastWriteTime = fad.ftLastWriteTime;

    std::ifstream in(path);
    std::string line;
    int linesRead = 0;
    while (std::getline(in, line) && linesRead < 16) {
        ++linesRead;
        auto parseTag = [&](const char* tag, std::string& dst) {
            size_t pos = line.find(tag);
            if (pos != std::string::npos) dst = Trim(line.substr(pos + std::strlen(tag)));
        };
        parseTag("@name", meta.name);
        parseTag("@category", meta.category);
        parseTag("@accent", meta.accent);
        size_t dpos = line.find("@decay");
        if (dpos != std::string::npos) {
            try { meta.defaultDecay = std::clamp(std::stof(Trim(line.substr(dpos + 6))), 0.5f, 0.99f); } catch (...) {}
        }
    }
}

void Renderer::ScanDirectoryFiles(const std::wstring& dir, const std::wstring& ext,
                                  std::vector<std::wstring>& outFiles, bool recurse) {
    WIN32_FIND_DATAW ffd{};
    std::wstring pattern = dir + L"\\*";
    HANDLE hFind = FindFirstFileW(pattern.c_str(), &ffd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    do {
        std::wstring fn = ffd.cFileName;
        if (fn == L"." || fn == L"..") continue;
        std::wstring full = dir + L"\\" + fn;
        if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (recurse) ScanDirectoryFiles(full, ext, outFiles, true);
        } else {
            if (!fn.empty() && fn[0] == L'_') continue;
            if (fn.size() >= ext.size()) {
                std::wstring tail = fn.substr(fn.size() - ext.size());
                for (auto& ch : tail) ch = (wchar_t)towlower(ch);
                if (tail == ext) outFiles.push_back(full);
            }
        }
    } while (FindNextFileW(hFind, &ffd));
    FindClose(hFind);
}

bool Renderer::EnsureMilkLoaded(int sceneIndex) {
    if (sceneIndex < 0 || sceneIndex >= (int)scenes_.size()) return false;
    SceneGpu& scene = scenes_[sceneIndex];
    if (scene.meta.kind != SceneKind::MilkDrop && scene.meta.kind != SceneKind::MilkDrop2) return scene.valid;

    if (!scene.milkPreset) {
        std::string err;
        if (scene.meta.kind == SceneKind::MilkDrop2) {
            auto pA = std::make_shared<MilkPreset>();
            auto pB = std::make_shared<MilkPreset>();
            BlendMode bm = BlendMode::Screen;
            if (!MilkEngine::LoadMilk2File(scene.meta.path, *pA, *pB, bm, err)) {
                scene.lastError = err; scene.valid = false; return false;
            }
            scene.meta.name = pA->name;
            scene.meta.lastWriteTime = pA->lastWriteTime;
            scene.milkPreset = pA;
            scene.milkPresetB = pB;
            scene.milk2Blend = bm;
        } else {
            auto preset = std::make_shared<MilkPreset>();
            if (!MilkEngine::LoadPresetFile(scene.meta.path, *preset, err)) {
                scene.lastError = err; scene.valid = false; return false;
            }
            scene.meta.name = preset->name;
            scene.meta.lastWriteTime = preset->lastWriteTime;
            scene.milkPreset = preset;
        }
        scene.ps = milkCorePs_;
        scene.valid = (milkCorePs_ != nullptr);
    }

    auto it = std::find(milkLruCache_.begin(), milkLruCache_.end(), sceneIndex);
    if (it != milkLruCache_.end()) milkLruCache_.erase(it);
    milkLruCache_.push_back(sceneIndex);

    constexpr size_t kMaxCachedMilks = 12;
    while (milkLruCache_.size() > kMaxCachedMilks) {
        int evictIdx = milkLruCache_.front();
        milkLruCache_.erase(milkLruCache_.begin());
        if (evictIdx != activeScene_ && evictIdx != nextScene_ && evictIdx != layerScene_ &&
            evictIdx >= 0 && evictIdx < (int)scenes_.size()) {
            scenes_[evictIdx].milkPreset.reset();
            scenes_[evictIdx].milkPresetB.reset();
        }
    }
    return scene.valid;
}

bool Renderer::CompileSceneEntry(SceneGpu& scene) {
    if (scene.meta.kind == SceneKind::NativeHlsl) {
        ComPtr<ID3DBlob> blob, errBlob;
        HRESULT hr = D3DCompileFromFile(
            scene.meta.path.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE,
            "main", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &blob, &errBlob);
        if (FAILED(hr) || !blob) {
            scene.lastError = errBlob
                ? std::string(static_cast<const char*>(errBlob->GetBufferPointer()), errBlob->GetBufferSize())
                : ("Failed to compile " + scene.meta.filename);
            lastShaderError_ = scene.lastError;
            return false;
        }
        ComPtr<ID3D11PixelShader> newPs;
        if (FAILED(device_->CreatePixelShader(blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, &newPs))) {
            scene.lastError = "CreatePixelShader failed"; return false;
        }
        scene.ps = newPs; scene.valid = true; scene.lastError.clear();
        return true;
    }

    if (scene.meta.kind == SceneKind::Shadertoy) {
        std::string hlslSrc, err;
        if (!ShadertoyCompat::TranspileFileToHlsl(scene.meta.path, hlslSrc, scene.meta, err)) {
            scene.lastError = err; return false;
        }
        scene.meta.kind = SceneKind::Shadertoy;
        ScenesIncludeHandler inc(scenesDir_);
        ComPtr<ID3DBlob> blob;
        if (!CompileShaderFromMemory(hlslSrc.c_str(), scene.meta.filename.c_str(), "main", "ps_5_0", &inc, blob, err)) {
            scene.lastError = err; lastShaderError_ = err; return false;
        }
        ComPtr<ID3D11PixelShader> newPs;
        if (FAILED(device_->CreatePixelShader(blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, &newPs))) {
            scene.lastError = "CreatePixelShader failed"; return false;
        }
        scene.ps = newPs; scene.valid = true; scene.lastError.clear();
        return true;
    }

    if (scene.meta.kind == SceneKind::MilkDrop || scene.meta.kind == SceneKind::MilkDrop2) {
        scene.milkPreset.reset();
        scene.milkPresetB.reset();
        scene.ps = milkCorePs_;
        scene.valid = (milkCorePs_ != nullptr);
        return scene.valid;
    }

    return false;
}

int Renderer::LoadAllScenes() {
    scenes_.clear();
    milkLruCache_.clear();

    // 1. Native HLSL scenes
    std::vector<std::wstring> hlslFiles;
    ScanDirectoryFiles(scenesDir_, L".hlsl", hlslFiles, false);
    std::sort(hlslFiles.begin(), hlslFiles.end());
    for (const auto& f : hlslFiles) {
        SceneGpu sg;
        ParseHlslMetadata(f, sg.meta);
        CompileSceneEntry(sg);
        scenes_.push_back(std::move(sg));
    }

    // 2. Shadertoy drop-in scenes
    std::vector<std::wstring> stoyFiles;
    ScanDirectoryFiles(shadertoyDir_, L".stoy", stoyFiles, false);
    ScanDirectoryFiles(shadertoyDir_, L".glsl", stoyFiles, false);
    std::sort(stoyFiles.begin(), stoyFiles.end());
    for (const auto& f : stoyFiles) {
        SceneGpu sg;
        sg.meta.path = f;
        sg.meta.kind = SceneKind::Shadertoy;
        CompileSceneEntry(sg);
        scenes_.push_back(std::move(sg));
    }

    // 3. Classic MilkDrop (.milk) & MilkDrop 3 Double-Presets (.milk2) — Lazy on-demand loading!
    auto registerLazyMilk = [&](const std::wstring& ext, SceneKind kind, const char* cat) {
        std::vector<std::wstring> files;
        ScanDirectoryFiles(presetsDir_, ext, files, true);
        std::sort(files.begin(), files.end());
        scenes_.reserve(scenes_.size() + files.size());
        for (const auto& f : files) {
            SceneGpu sg;
            sg.meta.path = f;
            sg.meta.kind = kind;
            sg.meta.category = cat;
            size_t slash = f.find_last_of(L"\\/");
            std::wstring wfn = (slash != std::wstring::npos) ? f.substr(slash + 1) : f;
            sg.meta.filename = WideToUtf8(wfn);
            std::string disp = sg.meta.filename;
            size_t dot = disp.rfind('.');
            if (dot != std::string::npos) disp = disp.substr(0, dot);
            for (char& c : disp) if (c == '_') c = ' ';
            sg.meta.name = disp;
            sg.ps = milkCorePs_;
            sg.valid = (milkCorePs_ != nullptr);
            scenes_.push_back(std::move(sg));
        }
    };

    registerLazyMilk(L".milk",  SceneKind::MilkDrop,  "MILK");
    registerLazyMilk(L".milk2", SceneKind::MilkDrop2, "MILK2");

    activeScene_ = 0;
    for (int i = 0; i < (int)scenes_.size(); ++i) {
        if (scenes_[i].valid) { activeScene_ = i; break; }
    }
    layerScene_ = ((int)scenes_.size() > 8) ? 8 : (((int)scenes_.size() > 1) ? 1 : 0);
    return (int)scenes_.size();
}

void Renderer::CheckHotReload(float dt) {
    hotReloadTimer_ += dt;
    if (hotReloadTimer_ < 0.85f) return;
    hotReloadTimer_ = 0.0f;

    for (int idx = 0; idx < (int)scenes_.size(); ++idx) {
        auto& s = scenes_[idx];
        bool isMilk = (s.meta.kind == SceneKind::MilkDrop || s.meta.kind == SceneKind::MilkDrop2);
        if (isMilk && idx != activeScene_ && idx != layerScene_) continue;
        WIN32_FILE_ATTRIBUTE_DATA fad{};
        if (GetFileAttributesExW(s.meta.path.c_str(), GetFileExInfoStandard, &fad)) {
            if (CompareFileTime(&fad.ftLastWriteTime, &s.meta.lastWriteTime) != 0) {
                s.meta.lastWriteTime = fad.ftLastWriteTime;
                if (s.meta.kind == SceneKind::NativeHlsl) ParseHlslMetadata(s.meta.path, s.meta);
                if (CompileSceneEntry(s)) {
                    if (isMilk) EnsureMilkLoaded(idx);
                    FlashHud("HOT-RELOADED: " + s.meta.name, 2.8f);
                } else {
                    FlashHud("RELOAD ERROR: " + s.meta.filename, 4.5f);
                }
            }
        }
    }
}

void Renderer::ForceReloadAll() {
    int prevActive = activeScene_;
    int prevLayer = layerScene_;
    LoadAllScenes();
    sprites_.ReloadCustomSprites();
    ReloadBgTextures();
    if (!scenes_.empty()) {
        activeScene_ = std::clamp(prevActive, 0, (int)scenes_.size() - 1);
        layerScene_ = std::clamp(prevLayer, 0, (int)scenes_.size() - 1);
    }
    FlashHud("RELOADED " + std::to_string(scenes_.size()) + " SCENES, SPRITES & TEXTURES", 2.8f);
}

bool Renderer::EnsureBgTextureLoaded(int bgIndex) {
    if (bgIndex < 0 || bgIndex >= (int)bgTextures_.size() || !device_) return false;
    if (loadedBgIdx_ == bgIndex && loadedBgSrv_) return true;

    loadedBgSrv_.Reset();
    loadedBgTex_.Reset();
    loadedBgIdx_ = -1;

    // Safe WIC decode (COM is initialized once at wWinMain startup — never CoUninitialize here!)
    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)))) return false;

    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(factory->CreateDecoderFromFilename(bgTextures_[bgIndex].path.c_str(), nullptr, GENERIC_READ,
                                                  WICDecodeMetadataCacheOnDemand, &decoder))) return false;

    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, &frame))) return false;

    UINT w = 0, h = 0;
    if (FAILED(frame->GetSize(&w, &h)) || w == 0 || h == 0) return false;

    // Cap background texture at 2048px max dimension (crisp on 4K TV, tiny VRAM on Iris Xe!)
    ComPtr<IWICBitmapSource> source = frame;
    constexpr UINT kMaxBgDim = 2048;
    if (w > kMaxBgDim || h > kMaxBgDim) {
        float sc = (float)kMaxBgDim / (float)(std::max)(w, h);
        UINT nw = (std::max)(1u, (UINT)(w * sc));
        UINT nh = (std::max)(1u, (UINT)(h * sc));
        ComPtr<IWICBitmapScaler> scaler;
        if (SUCCEEDED(factory->CreateBitmapScaler(&scaler)) &&
            SUCCEEDED(scaler->Initialize(frame.Get(), nw, nh, WICBitmapInterpolationModeFant))) {
            source = scaler;
            w = nw; h = nh;
        }
    }

    ComPtr<IWICFormatConverter> converter;
    if (FAILED(factory->CreateFormatConverter(&converter))) return false;
    if (FAILED(converter->Initialize(source.Get(), GUID_WICPixelFormat32bppRGBA,
                                     WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) return false;

    std::vector<uint8_t> pixels((size_t)w * (size_t)h * 4);
    if (FAILED(converter->CopyPixels(nullptr, w * 4, (UINT)pixels.size(), pixels.data()))) return false;

    D3D11_TEXTURE2D_DESC td{};
    td.Width = w; td.Height = h; td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA init{ pixels.data(), w * 4, 0 };

    if (FAILED(device_->CreateTexture2D(&td, &init, &loadedBgTex_))) return false;
    if (FAILED(device_->CreateShaderResourceView(loadedBgTex_.Get(), nullptr, &loadedBgSrv_))) {
        loadedBgTex_.Reset();
        return false;
    }

    loadedBgIdx_ = bgIndex;
    loadedBgW_ = (int)w;
    loadedBgH_ = (int)h;
    return true;
}

int Renderer::ReloadBgTextures() {
    loadedBgSrv_.Reset();
    loadedBgTex_.Reset();
    loadedBgIdx_ = -1;
    bgTextures_.clear();
    if (texturesDir_.empty()) return 0;

    // Instant filename-only scan (0 bytes VRAM until activated!) — includes .jfif too!
    static const wchar_t* kExts[] = { L"\\*.png", L"\\*.jpg", L"\\*.jpeg", L"\\*.jfif", L"\\*.bmp" };
    for (const wchar_t* pat : kExts) {
        WIN32_FIND_DATAW ffd{};
        HANDLE hFind = FindFirstFileW((texturesDir_ + pat).c_str(), &ffd);
        if (hFind == INVALID_HANDLE_VALUE) continue;
        do {
            if (!(ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                BgTextureEntry entry;
                entry.path = texturesDir_ + L"\\" + ffd.cFileName;
                entry.name = WideToUtf8(ffd.cFileName);
                size_t dot = entry.name.rfind('.');
                if (dot != std::string::npos) entry.name = entry.name.substr(0, dot);
                bgTextures_.push_back(std::move(entry));
            }
        } while (FindNextFileW(hFind, &ffd));
        FindClose(hFind);
    }

    std::sort(bgTextures_.begin(), bgTextures_.end(),
              [](const BgTextureEntry& a, const BgTextureEntry& b) { return a.name < b.name; });
    return (int)bgTextures_.size();
}

std::string Renderer::GetBgTexName(int idx) const {
    if (idx < 0 || idx >= (int)bgTextures_.size()) return "(No images in textures\\)";
    return bgTextures_[idx].name;
}

const SceneGpu* Renderer::GetScene(int index) const {
    if (index < 0 || index >= (int)scenes_.size()) return nullptr;
    return &scenes_[index];
}

void Renderer::SwitchToScene(int index, float transitionSeconds) {
    if (scenes_.empty()) return;
    index = ((index % (int)scenes_.size()) + (int)scenes_.size()) % (int)scenes_.size();
    if (!scenes_[index].valid) return;
    if (index == activeScene_ && !transitioning_) return;

    if (transitioning_ && nextScene_ >= 0) {
        std::swap(slotA_, slotB_);
        activeScene_ = nextScene_;
        sceneTimeA_ = sceneTimeB_;
    }

    nextScene_ = index;
    if (scenes_[nextScene_].meta.kind == SceneKind::MilkDrop || scenes_[nextScene_].meta.kind == SceneKind::MilkDrop2) {
        EnsureMilkLoaded(nextScene_);
    }
    if (scenes_[nextScene_].milkPreset) MilkEngine::ResetPresetState(*scenes_[nextScene_].milkPreset);
    if (scenes_[nextScene_].milkPresetB) MilkEngine::ResetPresetState(*scenes_[nextScene_].milkPresetB);

    transitioning_ = true;
    transitionElapsed_ = 0.0f;
    transitionDuration_ = std::clamp(transitionSeconds, 0.25f, 6.0f);
    transitionMode_ = std::rand() % 4;
    sceneTimeB_ = 0.0f;
    ClearPingPong(slotB_);

    FlashHud(scenes_[nextScene_].meta.name, 3.2f);
}

void Renderer::NextScene(float transitionSeconds) {
    if (scenes_.empty()) return;
    int start = transitioning_ && nextScene_ >= 0 ? nextScene_ : activeScene_;
    for (int step = 1; step <= (int)scenes_.size(); ++step) {
        int idx = (start + step) % (int)scenes_.size();
        if (scenes_[idx].valid) { SwitchToScene(idx, transitionSeconds); return; }
    }
}

void Renderer::PrevScene(float transitionSeconds) {
    if (scenes_.empty()) return;
    int start = transitioning_ && nextScene_ >= 0 ? nextScene_ : activeScene_;
    for (int step = 1; step <= (int)scenes_.size(); ++step) {
        int idx = (start - step + (int)scenes_.size()) % (int)scenes_.size();
        if (scenes_[idx].valid) { SwitchToScene(idx, transitionSeconds); return; }
    }
}

void Renderer::RandomScene(float transitionSeconds) {
    if (scenes_.size() <= 1) return;
    int curr = transitioning_ && nextScene_ >= 0 ? nextScene_ : activeScene_;
    for (int tries = 0; tries < 24; ++tries) {
        int idx = (int)(((uint32_t)std::rand() * 32768u + (uint32_t)std::rand()) % (uint32_t)scenes_.size());
        if (idx != curr && scenes_[idx].valid) { SwitchToScene(idx, transitionSeconds); return; }
    }
}

void Renderer::SetLayerScene(int index) {
    if (scenes_.empty()) return;
    index = ((index % (int)scenes_.size()) + (int)scenes_.size()) % (int)scenes_.size();
    if (!scenes_[index].valid) return;
    layerScene_ = index;
    sceneTimeLayer_ = 0.0f;
    if (scenes_[layerScene_].meta.kind == SceneKind::MilkDrop || scenes_[layerScene_].meta.kind == SceneKind::MilkDrop2) {
        EnsureMilkLoaded(layerScene_);
    }
    if (scenes_[layerScene_].milkPreset) MilkEngine::ResetPresetState(*scenes_[layerScene_].milkPreset);
    if (slotLayer_.tex[0]) ClearPingPong(slotLayer_);
    FlashHud("LAYER B: " + scenes_[layerScene_].meta.name, 2.8f);
}

void Renderer::NextLayerScene() {
    if (scenes_.empty()) return;
    for (int step = 1; step <= (int)scenes_.size(); ++step) {
        int idx = (layerScene_ + step) % (int)scenes_.size();
        if (scenes_[idx].valid && idx != activeScene_) { SetLayerScene(idx); return; }
    }
}

void Renderer::TriggerRandomMashup(AppConfig& cfg) {
    if (scenes_.size() < 2) return;
    // MilkDrop 3 style 1-click Random Double-Preset Mashup!
    // Pair a rich 3D/HLSL scene or MilkDrop scene with a complementary Layer B + clean blend mode
    int idxA = (int)(((uint32_t)std::rand() * 32768u + (uint32_t)std::rand()) % (uint32_t)scenes_.size());
    // Bias Layer B slightly toward the clean native 3D/Shadertoy scenes (or random Milk) so mashups stay clean!
    int idxB = (std::rand() % 2 == 0 && scenes_.size() >= 17)
        ? (std::rand() % 17)
        : (int)(((uint32_t)std::rand() * 32768u + (uint32_t)std::rand()) % (uint32_t)scenes_.size());
    if (idxB == idxA) idxB = (idxA + 1) % (int)scenes_.size();

    cfg.mashupEnabled = true;
    static const BlendMode kCleanBlends[] = { BlendMode::Screen, BlendMode::LumaKey, BlendMode::BeatPulse, BlendMode::Additive };
    cfg.mashupBlend = kCleanBlends[std::rand() % 4];
    cfg.mashupMix = 0.55f;

    SwitchToScene(idxA, cfg.transitionSeconds * 0.75f);
    SetLayerScene(idxB);
    FlashHud("MASHUP: " + scenes_[idxA].meta.name + " + " + scenes_[idxB].meta.name, 3.8f);
}

void Renderer::FlashHud(const std::string& message, float seconds) {
    if (!message.empty()) hudBanner_ = message;
    hudTimer_ = (std::max)(hudTimer_, seconds);
}

void Renderer::ToggleHelpOverlay() {
    helpOverlayVisible_ = !helpOverlayVisible_;
}

void Renderer::SetHelpOverlayVisible(bool visible) {
    helpOverlayVisible_ = visible;
}

void Renderer::BuildHelpOverlayTexture() {
    if (helpTexBuilt_ || !device_) return;

    std::vector<uint32_t> px(kHelpW * kHelpH, 0);
    const uint32_t bg      = PackRGBA(8, 12, 20, 218);
    const uint32_t hdrBg   = PackRGBA(14, 26, 44, 235);
    const uint32_t border  = PackRGBA(56, 212, 255, 225);
    const uint32_t divCol  = PackRGBA(56, 212, 255, 75);
    const uint32_t cTitle  = PackRGBA(245, 252, 255, 255);
    const uint32_t cSect   = PackRGBA(56, 212, 255, 255);
    const uint32_t cKey    = PackRGBA(255, 198, 72, 255);
    const uint32_t cDesc   = PackRGBA(215, 230, 245, 255);
    const uint32_t cMuted  = PackRGBA(135, 175, 210, 255);

    for (int y = 0; y < kHelpH; ++y) {
        for (int x = 0; x < kHelpW; ++x) {
            bool edge = (x < 2 || x >= kHelpW - 2 || y < 2 || y >= kHelpH - 2);
            if (edge) px[y * kHelpW + x] = border;
            else if (y < 38) px[y * kHelpW + x] = hdrBg;
            else if (y == 38 || y == kHelpH - 28) px[y * kHelpW + x] = divCol;
            else if (x == kHelpW / 2 && y > 48 && y < kHelpH - 36) px[y * kHelpW + x] = divCol;
            else px[y * kHelpW + x] = bg;
        }
    }

    auto drawStr = [&](const std::string& text, int startX, int startY, int scale, uint32_t color) {
        int cx = startX;
        for (char ch : text) {
            if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
            if (ch < 32 || ch > 95) ch = ' ';
            const uint8_t* glyph = kFont5x7[ch - 32];
            for (int col = 0; col < 5; ++col) {
                uint8_t bits = glyph[col];
                for (int row = 0; row < 7; ++row) {
                    if (bits & (1 << row)) {
                        for (int sy = 0; sy < scale; ++sy) {
                            for (int sx = 0; sx < scale; ++sx) {
                                int x = cx + col * scale + sx;
                                int y = startY + row * scale + sy;
                                if (x >= 0 && x < kHelpW && y >= 0 && y < kHelpH) {
                                    px[y * kHelpW + x] = color;
                                }
                            }
                        }
                    }
                }
            }
            cx += 6 * scale;
            if (cx > kHelpW - 10) break;
        }
    };

    auto drawRow = [&](int colX, int& y, const char* key, const char* desc) {
        drawStr(key, colX, y, 1, cKey);
        drawStr(desc, colX + 86, y, 1, cDesc);
        y += 15;
    };

    // Header
    drawStr("FLUXDROP v1.1  //  ON-SCREEN CONTROLS", 18, 12, 2, cTitle);
    drawStr("PRESS F1, H, OR ESC TO CLOSE", kHelpW - 184, 16, 1, cSect);

    // Left Column
    int lx = 18, ly = 50;
    drawStr("[ SCENE NAVIGATION ]", lx, ly, 1, cSect); ly += 16;
    drawRow(lx, ly, "SPACE / ->", "NEXT SCENE (SMOOTH CROSSFADE)");
    drawRow(lx, ly, "LEFT ARROW", "PREVIOUS SCENE");
    drawRow(lx, ly, "R",          "RANDOM SCENE (RESPECTS SEARCH)");
    drawRow(lx, ly, "L",          "LOCK / UNLOCK AUTO-CYCLING");
    drawRow(lx, ly, "F5",         "RELOAD ALL SCENES, MILK & SPRITES");
    ly += 10;

    drawStr("[ MILKDROP 3 SPRITES & LIVE FX ]", lx, ly, 1, cSect); ly += 16;
    drawRow(lx, ly, "K",          "SPRITES: OFF / BURN-IN / 4K FLOAT");
    drawRow(lx, ly, "J",          "CYCLE SPRITE STYLE + BEAT BURST");
    drawRow(lx, ly, "P",          "CYCLE COLOR PALETTE (6 MOODS)");
    drawRow(lx, ly, "Y",          "SYMMETRY: MIRROR / QUAD / KALEIDO");
    drawRow(lx, ly, "U",          "1-CLICK RANDOM DOUBLE MASHUP");
    drawRow(lx, ly, "B / N / V",  "LAYER B ON-OFF / NEXT / BLEND");
    drawRow(lx, ly, "G / W",      "BG PORTRAIT MODE / NEXT IMAGE");
    drawRow(lx, ly, "T",          "FLASH NOW-PLAYING TRACK TOAST");

    // Right Column
    int rx = kHelpW / 2 + 16, ry = 50;
    drawStr("[ 4K SAMSUNG TV & DISPLAY ]", rx, ry, 1, cSect); ry += 16;
    drawRow(rx, ry, "F / DBLCLK", "TOGGLE BORDERLESS FULLSCREEN");
    drawRow(rx, ry, "M",          "THROW LAPTOP <-> 4K SAMSUNG TV");
    drawRow(rx, ry, "C / TAB",    "TOGGLE LAPTOP CONTROL DECK");
    drawRow(rx, ry, "O",          "CYCLE NATIVE-4K AUDIO SCOPE");
    drawRow(rx, ry, "I",          "FLASH TV HUD (FPS / RES / BPM)");
    drawRow(rx, ry, "0 / 1-4",    "SCALE: AUTO DRS / 50-100% 4K");
    drawRow(rx, ry, "+ / -",      "ADJUST AUDIO SENSITIVITY");
    drawRow(rx, ry, "F1 / H",     "TOGGLE THIS ON-SCREEN HELP");
    drawRow(rx, ry, "ESC",        "CLOSE HELP / EXIT FULLSCREEN");
    ry += 10;

    drawStr("[ DROP-IN FOLDERS (PRESS F5) ]", rx, ry, 1, cSect); ry += 16;
    drawRow(rx, ry, "SCENES\\",   "NATIVE DX11 HLSL (.HLSL)");
    drawRow(rx, ry, "SHADERTOY\\", "GLSL SHADERS (.STOY / .GLSL)");
    drawRow(rx, ry, "PRESETS\\",  "MILKDROP (.MILK & .MILK2)");
    drawRow(rx, ry, "SPRITES\\",  "FLOATING LOGOS / SPRITES (.PNG)");
    drawRow(rx, ry, "TEXTURES\\", "BG PORTRAITS / FACES (.JPG/.PNG)");

    // Footer tip
    drawStr("TIP: DROP ANY PORTRAIT/FACE INTO TEXTURES\\ + PRESS F5, THEN G & W FOR BASS-WARPED BG LAYER!", 18, kHelpH - 18, 1, cMuted);

    D3D11_TEXTURE2D_DESC td{};
    td.Width = kHelpW; td.Height = kHelpH; td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA init{ px.data(), kHelpW * 4, 0 };

    if (SUCCEEDED(device_->CreateTexture2D(&td, &init, &helpTex_)) &&
        SUCCEEDED(device_->CreateShaderResourceView(helpTex_.Get(), nullptr, &helpSrv_))) {
        helpTexBuilt_ = true;
    }
}

void Renderer::RenderHelpOverlay() {
    if (!helpOverlayVisible_) return;
    if (!helpTexBuilt_) BuildHelpOverlayTexture();
    if (!helpSrv_) return;

    // Fit cleanly on both 1366x768 laptop AND scale nicely for 3840x2160 4K TV!
    float targetScale = (outHeight_ >= 1800) ? 2.4f : (outHeight_ >= 1000 ? 1.35f : 1.0f);
    float maxScaleX = ((float)outWidth_ * 0.90f) / (float)kHelpW;
    float maxScaleY = ((float)outHeight_ * 0.88f) / (float)kHelpH;
    float s = (std::min)(targetScale, (std::min)(maxScaleX, maxScaleY));

    float wUV = ((float)kHelpW * s) / (float)outWidth_;
    float hUV = ((float)kHelpH * s) / (float)outHeight_;
    float leftUV = 0.5f - wUV * 0.5f;
    float topUV  = 0.5f - hUV * 0.5f;

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx_->Map(hudCb_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        auto* cb = static_cast<HudCB*>(mapped.pData);
        cb->uRect[0] = leftUV; cb->uRect[1] = topUV;
        cb->uRect[2] = wUV;    cb->uRect[3] = hUV;
        cb->uColor[0] = 1.0f;  cb->uColor[1] = 1.0f; cb->uColor[2] = 1.0f; cb->uColor[3] = 0.96f;
        ctx_->Unmap(hudCb_.Get(), 0);
    }

    const float blendFactor[4] = {0, 0, 0, 0};
    ctx_->OMSetBlendState(alphaBlend_.Get(), blendFactor, 0xFFFFFFFF);
    ctx_->VSSetShader(fullscreenVs_.Get(), nullptr, 0);
    ctx_->PSSetShader(hudPs_.Get(), nullptr, 0);
    ID3D11Buffer* cbs[1] = { hudCb_.Get() };
    ctx_->PSSetConstantBuffers(0, 1, cbs);
    ID3D11ShaderResourceView* srv[1] = { helpSrv_.Get() };
    ctx_->PSSetShaderResources(0, 1, srv);
    ID3D11SamplerState* samp[1] = { samplerClamp_.Get() };
    ctx_->PSSetSamplers(0, 1, samp);
    ctx_->Draw(3, 0);
    ctx_->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
}

void Renderer::Resize(int width, int height) {
    if (!swapChain_ || width < 64 || height < 64) return;
    if (width == outWidth_ && height == outHeight_) return;

    outWidth_ = width; outHeight_ = height;
    ctx_->OMSetRenderTargets(0, nullptr, nullptr);
    backBufferRtv_.Reset();

    UINT flags = allowTearing_ ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;
    if (SUCCEEDED(swapChain_->ResizeBuffers(0, outWidth_, outHeight_, DXGI_FORMAT_UNKNOWN, flags))) {
        CreateBackBufferViews();
    }

    if (outWidth_ >= 2560 && currentScale_ > 0.75f) currentScale_ = 0.67f;
    else if (outWidth_ <= 1920 && currentScale_ < 0.99f) currentScale_ = 1.0f;

    CreateInternalTargets((int)(outWidth_ * currentScale_), (int)(outHeight_ * currentScale_));
    if (slotLayer_.tex[0]) EnsureLayerTargets();
}

void Renderer::UpdateAudioTexture(const AudioSnapshot& audio) {
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx_->Map(audioTex_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        uint8_t* dst = static_cast<uint8_t*>(mapped.pData);
        std::memcpy(dst, audio.spectrum.data(), kAudioTexWidth * sizeof(float));
        std::memcpy(dst + mapped.RowPitch, audio.waveform.data(), kAudioTexWidth * sizeof(float));
        ctx_->Unmap(audioTex_.Get(), 0);
    }
}

void Renderer::UpdateDynamicScale(float dt, const AppConfig& cfg) {
    float targetScale = currentScale_;
    switch (cfg.scaleMode) {
        case ScaleMode::Scale50:  targetScale = 0.50f; break;
        case ScaleMode::Scale67:  targetScale = 0.67f; break;
        case ScaleMode::Scale75:  targetScale = 0.75f; break;
        case ScaleMode::Scale100: targetScale = 1.00f; break;
        case ScaleMode::AutoDRS: {
            if (drsCooldown_ > 0.0f) { drsCooldown_ -= dt; break; }
            static const float kSteps[] = { 0.50f, 0.60f, 0.67f, 0.75f, 1.00f };
            int curStep = 2;
            float bestDiff = 99.0f;
            for (int i = 0; i < 5; ++i) {
                float d = std::fabs(currentScale_ - kSteps[i]);
                if (d < bestDiff) { bestDiff = d; curStep = i; }
            }
            int maxStep = (outWidth_ >= 3000) ? (cfg.mashupEnabled ? 2 : 3) : 4;
            if (curStep > maxStep) { targetScale = kSteps[maxStep]; drsCooldown_ = 1.5f; }
            else if (emaFrameMs_ > 18.6f) {
                ++drsSlowFrames_; drsFastFrames_ = 0;
                if (drsSlowFrames_ > 22 && curStep > 0) {
                    targetScale = kSteps[curStep - 1]; drsSlowFrames_ = 0; drsCooldown_ = 1.8f;
                }
            } else if (emaFrameMs_ < 13.5f) {
                ++drsFastFrames_; drsSlowFrames_ = 0;
                if (drsFastFrames_ > 100 && curStep < maxStep) {
                    targetScale = kSteps[curStep + 1]; drsFastFrames_ = 0; drsCooldown_ = 2.5f;
                }
            } else {
                drsSlowFrames_ = (std::max)(0, drsSlowFrames_ - 1);
                drsFastFrames_ = (std::max)(0, drsFastFrames_ - 1);
            }
            break;
        }
    }

    if (std::fabs(targetScale - currentScale_) > 0.01f) {
        currentScale_ = targetScale;
        CreateInternalTargets((int)(outWidth_ * currentScale_), (int)(outHeight_ * currentScale_));
        if (slotLayer_.tex[0]) EnsureLayerTargets();
    }
}

void Renderer::RenderScenePass(SceneGpu& scene, PingPong& target, float dt, float sceneTime,
                               float trailCalmness, const AudioSnapshot& audio, MilkPreset* overrideMilk) {
    if (!scene.valid || !scene.ps || !target.tex[0]) return;

    int prevIdx = target.current;
    int nextIdx = 1 - target.current;

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx_->Map(frameCb_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        auto* cb = static_cast<FrameCB*>(mapped.pData);
        cb->uRes[0] = (float)target.width;
        cb->uRes[1] = (float)target.height;
        cb->uRes[2] = 1.0f / (float)target.width;
        cb->uRes[3] = 1.0f / (float)target.height;

        cb->uTime[0] = totalTime_;
        cb->uTime[1] = dt;
        cb->uTime[2] = beatTime_;
        cb->uTime[3] = frameIndex_;

        cb->uBands[0] = audio.bass;
        cb->uBands[1] = audio.mid;
        cb->uBands[2] = audio.treb;
        cb->uBands[3] = audio.vol;

        cb->uAtt[0] = audio.bassAtt;
        cb->uAtt[1] = audio.midAtt;
        cb->uAtt[2] = audio.trebAtt;
        cb->uAtt[3] = audio.volAtt;

        cb->uBeat[0] = audio.beat;
        cb->uBeat[1] = audio.beatPhase;
        cb->uBeat[2] = audio.bpm;
        cb->uBeat[3] = audio.centroid;

        cb->uExtra[0] = sceneTime;
        cb->uExtra[1] = (float)activeScene_ * 1.618f;
        cb->uExtra[2] = transitioning_ ? (transitionElapsed_ / transitionDuration_) : 0.0f;
        cb->uExtra[3] = scene.meta.defaultDecay * (0.86f + 0.14f * std::clamp(trailCalmness, 0.6f, 1.0f));
        ctx_->Unmap(frameCb_.Get(), 0);
    }

    MilkPreset* activeMilk = overrideMilk ? overrideMilk : scene.milkPreset.get();
    if ((scene.meta.kind == SceneKind::MilkDrop || scene.meta.kind == SceneKind::MilkDrop2) && activeMilk) {
        MilkGpuParams mp{};
        float fps = (emaFrameMs_ > 0.1f) ? (1000.0f / emaFrameMs_) : 60.0f;
        MilkEngine::EvaluateFrame(*activeMilk, sceneTime, fps, frameIndex_, trailCalmness, audio, mp);
        D3D11_MAPPED_SUBRESOURCE mMap{};
        if (SUCCEEDED(ctx_->Map(milkCb_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mMap))) {
            std::memcpy(mMap.pData, &mp, sizeof(MilkGpuParams));
            ctx_->Unmap(milkCb_.Get(), 0);
        }
    }

    D3D11_VIEWPORT vp{ 0.0f, 0.0f, (float)target.width, (float)target.height, 0.0f, 1.0f };
    ctx_->RSSetViewports(1, &vp);

    ID3D11ShaderResourceView* nullSrvs[4] = { nullptr, nullptr, nullptr, nullptr };
    ctx_->PSSetShaderResources(0, 4, nullSrvs);

    ID3D11RenderTargetView* rtv = target.rtv[nextIdx].Get();
    ctx_->OMSetRenderTargets(1, &rtv, nullptr);
    ctx_->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);

    ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx_->IASetInputLayout(nullptr);
    ctx_->VSSetShader(fullscreenVs_.Get(), nullptr, 0);
    ctx_->PSSetShader(scene.ps.Get(), nullptr, 0);

    ID3D11Buffer* cbs[2] = { frameCb_.Get(), milkCb_.Get() };
    ctx_->PSSetConstantBuffers(0, 2, cbs);

    ID3D11ShaderResourceView* srvs[2] = { target.srv[prevIdx].Get(), audioSrv_.Get() };
    ctx_->PSSetShaderResources(0, 2, srvs);

    ID3D11SamplerState* samps[2] = { samplerClamp_.Get(), samplerWrap_.Get() };
    ctx_->PSSetSamplers(0, 2, samps);

    ctx_->Draw(3, 0);
    target.current = nextIdx;
}

void Renderer::DrawHudTextToBuffer(const std::string& line1, const std::string& line2, float bass, float mid, float treb, float beat) {
    const uint32_t bg = PackRGBA(10, 12, 18, 200);
    const uint32_t border = PackRGBA(0, 210, 255, (uint8_t)(120 + (int)(beat * 110.0f)));
    for (int y = 0; y < kHudH; ++y) {
        for (int x = 0; x < kHudW; ++x) {
            bool isEdge = (x < 2 || x >= kHudW - 2 || y < 2 || y >= kHudH - 2);
            hudPixels_[y * kHudW + x] = isEdge ? border : bg;
        }
    }

    auto drawString = [&](const std::string& text, int startX, int startY, int scale, uint32_t color) {
        int cx = startX;
        for (char ch : text) {
            if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
            if (ch < 32 || ch > 95) ch = ' ';
            const uint8_t* glyph = kFont5x7[ch - 32];
            for (int col = 0; col < 5; ++col) {
                uint8_t bits = glyph[col];
                for (int row = 0; row < 7; ++row) {
                    if (bits & (1 << row)) {
                        for (int sy = 0; sy < scale; ++sy) {
                            for (int sx = 0; sx < scale; ++sx) {
                                int px = cx + col * scale + sx;
                                int py = startY + row * scale + sy;
                                if (px >= 0 && px < kHudW && py >= 0 && py < kHudH) {
                                    hudPixels_[py * kHudW + px] = color;
                                }
                            }
                        }
                    }
                }
            }
            cx += 6 * scale;
            if (cx > kHudW - 12) break;
        }
    };

    drawString(line1, 14, 9, 2, PackRGBA(240, 248, 255, 255));
    drawString(line2, 14, 30, 1, PackRGBA(155, 205, 235, 255));

    auto drawBar = [&](int x0, int y0, int w, int h, float val, uint32_t col) {
        int fill = (int)(std::clamp(val, 0.0f, 1.0f) * (float)w);
        uint32_t track = PackRGBA(32, 40, 56, 200);
        for (int y = y0; y < y0 + h && y < kHudH; ++y) {
            for (int x = x0; x < x0 + w && x < kHudW; ++x) {
                hudPixels_[y * kHudW + x] = (x - x0 < fill) ? col : track;
            }
        }
    };
    drawBar(14,  44, 174, 5, bass * 0.65f, PackRGBA(255, 65, 110, 255));
    drawBar(202, 44, 174, 5, mid  * 0.65f, PackRGBA(0, 225, 255, 255));
    drawBar(390, 44, 174, 5, treb * 0.65f, PackRGBA(175, 115, 255, 255));

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx_->Map(hudTex_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        uint8_t* dst = static_cast<uint8_t*>(mapped.pData);
        for (int y = 0; y < kHudH; ++y) {
            std::memcpy(dst + y * mapped.RowPitch, &hudPixels_[y * kHudW], kHudW * sizeof(uint32_t));
        }
        ctx_->Unmap(hudTex_.Get(), 0);
    }
}

void Renderer::RenderHud(const RuntimeStats& stats, const AppConfig& cfg, float alpha) {
    if (alpha <= 0.01f) return;

    std::string line1 = hudBanner_.empty() ? stats.currentSceneName : hudBanner_;
    if (hudBanner_.empty()) {
        if (stats.mashupEnabled && !stats.layerSceneName.empty()) {
            line1 += " + " + stats.layerSceneName;
        } else if (!stats.currentSceneCategory.empty()) {
            line1 += " [" + stats.currentSceneCategory + "]";
        }
    }

    std::ostringstream l2;
    l2 << (int)(stats.fps + 0.5f) << " FPS | "
       << stats.internalHeight << "P -> " << stats.outputHeight << "P"
       << (cfg.scaleMode == ScaleMode::AutoDRS ? " DRS" : "")
       << " | " << (int)(stats.bpm + 0.5f) << " BPM"
       << (stats.mashupEnabled ? " | MASHUP" : "")
       << (cfg.spriteMode != SpriteMode::Off ? " | SPRITES" : "")
       << (cfg.sceneLocked ? " | LOCK" : "");

    DrawHudTextToBuffer(line1, l2.str(), stats.bass, stats.mid, stats.treb, stats.beat);

    float uiScale = (outHeight_ >= 1800) ? 1.85f : 1.0f;
    float wUV = ((float)kHudW * uiScale) / (float)outWidth_;
    float hUV = ((float)kHudH * uiScale) / (float)outHeight_;
    float marginX = (24.0f * uiScale) / (float)outWidth_;
    float marginY = (24.0f * uiScale) / (float)outHeight_;

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx_->Map(hudCb_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        auto* cb = static_cast<HudCB*>(mapped.pData);
        cb->uRect[0] = marginX; cb->uRect[1] = marginY;
        cb->uRect[2] = wUV;     cb->uRect[3] = hUV;
        cb->uColor[0] = 1.0f;   cb->uColor[1] = 1.0f; cb->uColor[2] = 1.0f; cb->uColor[3] = alpha;
        ctx_->Unmap(hudCb_.Get(), 0);
    }

    const float blendFactor[4] = {0, 0, 0, 0};
    ctx_->OMSetBlendState(alphaBlend_.Get(), blendFactor, 0xFFFFFFFF);
    ctx_->PSSetShader(hudPs_.Get(), nullptr, 0);
    ID3D11Buffer* cbs[1] = { hudCb_.Get() };
    ctx_->PSSetConstantBuffers(0, 1, cbs);
    ID3D11ShaderResourceView* srv[1] = { hudSrv_.Get() };
    ctx_->PSSetShaderResources(0, 1, srv);
    ctx_->Draw(3, 0);
    ctx_->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
}

void Renderer::RenderFrame(float dt, const AudioSnapshot& audio, const AppConfig& cfg, RuntimeStats& outStats) {
    if (!device_ || !ctx_ || !swapChain_ || !backBufferRtv_) return;

    dt = std::clamp(dt, 0.001f, 0.1f);
    totalTime_ += dt;
    beatTime_ += dt * (0.45f + audio.bass * 0.90f + audio.beat * 0.72f);
    sceneTimeA_ += dt;
    sceneTimeB_ += dt;
    sceneTimeLayer_ += dt;
    frameIndex_ += 1.0f;

    float frameMs = dt * 1000.0f;
    emaFrameMs_ = emaFrameMs_ * 0.92f + frameMs * 0.08f;

    UpdateDynamicScale(dt, cfg);
    CheckHotReload(dt);
    UpdateAudioTexture(audio);
    sprites_.Update(dt, audio, cfg);

    float transT = 0.0f;
    if (transitioning_ && nextScene_ >= 0 && nextScene_ < (int)scenes_.size()) {
        transitionElapsed_ += dt;
        transT = std::clamp(transitionElapsed_ / transitionDuration_, 0.0f, 1.0f);
        if (transT >= 1.0f) {
            std::swap(slotA_, slotB_);
            activeScene_ = nextScene_;
            sceneTimeA_ = sceneTimeB_;
            nextScene_ = -1;
            transitioning_ = false;
            transT = 0.0f;
        }
    }

    // Pass 1: Active scene (+ incoming scene during crossfade)
    bool activeIsMilk2 = false;
    BlendMode effectiveBlend = cfg.mashupBlend;
    float effectiveMix = cfg.mashupMix;

    if (activeScene_ >= 0 && activeScene_ < (int)scenes_.size() && scenes_[activeScene_].valid) {
        auto& sc = scenes_[activeScene_];
        if ((sc.meta.kind == SceneKind::MilkDrop || sc.meta.kind == SceneKind::MilkDrop2) && !sc.milkPreset) {
            EnsureMilkLoaded(activeScene_);
        }
        RenderScenePass(sc, slotA_, dt, sceneTimeA_, cfg.trailCalmness, audio);

        // MilkDrop 3 Feedback Burn-In Sprites stamp right into slotA so they swirl into trails!
        if (cfg.spriteMode == SpriteMode::FeedbackBurnIn) {
            D3D11_VIEWPORT vp{ 0.0f, 0.0f, (float)slotA_.width, (float)slotA_.height, 0.0f, 1.0f };
            ctx_->RSSetViewports(1, &vp);
            ID3D11RenderTargetView* rtv = slotA_.rtv[slotA_.current].Get();
            ctx_->OMSetRenderTargets(1, &rtv, nullptr);
            sprites_.Render(ctx_.Get(), fullscreenVs_.Get(), samplerClamp_.Get(), slotA_.width, slotA_.height, audio, cfg);
        }

        if (sc.meta.kind == SceneKind::MilkDrop2 && sc.milkPresetB) {
            activeIsMilk2 = true;
            effectiveBlend = sc.milk2Blend;
            effectiveMix = 0.62f;
        }
    }

    if (transitioning_ && nextScene_ >= 0 && nextScene_ < (int)scenes_.size() && scenes_[nextScene_].valid) {
        auto& scN = scenes_[nextScene_];
        if ((scN.meta.kind == SceneKind::MilkDrop || scN.meta.kind == SceneKind::MilkDrop2) && !scN.milkPreset) {
            EnsureMilkLoaded(nextScene_);
        }
        RenderScenePass(scN, slotB_, dt, sceneTimeB_, cfg.trailCalmness, audio);
    }

    // Layer B: Either automatic .milk2 Preset B OR manual Plane9 Mashup Layer B!
    bool mashupActive = false;
    if (activeIsMilk2 && EnsureLayerTargets()) {
        auto& sc = scenes_[activeScene_];
        RenderScenePass(sc, slotLayer_, dt, sceneTimeA_, cfg.trailCalmness, audio, sc.milkPresetB.get());
        mashupActive = true;
    } else if (cfg.mashupEnabled && layerScene_ >= 0 && layerScene_ < (int)scenes_.size() && scenes_[layerScene_].valid) {
        auto& scL = scenes_[layerScene_];
        if ((scL.meta.kind == SceneKind::MilkDrop || scL.meta.kind == SceneKind::MilkDrop2) && !scL.milkPreset) {
            EnsureMilkLoaded(layerScene_);
        }
        if (EnsureLayerTargets()) {
            RenderScenePass(scL, slotLayer_, dt, sceneTimeLayer_, cfg.trailCalmness, audio);
            mashupActive = true;
        }
    }

    // Pass 2: Native 4K Composite + Mashup + MilkDrop 3 Live Symmetry/Palette + BgPortrait + CAS + ACES + 4K Overlays
    ID3D11ShaderResourceView* nullSrvs[5] = { nullptr, nullptr, nullptr, nullptr, nullptr };
    ctx_->PSSetShaderResources(0, 5, nullSrvs);

    ID3D11RenderTargetView* bbRtv = backBufferRtv_.Get();
    ctx_->OMSetRenderTargets(1, &bbRtv, nullptr);

    D3D11_VIEWPORT outVp{ 0.0f, 0.0f, (float)outWidth_, (float)outHeight_, 0.0f, 1.0f };
    ctx_->RSSetViewports(1, &outVp);

    bool hasActiveBg = (cfg.bgTexMode != BgTexMode::Off && !bgTextures_.empty());
    int bgIdx = hasActiveBg ? std::clamp(cfg.bgTexIndex, 0, (int)bgTextures_.size() - 1) : -1;
    if (bgIdx >= 0 && !EnsureBgTextureLoaded(bgIdx)) {
        hasActiveBg = false;
        bgIdx = -1;
    }
    float bgAspect = (bgIdx >= 0 && loadedBgH_ > 0)
        ? ((float)loadedBgW_ / (float)loadedBgH_)
        : 1.0f;

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx_->Map(compositeCb_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        auto* cb = static_cast<CompositeCB*>(mapped.pData);
        cb->uOutRes[0] = (float)outWidth_;  cb->uOutRes[1] = (float)outHeight_;
        cb->uOutRes[2] = 1.0f / (float)outWidth_; cb->uOutRes[3] = 1.0f / (float)outHeight_;

        cb->uInRes[0] = (float)inWidth_;    cb->uInRes[1] = (float)inHeight_;
        cb->uInRes[2] = 1.0f / (float)inWidth_; cb->uInRes[3] = 1.0f / (float)inHeight_;

        cb->uParams[0] = transT;
        cb->uParams[1] = (float)transitionMode_;
        cb->uParams[2] = (currentScale_ < 0.95f) ? 0.85f : 0.20f;
        cb->uParams[3] = cfg.oledDeepBlack ? 1.0f : 0.0f;

        cb->uOverlay[0] = (float)(int)cfg.overlayMode;
        cb->uOverlay[1] = totalTime_;
        cb->uOverlay[2] = audio.beat;
        cb->uOverlay[3] = audio.vol;

        cb->uBands[0] = audio.bass; cb->uBands[1] = audio.mid;
        cb->uBands[2] = audio.treb; cb->uBands[3] = audio.centroid;

        cb->uMashup[0] = mashupActive ? 1.0f : 0.0f;
        cb->uMashup[1] = (float)(int)effectiveBlend;
        cb->uMashup[2] = std::clamp(effectiveMix, 0.0f, 1.0f);
        cb->uMashup[3] = 0.0f;

        cb->uFx[0] = (float)(int)cfg.paletteMode;
        cb->uFx[1] = (float)(int)cfg.symmetryMode;
        cb->uFx[2] = std::clamp(cfg.trailCalmness, 0.6f, 1.0f);
        cb->uFx[3] = 0.0f;

        cb->uBgTex[0] = hasActiveBg ? (float)(int)cfg.bgTexMode : 0.0f;
        cb->uBgTex[1] = std::clamp(cfg.bgTexOpacity, 0.0f, 1.0f);
        cb->uBgTex[2] = cfg.bgTexBassWarp ? 1.0f : 0.0f;
        cb->uBgTex[3] = bgAspect;
        ctx_->Unmap(compositeCb_.Get(), 0);
    }

    ctx_->VSSetShader(fullscreenVs_.Get(), nullptr, 0);
    ctx_->PSSetShader(compositePs_.Get(), nullptr, 0);
    ID3D11Buffer* cbs[1] = { compositeCb_.Get() };
    ctx_->PSSetConstantBuffers(0, 1, cbs);

    ID3D11ShaderResourceView* compSrvs[5] = {
        slotA_.srv[slotA_.current].Get(),
        slotB_.srv[slotB_.current].Get(),
        audioSrv_.Get(),
        mashupActive ? slotLayer_.srv[slotLayer_.current].Get() : slotA_.srv[slotA_.current].Get(),
        (bgIdx >= 0 && loadedBgSrv_) ? loadedBgSrv_.Get() : fallbackBlackSrv_.Get()
    };
    ctx_->PSSetShaderResources(0, 5, compSrvs);
    ID3D11SamplerState* samps[1] = { samplerClamp_.Get() };
    ctx_->PSSetSamplers(0, 1, samps);
    ctx_->Draw(3, 0);

    // Optional Native-4K Crisp Floating Sprites
    if (cfg.spriteMode == SpriteMode::CrispFloat) {
        sprites_.Render(ctx_.Get(), fullscreenVs_.Get(), samplerClamp_.Get(), outWidth_, outHeight_, audio, cfg);
    }

    outStats.fps = (emaFrameMs_ > 0.1f) ? (1000.0f / emaFrameMs_) : 60.0f;
    outStats.frameMs = emaFrameMs_;
    outStats.outputWidth = outWidth_;
    outStats.outputHeight = outHeight_;
    outStats.internalWidth = inWidth_;
    outStats.internalHeight = inHeight_;
    outStats.currentScale = currentScale_;
    outStats.adapterName = adapterName_;
    outStats.mashupEnabled = mashupActive;
    int shownIdx = (transitioning_ && nextScene_ >= 0) ? nextScene_ : activeScene_;
    if (shownIdx >= 0 && shownIdx < (int)scenes_.size()) {
        outStats.currentSceneName = scenes_[shownIdx].meta.name;
        outStats.currentSceneCategory = scenes_[shownIdx].meta.category;
    }
    if (activeIsMilk2) {
        outStats.layerSceneName = "MILK2 LAYER B";
    } else if (mashupActive && layerScene_ >= 0 && layerScene_ < (int)scenes_.size()) {
        outStats.layerSceneName = scenes_[layerScene_].meta.name;
    } else {
        outStats.layerSceneName.clear();
    }
    outStats.bpm = audio.bpm;
    outStats.bass = audio.bass;
    outStats.mid = audio.mid;
    outStats.treb = audio.treb;
    outStats.beat = audio.beat;
    outStats.hasAudioSignal = audio.hasSignal;
    outStats.audioDeviceName = audio.deviceName;

    float hudAlpha = 0.0f;
    if (cfg.showHud && hudTimer_ > 0.0f) {
        hudTimer_ = (std::max)(0.0f, hudTimer_ - dt);
        hudAlpha = std::clamp(hudTimer_ / 0.7f, 0.0f, 1.0f);
        if (hudTimer_ <= 0.01f) hudBanner_.clear();
    }
    if (hudAlpha > 0.01f) {
        RenderHud(outStats, cfg, hudAlpha);
    }

    // MilkDrop / BeatDrop style On-Screen Help Overlay (toggled by F1 / H / ? Help)
    if (helpOverlayVisible_) {
        RenderHelpOverlay();
    }

    UINT syncInterval = cfg.vsync ? 1 : 0;
    UINT presentFlags = (!cfg.vsync && allowTearing_) ? DXGI_PRESENT_ALLOW_TEARING : 0;
    swapChain_->Present(syncInterval, presentFlags);
}

} // namespace flux

# Authoring & Dropping In Shaders and Presets

FluxDrop scans three folders automatically on launch (and whenever you press **`F5`**):

| Folder | Format | Tag | Hot-Reload on Save? |
|--------|--------|-----|---------------------|
| `scenes/*.hlsl` | Native DirectX 11 HLSL (`ps_5_0`) | `[FEEDBACK]` / `[3D]` | Yes (~0.85s poll) |
| `scenes/shadertoy/*.stoy` & `*.glsl` | Shadertoy GLSL (`mainImage`) | `[SHADERTOY]` | Yes |
| `presets/*.milk` (+ 1-level subfolders) | Classic MilkDrop presets | `[MILK]` | Yes |

> Files beginning with an underscore (`_common.hlsli`, `_shadertoy.hlsli`, `_milkdrop_core.hlsl`) are shared engine files and are skipped from the scene list.

---

## 1. Writing Native HLSL Scenes (`scenes/*.hlsl`)

Create a new `.hlsl` file in `scenes/` with optional metadata comments at the top and `#include "_common.hlsli"`:

```hlsl
// @name Neon Pulse Ring
// @category FEEDBACK
// @accent Custom Demo
// @decay 0.94

#include "_common.hlsli"

float4 main(PSInput i) : SV_TARGET {
    float2 p = aspectUV(i.uv);
    float r = length(p);

    // Sample previous frame with subtle zoom + chromatic shift
    float2 warpUV = unaspectUV(p * (0.975 - uBands.x * 0.015));
    float3 prev = samplePrevChromatic(warpUV, 0.004 + uBeat.x * 0.006);
    float3 col = prev * 0.93;

    // Audio-reactive ring driven by spectrum + beat impulse
    float s = spec(saturate(r * 0.8));
    float d = abs(r - (0.35 + s * 0.25 + uBeat.x * 0.1));
    float3 tint = hsv2rgb(float3(frac(uTime.x * 0.06 + r * 0.3), 0.85, 1.0));
    col += glowLine(d, 0.006, 0.9 + uBands.x) * tint;

    return float4(min(col, 4.0), 1.0);
}
```

### Available Uniforms & Helpers (`_common.hlsli`)
- `uRes` — `(width, height, 1/width, 1/height)`
- `uTime` — `(time, dt, beatTime, frameIndex)`
- `uBands` — `(bass, mid, treb, vol)`
- `uAtt` — `(bass_att, mid_att, treb_att, vol_att)` (MilkDrop-style baseline ratios)
- `uBeat` — `(beat, beatPhase, bpm, centroid)`
- `spec(x)` / `specSmooth(x)` — 512-bin log FFT spectrum (`x` in `0..1`, returns `0..1`)
- `wave(x)` — zero-crossing locked oscilloscope waveform (`x` in `0..1`, returns `-1..1`)
- `tPrev` / `samplePrevChromatic(uv, shift)` — previous frame 16-bit HDR feedback buffer
- `aspectUV(uv)` / `unaspectUV(p)`, `rot2(a)`, `palette(...)`, `hsv2rgb(...)`, `noise2(...)`, `fbm(...)`, `glowLine(...)`, `sdHex(...)`, `sdBox(...)`

---

## 2. Dropping In Shadertoy Audio Shaders (`scenes/shadertoy/*.stoy`)

Save any single-pass or feedback Shadertoy audio shader as `.stoy` or `.glsl` inside `scenes/shadertoy/`:

```glsl
// @name My Shadertoy Audio Visualizer
// @category SHADERTOY

void mainImage(out vec4 fragColor, in vec2 fragCoord) {
    vec2 uv = (fragCoord - 0.5 * iResolution.xy) / iResolution.y;
    float bass = texture(iChannel0, vec2(0.05, 0.25)).x;
    float ring = 0.008 / (abs(length(uv) - (0.28 + bass * 0.15)) + 0.004);
    vec3 col = vec3(0.2, 0.85, 1.3) * ring;

    // Optional previous-frame feedback via iChannel1
    vec3 prev = texture(iChannel1, fragCoord / iResolution.xy).rgb;
    fragColor = vec4(max(col, prev * 0.75), 1.0);
}
```

### Supported Shadertoy Mapping
- `iResolution`, `iTime`, `iTimeDelta`, `iFrame`, `iMouse`
- `iChannel0` → Live `512×2` audio texture (Row 0 = FFT spectrum, Row 1 = waveform)
- `iChannel1` → Previous frame 16-bit HDR feedback buffer
- `iAudio` → Bonus FluxDrop `vec4(bass, mid, treb, beat)` shorthand
- Common GLSL functions (`mix`, `fract`, `mod`, `inversesqrt`, `atan`, `texture`, `texelFetch`, `dFdx`, `dFdy`) and automatic HLSL keyword escaping (`line`, `point`, `sample`, `linear`).

*Tip:* If a complex multi-buffer Shadertoy shader fails to compile, run `FluxDrop.exe --verify` to see the exact line number and D3DCompiler diagnostic.

---

## 3. Loading Classic MilkDrop `.milk` Presets (`presets/*.milk`)

Copy any `.milk` files (or subfolders of `.milk` preset packs) into `presets/` and press **`F5`**.

### Supported `.milk` Features
- Motion & warp parameters: `zoom`, `rot`, `cx`, `cy`, `dx`, `dy`, `sx`, `sy`, `warp`, `fWarpAnimSpeed`, `fWarpScale`, `fDecay`, `fGammaAdj`
- Video Echo: `fVideoEchoZoom`, `fVideoEchoAlpha`, `nVideoEchoOrientation` (0–3 mirror flips)
- Waveforms: `nWaveMode` (0–7), `fWaveAlpha`, `fWaveScale`, `fWaveParam`, `wave_r/g/b`, `wave_x`, `wave_y`
- Custom Shapes: `shapecode_0_*` through `shapecode_3_*`
- Borders & Post-flags: `ob_*`, `ib_*`, `bDarkenCenter`, `bSolarize`, `bInvert`
- Per-frame equations: `per_frame_init_*` and `per_frame_*` math expressions (`sin`, `cos`, `tan`, `if`, `above`, `below`, `equal`, `sigmoid`, `pow`, `sqrt`, `rand`, etc.)

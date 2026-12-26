<div align="center">

# FLUXDROP

**Lightweight, Hardware-Tuned 4K DirectX 11 Audio Visualizer**

*A fun personal tech demo blending BeatDrop/MilkDrop liquid feedback, Plane9-style 3D & live dual-scene layering, and drop-in Shadertoy GLSL shaders — custom-engineered for Intel Iris Xe integrated graphics driving a 4K Samsung TV.*

[![Platform](https://img.shields.io/badge/Platform-Windows%2010%2F11%20x64-0078D6?style=flat-square&logo=windows)](https://github.com/Bizmarke75/fluxdrop)
[![Graphics](https://img.shields.io/badge/Graphics-Direct3D%2011%20%2F%20HLSL%205.0-107C10?style=flat-square)](docs/ARCHITECTURE.md)
[![Language](https://img.shields.io/badge/Language-C%2B%2B20%20%2F%20AVX2-00599C?style=flat-square&logo=cplusplus)](build.bat)
[![Binary Size](https://img.shields.io/badge/Binary-~660%20KB%20Zero--Deps-00C2FF?style=flat-square)](build.bat)
[![License](https://img.shields.io/badge/License-MIT-A855F7?style=flat-square)](LICENSE)

[**Download v1.1.0 ZIP (Win64 · Portable)**](https://github.com/bizmarke75/fluxdrop/releases/download/v1.1.0/FluxDrop-v1.1.0-win64.zip) · [**Project Page (GitHub Pages)**](https://bizmarke75.github.io/fluxdrop/) · [**Architecture Deep Dive**](docs/ARCHITECTURE.md) · [**Shader & Preset Guide**](docs/SHADERS_AND_PRESETS.md)

</div>

---

> **Note — Fun Tech Demo:** FluxDrop is an experimental, passion-driven personal tech demo built to explore how fast, responsive, and crisp a pure native C++20 / DirectX 11 visualizer can run on a modest integrated-GPU laptop (**11th Gen Intel Core i5-1135G7 + Intel Iris Xe Graphics**) connected to a **4K (3840×2160) Samsung TV** — without Electron, browser engines, or heavy third-party runtimes. Built collaboratively by **Charles Pinkerton (`Bizmarke75`)** with AI-assisted engineering using **Google Antigravity**.

---

## Why FluxDrop Exists

Modern visualizers often fall into one of two extremes: heavyweight web/Electron apps that chew through gigabytes of RAM and stutter at 4K on integrated graphics, or legacy OpenGL/DX9 builds that struggle with Windows DPI scaling and dual-display TV setups.

FluxDrop was designed from scratch as a **~660 KB single-binary experiment** focused on three goals:

1. **Locked 60 FPS on Integrated Graphics at 4K** — Hybrid-4K rendering uses **16-bit half-float (`R16G16B16A16_FLOAT`)** internal buffers (eliminating dark-gradient banding on big QLED/OLED TVs) with **Auto Dynamic Resolution Scaling (DRS)**, **CAS-style adaptive sharpening**, **ACES filmic tone mapping**, and **razor-sharp native 3840×2160 audio overlays**.
2. **Zero-Friction Living-Room Workflow** — Captures *any* playing Windows system audio via **WASAPI Loopback** (automatically following HDMI audio switches to the Samsung TV), throws pure borderless fullscreen visuals onto the 4K TV with a burn-in-safe auto-fading HUD, and places a compact dark-mode **Control Deck** on the laptop screen.
3. **Multi-Format Compatibility Without Hardware Bloat** — Runs native hot-reloadable **HLSL scenes**, drop-in **Shadertoy GLSL** audio shaders (auto-transpiled at load time with zero runtime overhead), and classic **MilkDrop `.milk`** presets (via a lightweight native C++ expression VM + single-pass DX11 core shader) — plus **Plane9-style Live Dual-Scene Layering / Mashups**.

---

## Architecture Overview

```mermaid
flowchart LR
    A["System Audio\n(Spotify / FL Studio / Browser)"] --> B["WASAPI Loopback\nPro Audio Thread\nAuto HDMI Device Switch"]
    B --> C["DSP Engine\n1024-pt Radix-2 FFT\nDual-Speed AGC\nSpectral-Flux Beat & BPM"]
    C --> D["512x2 R32_FLOAT\nGPU Audio Texture\n+ cbFrame / cbMilk"]

    subgraph Engines ["Unified DirectX 11 Scene Pipeline (16-bit HDR Ping-Pong)"]
        E1["Native HLSL\nscenes/*.hlsl"]
        E2["Shadertoy GLSL\nscenes/shadertoy/*.stoy"]
        E3["MilkDrop .milk VM\npresets/*.milk"]
    end

    D --> Engines
    Engines --> F["Layer A + Optional Lazy Layer B\n(Auto DRS for Iris Xe @ 60 FPS)"]
    F --> G["Native 4K Composite Pass\nPlane9 Blend · CAS Sharpen\nACES Filmic · Native-4K Scope"]
    G --> H["4K Samsung TV\n3840x2160 Flip-Discard\nAuto-Fade Burn-in-Safe HUD"]
    I["Laptop Control Deck\nNative Dark Win32 UI"] -. "Live Scene / Mashup / Scale Control" .-> F
```

See [**docs/ARCHITECTURE.md**](docs/ARCHITECTURE.md) for full details on the Iris Xe bandwidth tuning, DRS thresholds, MilkDrop expression VM, and Shadertoy load-time transpiler.

---

## Tech Stack & What We Used

FluxDrop links **exclusively** against built-in Windows system libraries — no external DLLs, no Electron/Chromium, no package manager bloat:

| Layer | Technology / API Used | Purpose |
|-------|----------------------|---------|
| **Language & Compiler** | **C++20** via MSVC (`cl.exe` `/O2 /GL /LTCG /arch:AVX2 /fp:fast`) | AVX2-optimized native x64 binary (~659 KB) |
| **Graphics API** | **Direct3D 11.1** (`d3d11.lib`), **DXGI 1.5** (`dxgi.lib`) | `DXGI_SWAP_EFFECT_FLIP_DISCARD`, 16-bit HDR ping-pong render targets, Per-Monitor DPI-Aware v2 |
| **Shader Pipeline** | **HLSL Shader Model 5.0** via **D3DCompiler** (`d3dcompiler.lib`) | Runtime & hot-reload compilation of `.hlsl` and transpiled Shadertoy `.stoy`/`.glsl` shaders |
| **Audio Capture** | **Windows Core Audio / WASAPI Loopback** (`ole32.lib`) + **MMCSS** (`avrt.lib`) | Low-latency (~10 ms) system audio capture + `IMMNotificationClient` automatic HDMI output switching |
| **Audio DSP** | Custom **1024-pt Radix-2 Cooley-Tukey FFT** + Spectral-Flux Beat/BPM Tracker | Zero-allocation per-frame spectrum, zero-crossing locked waveform, MilkDrop-style `bass_att`/`mid_att`/`treb_att` |
| **Preset & Shader Engines** | Custom **`.milk` AST Expression VM** + **GLSL→HLSL Load-Time Transpiler** | Runs classic `.milk` presets (< 0.02 ms/frame) and Shadertoy shaders (`0 ms` runtime overhead) natively on DX11 |
| **Desktop & TV UI** | **Win32 API** + **DWM** (`dwmapi.lib`) + **Common Controls** (`comctl32.lib`) | Dark-mode Control Deck, multi-monitor 4K TV targeting, burn-in-safe HUD, anti-sleep execution state |
| **Development Workflow** | **Charles Pinkerton (`Bizmarke75`)** + **Google Antigravity** (AI-assisted engineering) | Iterative architecture, shader authoring, and live Iris Xe hardware verification |

---

## Built-In 23-Scene & Preset Library

### Native DirectX 11 HLSL Scenes (`scenes/*.hlsl`)

| # | Scene | Category | Visual Style |
|---|-------|----------|--------------|
| 01 | **Solaris Vortex** | `FEEDBACK` | Classic MilkDrop swirling tunnel feedback + dual neon waveforms + beat corona |
| 02 | **Kaleido Prism** | `FEEDBACK` | 8-fold mirror kaleidoscope stained-glass feedback + chromatic prism arcs |
| 03 | **Liquid Plasma** | `FEEDBACK` | Domain-warped curl-flow oil-slick fluid trails + spectral filaments |
| 04 | **Crimson Signal** | `FEEDBACK` | High-contrast OLED obsidian/crimson/ember oscilloscope blades & diamond blasts |
| 05 | **Spiral Nebula** | `FEEDBACK` | Logarithmic 3-arm cosmic galaxy feedback + orbiting starburst knots |
| 06 | **Electric Lotus** | `FEEDBACK` | Sacred geometry counter-rotating petal mandala + inner waveform jewel |
| 07 | **Synthwave Horizon** | `3D` | Plane9-style infinite neon grid highway, sliced sun & spectrum mountains |
| 08 | **Hyperdrive Tunnel** | `3D` | 3D hexagonal warp-core tunnel twisting on bass with turbo warp streaks |
| 09 | **Quantum Starfield** | `3D` | 5-layer 3D parallax deep-space starfield, nebula backdrop & bass shockwaves |
| 10 | **Flux Core 3D** | `3D` | Iris Xe–tuned 38-step 3D raymarched morphing gyroid torus with Fresnel glow |
| 11 | **BeatDrop Fractal** | `FEEDBACK` | Audio-orbiting Julia fractal with neon orbit traps + zoom trails |
| 12 | **Plasma Orbs** | `3D` | 3D-shaded floating liquid-mercury metaballs colliding on beat hits |
| 13 | **Aurora Ribbons** | `3D` | 5-layer 3D northern lights curtains sculpted live by the 512-bin spectrum |
| 14 | **Spectrum Monolith** | `3D` | Plane9-style reflective obsidian floor with 3D spectrum monoliths & spotlights |

### Drop-In Shadertoy GLSL Shaders (`scenes/shadertoy/*.stoy`)

| # | Shader | Category | Visual Style |
|---|--------|----------|--------------|
| 15 | **Audio Eclipse** | `SHADERTOY` | Solar eclipse audio corona using `iChannel0` spectrum & `iChannel1` feedback |
| 16 | **Neon Wave Tunnel** | `SHADERTOY` | Polar GLSL frequency tunnel driven by live bass & FFT rings |
| 17 | **Cyber Harmonic Rings** | `SHADERTOY` | Counter-rotating concentric Shadertoy harmonic frequency orbits |

### Classic MilkDrop `.milk` Presets (`presets/*.milk`)

| # | Preset | Category | Visual Style |
|---|--------|----------|--------------|
| 18 | **Classic Hypno Vortex** | `MILK` | Classic swirling zoom + per-frame RGB cycling + hexagonal core shape |
| 19 | **BeatDrop Echo Mirror** | `MILK` | 4-way mirrored video echo flipping orientation on heavy bass hits |
| 20 | **Geiss Solar Flare** | `MILK` | Radial blossom wave + molten solar warp trails & darkened center |
| 21 | **Cyber Lissajous** | `MILK` | Sweeping twin oscilloscope ribbons + dual triangular beat shapes |
| 22 | **Deep Bass Tunnel** | `MILK` | High-warp bass-reactive spectrum blade + deep indigo zoom trails |
| 23 | **Obsidian Pulse Rails** | `MILK` | Parallel crimson/ember energy rails + vertical echo mirror |

> **Want more?** Drop your own `.milk` packs into [`presets/`](presets), Shadertoy `.stoy`/`.glsl` files into [`scenes/shadertoy/`](scenes/shadertoy), or custom `.hlsl` files into [`scenes/`](scenes), and press `F5`! See [**docs/SHADERS_AND_PRESETS.md**](docs/SHADERS_AND_PRESETS.md).

---

## Controls & Hotkeys

| Hotkey | Action |
|--------|--------|
| `Space` / `→` / `←` | Next / Previous scene (smooth MilkDrop crossfade) |
| `R` | Jump to a random scene (respects Control Deck search/filter) |
| `U` | **1-Click Random Double-Preset Mashup** (MilkDrop 3 style) |
| `K` / `J` | Toggle **MilkDrop 3 Sprites** (`Off` / `Feedback Burn-In` / `4K Float`) · Cycle Sprite Style (`6` procedural + `sprites/*.png`) |
| `G` / `W` | Cycle **Background Portrait / Texture Layer** (`Off` / `Behind Scene` / `MilkDrop Warp` / `Ghost OLED`) · Cycle next image in `textures/` |
| `P` / `Y` | Cycle **Live Color Palette** (`6` moods) · Cycle **Live Symmetry / Kaleidoscope** (`Off` / `Mirror` / `Quad` / `6x` / `8x`) |
| `T` | Flash **Now-Playing Track Toast** (Spotify, YouTube Music, VLC, foobar2000, MusicBee, Winamp) |
| `B` / `N` / `V` | Toggle **Layer B Mashup** · Cycle Layer B · Cycle Blend Mode |
| `L` | Lock / unlock automatic scene cycling |
| `F` / `Alt+Enter` / `Double-Click` | Toggle borderless fullscreen |
| `M` | Throw visualizer between Laptop & 4K Samsung TV |
| `C` / `Tab` | Show / hide Laptop Control Deck |
| `O` | Cycle **Native-4K Audio Overlay** (`Off` / `Oscilloscope` / `Mirror Spectrum` / `Beat Reactor Ring`) |
| `I` | Flash burn-in-safe TV HUD (FPS, scene, resolution, BPM) |
| `0` / `1` / `2` / `3` / `4` | Render Scale: `Auto DRS` / `50% (1080p)` / `67% (1440p)` / `75%` / `100% (Native 4K)` |
| `+` / `-` | Increase / decrease audio sensitivity |
| `F1` / `H` | Open built-in **Quick Help & Hotkeys** window (also `? Help` button on Deck) |
| `F5` | Force reload all `.hlsl`, `.stoy`/`.glsl`, and `.milk` files |
| `Esc` | Exit fullscreen (or quit when windowed) |

---

## Quick Download or Build from Source

### Option 1: Portable Windows x64 Release (Fastest)
Download [**FluxDrop-v1.1.0-win64.zip**](https://github.com/bizmarke75/fluxdrop/releases/download/v1.1.0/FluxDrop-v1.1.0-win64.zip) (**zero external runtime dependencies**), extract the `FluxDrop` folder, start your music, and double-click `FluxDrop.exe`. Drop custom PNG logos into `sprites/` or `.milk`/`.milk2` packs into `presets/` and press `F5`.

### Option 2: Build from Source & Self-Verify

#### Prerequisites
- Windows 10 or Windows 11 (x64) with DirectX 11 GPU
- Visual Studio 2022 / Build Tools with the **Desktop development with C++** workload and Windows 10/11 SDK

### Build & Verify

```bat
git clone https://github.com/Bizmarke75/fluxdrop.git
cd fluxdrop
build.bat
FluxDrop.exe --verify
```

`FluxDrop.exe --verify` runs an automated hardware & DSP self-test suite checking:
- 1024-pt FFT + 120 BPM synthetic kick-drum beat detection & BPM estimation
- Hardware Direct3D 11 device creation & 16-bit HDR render targets
- Compilation of all core shaders, native `.hlsl` scenes, transpiled `.stoy` Shadertoy shaders, and `.milk` presets
- Live GPU render smoke test across all 3 engines + Plane9 Dual-Layer Mashup mode

---

## Inspirations & Credits

FluxDrop is a tribute to the iconic audio visualizers, graphics pioneers, and open-source communities that shaped real-time music visualization. Massive respect and credit to every project we drew inspiration from:

- **[MilkDrop & MilkDrop 2 / 3](https://www.geisswerks.com/milkdrop/)** — Created by **Ryan Geiss** and sustained by an incredible preset-authoring community. MilkDrop pioneered the GPU feedback-warp loop, dual-speed audio attenuation (`bass_att`, `mid_att`, `treb_att`), video echo, and the timeless `.milk` preset format that inspired both FluxDrop's feedback scenes and native `.milk` engine.
- **[BeatDrop Music Visualizer](https://github.com/OfficialIncubo/BeatDrop-Music-Visualizer)** — Inspired FluxDrop's standalone, system-audio-reactive workflow, instant hotkey ergonomics, and modern MilkDrop feel without needing a legacy media player plugin.
- **[projectM](https://github.com/projectM-visualizer/projectm)** — The legendary open-source MilkDrop reimplementation and community that keeps classic `.milk` presets alive across modern platforms.
- **[Plane9](https://www.plane9.com/)** — Inspired FluxDrop's crisp 3D geometric scenes (tunnels, starfields, horizons, monoliths), clean living-room fullscreen polish, and **live dual-scene layering / combining**.
- **[Shadertoy](https://www.shadertoy.com/)** — Created by **Inigo Quilez** & **Pol Jeremias**. Inspired our `512×2` audio texture layout, `iChannel0`/`iChannel1` Shadertoy compatibility layer, and cosine color palette math (`palette()`).
- **[AMD FidelityFX CAS (Contrast Adaptive Sharpening)](https://gpuopen.com/fidelityfx-cas/)** — Inspired the lightweight 5-tap contrast-adaptive sharpening pass that keeps 1080p/1440p internal renders crisp when upscaled to a 4K Samsung TV.
- **[ACES Filmic Tone Mapping](https://knarkowicz.wordpress.com/2016/01/06/aces-filmic-tone-mapping-curve/)** — Krzysztof Narkowicz's fast ACES curve used to deliver punchy neon highlights and deep OLED/QLED blacks.

---

## License

Released under the [MIT License](LICENSE). Built for fun, experimentation, and loud music on big screens.

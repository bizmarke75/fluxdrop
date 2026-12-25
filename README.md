# FluxDrop

**Lightweight, ultra-responsive 4K music visualizer inspired by BeatDrop (MilkDrop) and Plane9 — custom-tuned for Intel Core i5-1135G7 + Intel Iris Xe Graphics driving a 4K Samsung TV.**

## Highlights

- **Pure Native Win64 C++20 + DirectX 11 + WASAPI Loopback** — zero browser/Electron bloat, tiny footprint (< 40 MB RAM, < 3% CPU), instant launch, compiled with `/O2 /GL /arch:AVX2`.
- **Iris Xe 4K Hybrid Pipeline** — renders heavy liquid feedback warps and 3D scenes in **16-bit half-float (`R16G16B16A16_FLOAT`)** (zero dark-gradient banding on big 4K Samsung QLED/OLED TVs) with **Auto Dynamic Resolution Scaling (DRS)** targeting a locked 60 FPS, upscaled with **CAS-style adaptive sharpening** + **ACES filmic tone mapping** + **native 3840×2160 crisp audio overlays**.
- **Zero-Setup System Audio Capture** — captures whatever is playing on Windows via WASAPI Loopback (`Pro Audio` MMCSS priority) and automatically follows output switches (e.g., laptop speakers → Samsung TV HDMI audio). Includes a 1024-pt FFT, MilkDrop-style dual-speed AGC (`bass_att` / `mid_att` / `treb_att`), spectral-flux beat detector, and live BPM tracker.
- **Dual-Display 4K TV + Laptop Control Deck** — automatically detects a connected 4K TV, throws pure borderless fullscreen visuals onto the TV (burn-in-safe auto-fading HUD, prevents sleep/screensaver), and opens the compact dark-mode Control Deck on your laptop screen.
- **14 Hot-Reloadable HLSL Scenes** (`scenes/*.hlsl`) — edit and save any `.hlsl` scene while running to see live updates without restarting.

## Built-In Scene Pack

| # | Scene | Category | Style |
|---|-------|----------|-------|
| 01 | **Solaris Vortex** | `FEEDBACK` | Classic MilkDrop swirling tunnel feedback + neon dual waveforms |
| 02 | **Kaleido Prism** | `FEEDBACK` | 8-fold mirror kaleidoscope stained-glass feedback |
| 03 | **Liquid Plasma** | `FEEDBACK` | Curl-flow oil-slick fluid trails + spectral filaments |
| 04 | **Crimson Signal** | `FEEDBACK` | High-contrast OLED obsidian/crimson/ember shockwave blades |
| 05 | **Spiral Nebula** | `FEEDBACK` | Logarithmic cosmic galaxy feedback + starburst trails |
| 06 | **Electric Lotus** | `FEEDBACK` | Sacred geometry counter-rotating mandala |
| 07 | **Synthwave Horizon** | `3D` | Plane9-style infinite neon grid, sliced sun & audio mountains |
| 08 | **Hyperdrive Tunnel** | `3D` | 3D hexagonal warp-core tunnel with beat turbo boost |
| 09 | **Quantum Starfield** | `3D` | Multi-layer parallax deep-space starfield & nebula |
| 10 | **Flux Core 3D** | `3D` | Iris Xe–tuned 3D raymarched gyroid torus with Fresnel glow |
| 11 | **BeatDrop Fractal** | `FEEDBACK` | Audio-orbiting Julia fractal with neon orbit traps |
| 12 | **Plasma Orbs** | `3D` | 3D-shaded liquid-mercury metaballs colliding on beat hits |
| 13 | **Aurora Ribbons** | `3D` | 5-layer northern lights curtains driven by 512-bin spectrum |
| 14 | **Spectrum Monolith** | `3D` | Reflective obsidian floor with 3D spectrum pillars & lasers |

## Hotkeys

| Key | Action |
|-----|--------|
| `Space` / `Right` | Next scene (smooth crossfade) |
| `Left` | Previous scene |
| `R` | Random scene |
| `L` | Lock / unlock auto-cycling |
| `F` / `Alt+Enter` / `Double-Click` | Toggle borderless fullscreen |
| `M` | Cycle display (instant throw between Laptop & 4K Samsung TV) |
| `C` / `Tab` | Show / hide Laptop Control Deck |
| `O` | Cycle Native-4K Audio Overlay (Off / Oscilloscope / Spectrum / Beat Reactor Ring) |
| `I` | Flash on-screen HUD (FPS, scene, resolution, BPM) |
| `0` / `1` / `2` / `3` / `4` | Render Scale: Auto DRS / 50% (1080p) / 67% (1440p) / 75% / 100% (4K) |
| `+` / `-` | Adjust audio sensitivity |
| `F5` | Force reload all `.hlsl` shaders |
| `Esc` | Exit fullscreen (or quit if windowed) |

## Build & Verify

```bat
build.bat
FluxDrop.exe --verify
```

Then double-click `FluxDrop.exe` (or run it from terminal) while playing music from Spotify, YouTube Music, FL Studio, or any app!

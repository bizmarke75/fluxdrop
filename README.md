# FluxDrop

**Lightweight, ultra-responsive 4K music visualizer uniting BeatDrop/MilkDrop `.milk` presets, Plane9-style 3D & Dual-Scene Mashup Layering, and Shadertoy GLSL audio shaders — custom-tuned for Intel Core i5-1135G7 + Intel Iris Xe Graphics driving a 4K Samsung TV.**

## Highlights

- **Pure Native Win64 C++20 + DirectX 11 + WASAPI Loopback** — zero browser/Electron bloat, tiny ~550 KB binary, < 45 MB RAM, instant launch, compiled with `/O2 /GL /arch:AVX2`.
- **Iris Xe 4K Hybrid Pipeline** — renders in **16-bit half-float (`R16G16B16A16_FLOAT`)** (zero dark-gradient banding on big 4K Samsung QLED/OLED TVs) with **Auto Dynamic Resolution Scaling (DRS)** locked to 60 FPS, **CAS adaptive sharpening**, **ACES filmic tone mapping**, and **native 3840×2160 crisp audio overlays**.
- **3 Compatible Visualizer Engines Built In (Zero Hardware Bloat):**
  1. **Native DX11 HLSL Scenes (`scenes/*.hlsl`)** — 14 built-in BeatDrop feedback warps & Plane9 3D scenes (hot-reloading!).
  2. **Shadertoy GLSL Drop-In Loader (`scenes/shadertoy/*.stoy` & `*.glsl`)** — load-time GLSL→HLSL auto-transpiler (`0 ms` runtime overhead) mapping `iResolution`, `iTime`, `iChannel0` (512×2 audio), and `iChannel1` (feedback). Includes 3 starter shaders.
  3. **Classic MilkDrop `.milk` Engine (`presets/*.milk`)** — native C++ `.milk` parser + fast per-frame expression VM (< 0.02 ms/frame) + single-pass DX11 MilkDrop core shader (zoom/rot/warp, video echo, 8 classic wave modes, custom shapes). Drop any BeatDrop/MilkDrop `.milk` packs straight into `presets/`!
- **Plane9-Style Dual-Scene Layering / Mashup Mode** — blend *any* two scenes together (e.g., a 3D Plane9 tunnel + a MilkDrop `.milk` feedback preset) in one composite pass with 5 blend modes (**Screen**, **Additive**, **Luma Key**, **Difference**, **Beat Pulse**). Layer B is lazily allocated and capped at 1080p on 4K TVs so Intel Iris Xe stays cool at 60 FPS!
- **Dual-Display 4K TV + Laptop Control Deck** — auto-detects your 4K Samsung TV, launches pure fullscreen on the TV, prevents sleep/screensaver, and opens the compact dark-mode Control Deck on your laptop screen.

## Dropping In More Visualizers

- **MilkDrop / BeatDrop packs:** Copy any `.milk` files (or subfolders of `.milk` files) into `presets/` and press `F5`!
- **Shadertoy audio shaders:** Save any Shadertoy `mainImage(...)` audio shader as `.stoy` or `.glsl` in `scenes/shadertoy/` and press `F5`!
- **Custom HLSL scenes:** Add or edit `.hlsl` files in `scenes/` — FluxDrop hot-reloads automatically on save.

## Hotkeys

| Key | Action |
|-----|--------|
| `Space` / `Right` / `Left` | Next / Previous scene (smooth crossfade) |
| `R` | Random scene |
| `B` | Toggle **Plane9 Mashup / Layer B** ON/OFF |
| `N` | Cycle **Layer B** scene |
| `V` | Cycle **Mashup Blend Mode** (Screen / Additive / Luma Key / Difference / Beat Pulse) |
| `L` | Lock / unlock auto-cycling |
| `F` / `Alt+Enter` / `Double-Click` | Toggle borderless fullscreen |
| `M` | Throw display between Laptop & 4K Samsung TV |
| `C` / `Tab` | Show / hide Laptop Control Deck |
| `O` | Cycle Native-4K Audio Overlay (Off / Oscilloscope / Spectrum / Beat Reactor Ring) |
| `I` | Flash burn-in-safe TV HUD (FPS, scene, resolution, BPM) |
| `0` / `1` / `2` / `3` / `4` | Render Scale: Auto DRS / 50% (1080p) / 67% (1440p) / 75% / 100% (4K) |
| `+` / `-` | Adjust audio sensitivity |
| `F5` | Force reload all HLSL, Shadertoy, and `.milk` presets |
| `Esc` | Exit fullscreen (or quit if windowed) |

## Build & Verify

```bat
build.bat
FluxDrop.exe --verify
```

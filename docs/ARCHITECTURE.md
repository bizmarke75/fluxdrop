# FluxDrop — Technical Architecture

This document details how FluxDrop achieves locked **60 FPS** at **4K (3840×2160)** on an integrated **Intel Iris Xe Graphics (80 EU)** GPU paired with an **11th Gen Intel Core i5-1135G7**, while remaining under **~660 KB** with zero external runtime dependencies.

---

## 1. Why Hybrid-4K Matters on Intel Iris Xe

An integrated GPU shares system memory bandwidth with the CPU. Rendering complex multi-sample feedback warps or 3D raymarching at native 3840×2160 (**8.29 million pixels/frame × 60 FPS = ~497 million pixels/second**) quickly saturates memory bandwidth on thin-and-light laptops.

FluxDrop solves this with a **3-stage Hybrid-4K Direct3D 11 pipeline**:

1. **16-Bit Half-Float Internal Canvas (`DXGI_FORMAT_R16G16B16A16_FLOAT`)**
   - Standard 8-bit feedback buffers suffer from visible staircase banding in dark glow trails on large 55"–75" 4K QLED/OLED TVs.
   - Using 16-bit half-float ping-pong render targets (`slotA_[2]` and `slotB_[2]`) gives smooth HDR decay, rich bloom accumulation, and zero banding while keeping internal pixel count flexible.
2. **Auto Dynamic Resolution Scaling (DRS)**
   - Tracks an exponential moving average of frame time (`emaFrameMs_`).
   - On a 4K TV, Auto DRS starts at **67% (2560×1440)** and smoothly adapts across `{50%, 60%, 67%, 75%, 100%}` if frame time crosses `18.6 ms` (step down) or stays comfortably below `13.5 ms` (step up).
   - On laptop displays (`≤ 1920×1080`), it runs at native **100%**.
3. **Native-4K Final Composite Pass (`kCompositePS`)**
   - Upscales the 16-bit internal canvas to the native **3840×2160** backbuffer using a lightweight **5-tap Contrast-Adaptive Sharpening (CAS-inspired)** filter.
   - Applies **ACES Filmic Tone Mapping**, an optional **OLED/QLED Deep-Black contrast floor**, and triangular dithering.
   - Composites **native 3840×2160 crisp audio overlays** (Oscilloscope, Mirrored Spectrum, or Circular Beat Reactor Ring) directly in the 4K pass so fine lines remain razor-sharp regardless of internal render scale.

---

## 2. Plane9-Style Dual-Scene Layering (Zero-Cost When Idle)

When Mashup / Layer B mode (`B`) is **OFF**:
- `slotLayer_` is **never allocated** (0 bytes of VRAM, 0 GPU passes).

When Mashup / Layer B mode is **ON**:
- `slotLayer_` is lazily allocated and capped at **1080p** when outputting to a 4K TV.
- Auto DRS automatically limits Layer A's upper scale step to **67% (1440p)** on 4K displays so rendering both scenes together stays inside the 16.6 ms (60 FPS) budget.
- All 5 blend modes (**Screen**, **Additive**, **Luma Key**, **Difference**, **Beat Pulse**) execute inside the existing `kCompositePS` pass — zero extra full-screen blit pass.

---

## 3. WASAPI Loopback & Real-Time Audio DSP (`src/audio_engine.cpp`)

- **Capture Thread:** Runs on a dedicated thread elevated via Windows MMCSS (`AvSetMmThreadCharacteristicsW(L"Pro Audio")`) using `AUDCLNT_STREAMFLAGS_LOOPBACK` with a 20 ms shared-mode buffer (~10 ms effective latency).
- **Automatic Output Switching:** Implements `IMMNotificationClient::OnDefaultDeviceChanged`. Switching audio from laptop speakers to the Samsung TV over HDMI automatically reconnects loopback capture with zero user intervention.
- **Format Support:** Handles `IEEE_FLOAT` 32-bit as well as `PCM` 16-bit and 32-bit stereo/multichannel streams seamlessly.
- **1024-pt Radix-2 Cooley-Tukey FFT:**
  - Precomputed Hann window, bit-reversal table, and cosine/sine twiddle tables (zero heap allocations per frame).
  - Maps FFT magnitudes onto **512 perceptually weighted logarithmic bins (24 Hz – 16.5 kHz)** with fast attack and smooth exponential release.
  - Applies a rising zero-crossing trigger search to the 512-sample time-domain waveform so oscilloscope lines stay visually locked.
- **Dual-Speed AGC & Spectral-Flux Beat Detection:**
  - Tracks fast instant band energies (`bass`, `mid`, `treb`, `vol`) alongside slow rolling baselines to produce classic MilkDrop attenuation ratios (`bass_att`, `mid_att`, `treb_att`).
  - Computes half-wave rectified positive spectral flux weighted toward kick/snare frequencies (25 Hz – 4.5 kHz) against a 43-frame adaptive mean + standard deviation threshold with a 200 ms refractory period and median inter-beat interval (IBI) BPM tracker.
  - Uploaded once per frame into a dynamic `512×2` `DXGI_FORMAT_R32_FLOAT` GPU texture (`tAudio`).

---

## 4. Native MilkDrop `.milk` Engine (`src/milk_engine.cpp`)

Rather than embedding a heavy OpenGL compatibility stack, FluxDrop parses `.milk` presets directly in C++:

- **Recursive-Descent Expression Compiler:** Parses `per_frame_init_*` and `per_frame_*` equations once at load time into an immutable AST supporting arithmetic, unary ops, power (`^`), conditionals (`if`, `above`, `below`, `equal`, `bnot`, `bor`, `band`), and math functions (`sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2`, `abs`, `sqrt`, `pow`, `exp`, `log`, `log10`, `sqr`, `min`, `max`, `int`, `sign`, `sigmoid`, `rand`).
- **Frame Evaluation:** Runs in **< 0.02 ms/frame** on the i5-1135G7, binding standard MilkDrop inputs (`time`, `fps`, `frame`, `bass`, `mid`, `treb`, `bass_att`, `mid_att`, `treb_att`) and outputting `cbMilk` (`b1`) to `scenes/_milkdrop_core.hlsl`.
- **Single-Pass DX11 MilkDrop Core Shader:** Implements coordinate zoom/rotation/stretch/translation, organic sinusoidal warp, mirrored video echo (`nVideoEchoOrientation` 0..3), 8 classic waveform modes (`nWaveMode` 0..7), up to 4 custom shapes (`shapecode_0..3`), inner/outer borders, and post-flags (`bDarkenCenter`, `bSolarize`, `bInvert`).

---

## 5. Shadertoy GLSL → HLSL Load-Time Transpiler (`src/shadertoy_compat.cpp`)

To support drop-in Shadertoy audio shaders with **0 ms runtime overhead**:

- At load time (and hot-reload), `.stoy` and `.glsl` files in `scenes/shadertoy/` are wrapped with `scenes/_shadertoy.hlsli` and transpiled to native HLSL `ps_5_0`:
  - Maps `iResolution`, `iTime`, `iTimeDelta`, `iFrame`, `iChannel0` (512×2 audio texture), and `iChannel1` (previous frame feedback).
  - Translates `texture()`/`texture2D()`, `texelFetch()`, `atan()`, `dFdx()`/`dFdy()`, GLSL single-scalar vector constructors (`vec3(0.0)` → `_v3(0.0)`), and automatically escapes common GLSL variable names that collide with HLSL reserved keywords (`line`, `point`, `sample`, `linear`).
  - Wraps `mainImage(out vec4 fragColor, in vec2 fragCoord)` into a Direct3D 11 `SV_TARGET` pixel shader entry point with Shadertoy's bottom-left coordinate convention.

---

## 6. Dual-Monitor 4K TV & Cursor Ergonomics

- Calls `SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)` on startup so 150%–300% Windows TV scaling never blurs the 4K swapchain.
- Calls `SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED)` while running so the TV never dims or sleeps mid-album.
- Uses per-window `WM_SETCURSOR` idle tracking instead of process-wide `ShowCursor(FALSE)` so the pointer auto-hides cleanly after 2 seconds on the fullscreen 4K TV while staying 100% visible and clickable on the Control Deck.

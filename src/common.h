#pragma once

#include <windows.h>
#include <cstdint>
#include <string>
#include <vector>
#include <array>
#include <algorithm>
#include <cmath>

namespace flux {

constexpr int kAudioTexWidth = 512;
constexpr int kAudioTexHeight = 2; // Row 0: Spectrum (0..1), Row 1: Waveform (-1..1)
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

enum class ScaleMode : int {
    AutoDRS = 0, // Targets locked 60 FPS on Iris Xe (adapts 50%..100%)
    Scale50 = 1, // 1080p internal on 4K TV
    Scale67 = 2, // 1440p internal on 4K TV (Sweet spot)
    Scale75 = 3, // 1620p internal on 4K TV
    Scale100 = 4 // Native 4K internal
};

enum class OverlayMode : int {
    Off = 0,
    Waveform = 1,
    MirrorSpectrum = 2,
    ReactorRing = 3,
    Count = 4
};

enum class BlendMode : int {
    Screen = 0,     // Luminous Plane9-style neon combine
    Additive = 1,   // High-energy glow mashup
    LumaKey = 2,    // Bright elements of Layer B float over Layer A
    Difference = 3, // Psychedelic MilkDrop mashup inversion
    BeatPulse = 4,  // Layer B pulses in dynamically on bass/beat hits
    Count = 5
};

enum class PaletteMode : int {
    Natural = 0,     // Original scene colors
    DeepCyber = 1,   // Electric cyan / violet / deep void
    CrimsonNoir = 2, // High-contrast obsidian / crimson / ember
    SolarGold = 3,   // Warm amber / magenta / gold
    EmeraldVoid = 4, // Deep teal / emerald neon
    Monochrome = 5,  // Crisp minimalist silver & deep black
    Count = 6
};

enum class SymmetryMode : int {
    Off = 0,
    MirrorX = 1,
    MirrorQuad = 2,
    Kaleido6 = 3,
    Kaleido8 = 4,
    Count = 5
};

enum class SpriteMode : int {
    Off = 0,
    FeedbackBurnIn = 1, // MilkDrop 3 style: sprites stamp into feedback trails!
    CrispFloat = 2,     // Floating 4K glowing sprites over scene
    Count = 3
};

enum class BgTexMode : int {
    Off = 0,
    BehindScene = 1,    // Portrait sits cleanly behind glowing visuals
    MilkWarpScreen = 2, // Classic MilkDrop sampler_pic screen glow through trails
    GhostOled = 3,      // Moody low-key dark portrait breathing in OLED blacks
    Count = 4
};

enum class SceneKind : int {
    NativeHlsl = 0,
    Shadertoy = 1,
    MilkDrop = 2,
    MilkDrop2 = 3 // .milk2 MilkDrop 3 double-preset mashup!
};

struct MonitorInfo {
    HMONITOR handle = nullptr;
    RECT rect = {};
    std::wstring name;
    std::wstring label;
    int width = 0;
    int height = 0;
    int refreshHz = 60;
    bool isPrimary = false;
    bool is4K = false;
};

struct AudioSnapshot {
    float bass = 0.0f;
    float mid = 0.0f;
    float treb = 0.0f;
    float vol = 0.0f;

    float bassAtt = 1.0f;
    float midAtt = 1.0f;
    float trebAtt = 1.0f;
    float volAtt = 1.0f;

    float beat = 0.0f;          // 0..1 sharp decaying beat pulse
    float beatPhase = 0.0f;     // 0..1 continuous rhythmic phase
    float bpm = 120.0f;         // Estimated BPM
    float centroid = 0.35f;     // Spectral brightness 0..1
    float energyPeak = 0.0f;    // Peak envelope
    bool beatTriggered = false; // True on exact frame of beat onset
    bool hasSignal = false;     // True when real audio is playing

    std::array<float, kAudioTexWidth> spectrum{};
    std::array<float, kAudioTexWidth> waveform{};
    std::wstring deviceName;
};

struct SceneMeta {
    std::wstring path;
    std::string filename;
    std::string name;
    std::string category; // "FEEDBACK", "3D", "SHADERTOY", "MILK", "MILK2"
    std::string accent;
    SceneKind kind = SceneKind::NativeHlsl;
    float defaultDecay = 0.92f;
    FILETIME lastWriteTime = {};
};

struct AppConfig {
    ScaleMode scaleMode = ScaleMode::AutoDRS;
    OverlayMode overlayMode = OverlayMode::Off; // Clean, uncluttered visuals by default (press O for 4K scope)
    float sensitivity = 1.25f;
    float trailCalmness = 0.88f; // 0.65 = crisp minimal, 1.00 = full long trails
    float transitionSeconds = 2.2f;
    float autoCycleSeconds = 30.0f;
    bool autoCycle = true;
    bool beatAutoSwitch = false;
    bool sceneLocked = false;
    bool showHud = true;
    bool showNowPlaying = true;
    bool oledDeepBlack = true;
    bool vsync = true;

    // Plane9 / MilkDrop 3 Dual-Scene Mashup
    bool mashupEnabled = false;
    BlendMode mashupBlend = BlendMode::Screen;
    float mashupMix = 0.60f;

    // MilkDrop 3 Live FX & Sprites
    PaletteMode paletteMode = PaletteMode::Natural;
    SymmetryMode symmetryMode = SymmetryMode::Off;
    SpriteMode spriteMode = SpriteMode::Off;
    int spriteStyle = 0; // 0..5 procedural sprites or 6+ custom PNGs from sprites/

    // Full-Screen Background Image / Portrait Layer (textures/)
    BgTexMode bgTexMode = BgTexMode::Off;
    int bgTexIndex = 0;
    float bgTexOpacity = 0.45f;
    bool bgTexBassWarp = true;

    int targetMonitorIndex = -1;
};

struct RuntimeStats {
    float fps = 60.0f;
    float frameMs = 16.6f;
    int outputWidth = 1920;
    int outputHeight = 1080;
    int internalWidth = 1280;
    int internalHeight = 720;
    float currentScale = 0.67f;
    std::string adapterName;
    std::string currentSceneName;
    std::string currentSceneCategory;
    bool mashupEnabled = false;
    std::string layerSceneName;
    std::string nowPlaying;
    float bpm = 120.0f;
    float bass = 0.0f;
    float mid = 0.0f;
    float treb = 0.0f;
    float beat = 0.0f;
    bool hasAudioSignal = false;
    std::wstring audioDeviceName;
};

inline std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring out(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), n);
    return out;
}

inline std::string WideToUtf8(const std::wstring& s) {
    if (s.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string out(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), n, nullptr, nullptr);
    return out;
}

} // namespace flux

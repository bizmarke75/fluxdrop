#include "common.h"
#include "audio_engine.h"
#include "renderer.h"
#include "control_deck.h"

#include <dwmapi.h>
#include <shellapi.h>
#include <fstream>
#include <sstream>
#include <iostream>
#include <iomanip>
#include <chrono>

using namespace flux;

namespace {

struct AppState {
    HWND visHwnd = nullptr;
    HINSTANCE hInst = nullptr;
    AudioEngine audio;
    Renderer renderer;
    ControlDeck deck;
    AppConfig config;
    std::vector<MonitorInfo> monitors;
    int activeMonitorIdx = 0;
    bool isFullscreen = false;
    RECT windowedRect{ 120, 80, 1240, 710 };
    std::wstring exeDir;
    std::wstring iniPath;
    float cycleTimer = 0.0f;
    float beatSwitchCooldown = 0.0f;
    float telemetryTimer = 0.0f;
    bool running = true;
};

AppState* gApp = nullptr;

std::wstring GetExeDirectory() {
    wchar_t buf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring s(buf);
    size_t pos = s.find_last_of(L"\\/");
    return (pos != std::wstring::npos) ? s.substr(0, pos) : L".";
}

BOOL CALLBACK MonitorEnumProc(HMONITOR hMon, HDC, LPRECT, LPARAM data) {
    auto* list = reinterpret_cast<std::vector<MonitorInfo>*>(data);
    MONITORINFOEXW mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hMon, &mi)) return TRUE;

    MonitorInfo info;
    info.handle = hMon;
    info.rect = mi.rcMonitor;
    info.width = mi.rcMonitor.right - mi.rcMonitor.left;
    info.height = mi.rcMonitor.bottom - mi.rcMonitor.top;
    info.name = mi.szDevice;
    info.isPrimary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
    info.is4K = (info.width >= 3840 || info.height >= 2160);

    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm)) {
        info.refreshHz = (int)dm.dmDisplayFrequency;
    }

    std::wostringstream lbl;
    lbl << L"Display " << (list->size() + 1) << L" (" << info.width << L"x" << info.height
        << L" @" << info.refreshHz << L"Hz)";
    if (info.is4K) lbl << L" [4K TV]";
    else if (info.isPrimary) lbl << L" [Laptop]";
    info.label = lbl.str();

    list->push_back(std::move(info));
    return TRUE;
}

void EnumerateMonitors(std::vector<MonitorInfo>& out) {
    out.clear();
    EnumDisplayMonitors(nullptr, nullptr, MonitorEnumProc, reinterpret_cast<LPARAM>(&out));
}

int ChoosePreferredTvMonitor(const std::vector<MonitorInfo>& mons) {
    // 1. Prefer any 4K secondary display (e.g., 4K Samsung TV)
    for (int i = 0; i < (int)mons.size(); ++i) {
        if (mons[i].is4K && !mons[i].isPrimary) return i;
    }
    // 2. Prefer any 4K display
    for (int i = 0; i < (int)mons.size(); ++i) {
        if (mons[i].is4K) return i;
    }
    // 3. Prefer any secondary external display
    for (int i = 0; i < (int)mons.size(); ++i) {
        if (!mons[i].isPrimary) return i;
    }
    return 0;
}

int FindPrimaryMonitor(const std::vector<MonitorInfo>& mons) {
    for (int i = 0; i < (int)mons.size(); ++i) {
        if (mons[i].isPrimary) return i;
    }
    return 0;
}

void SaveConfig(const AppConfig& cfg, const std::wstring& path) {
    std::ofstream out(path);
    if (!out) return;
    out << "scaleMode=" << (int)cfg.scaleMode << "\n"
        << "overlayMode=" << (int)cfg.overlayMode << "\n"
        << "sensitivity=" << cfg.sensitivity << "\n"
        << "autoCycle=" << (cfg.autoCycle ? 1 : 0) << "\n"
        << "beatAutoSwitch=" << (cfg.beatAutoSwitch ? 1 : 0) << "\n"
        << "oledDeepBlack=" << (cfg.oledDeepBlack ? 1 : 0) << "\n"
        << "showHud=" << (cfg.showHud ? 1 : 0) << "\n"
        << "vsync=" << (cfg.vsync ? 1 : 0) << "\n";
}

void LoadConfig(AppConfig& cfg, const std::wstring& path) {
    std::ifstream in(path);
    if (!in) return;
    std::string line;
    while (std::getline(in, line)) {
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq);
        std::string v = line.substr(eq + 1);
        try {
            if (k == "scaleMode") cfg.scaleMode = static_cast<ScaleMode>(std::clamp(std::stoi(v), 0, 4));
            else if (k == "overlayMode") cfg.overlayMode = static_cast<OverlayMode>(std::clamp(std::stoi(v), 0, (int)OverlayMode::Count - 1));
            else if (k == "sensitivity") cfg.sensitivity = std::clamp(std::stof(v), 0.25f, 4.0f);
            else if (k == "autoCycle") cfg.autoCycle = (std::stoi(v) != 0);
            else if (k == "beatAutoSwitch") cfg.beatAutoSwitch = (std::stoi(v) != 0);
            else if (k == "oledDeepBlack") cfg.oledDeepBlack = (std::stoi(v) != 0);
            else if (k == "showHud") cfg.showHud = (std::stoi(v) != 0);
            else if (k == "vsync") cfg.vsync = (std::stoi(v) != 0);
        } catch (...) {}
    }
}

void ApplyFullscreenState(AppState& app, bool fullscreen, int monitorIdx) {
    if (app.monitors.empty()) EnumerateMonitors(app.monitors);
    if (app.monitors.empty()) return;

    monitorIdx = std::clamp(monitorIdx, 0, (int)app.monitors.size() - 1);
    app.activeMonitorIdx = monitorIdx;
    const MonitorInfo& mon = app.monitors[monitorIdx];

    if (fullscreen) {
        if (!app.isFullscreen) {
            GetWindowRect(app.visHwnd, &app.windowedRect);
        }
        SetWindowLongPtrW(app.visHwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(app.visHwnd, HWND_TOP,
                     mon.rect.left, mon.rect.top,
                     mon.width, mon.height,
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        app.isFullscreen = true;
        ShowCursor(FALSE);
        app.renderer.FlashHud("4K FULLSCREEN: " + WideToUtf8(mon.label), 3.0f);
    } else {
        SetWindowLongPtrW(app.visHwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        int w = (std::min)(1280, (int)(mon.width * 0.82f));
        int h = (std::min)(720, (int)(mon.height * 0.82f));
        int x = mon.rect.left + (mon.width - w) / 2;
        int y = mon.rect.top + (mon.height - h) / 2;
        SetWindowPos(app.visHwnd, HWND_NOTOPMOST, x, y, w, h, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        app.isFullscreen = false;
        ShowCursor(TRUE);
    }

    RECT cr{};
    GetClientRect(app.visHwnd, &cr);
    app.renderer.Resize(cr.right - cr.left, cr.bottom - cr.top);
    app.deck.SyncFromConfig(app.renderer.GetActiveSceneIndex(), app.activeMonitorIdx, app.isFullscreen);
}

void SyncDeckSceneList(AppState& app) {
    std::vector<std::pair<std::string, std::string>> items;
    for (int i = 0; i < app.renderer.GetSceneCount(); ++i) {
        const SceneGpu* s = app.renderer.GetScene(i);
        if (s) items.emplace_back(s->meta.name, s->meta.category);
    }
    app.deck.PopulateScenes(items, app.renderer.GetActiveSceneIndex());
}

LRESULT CALLBACK VisWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (!gApp) return DefWindowProcW(hwnd, msg, wp, lp);
    AppState& app = *gApp;

    switch (msg) {
        case WM_SIZE:
            if (wp != SIZE_MINIMIZED) {
                app.renderer.Resize(LOWORD(lp), HIWORD(lp));
            }
            return 0;

        case WM_LBUTTONDBLCLK:
            ApplyFullscreenState(app, !app.isFullscreen, app.activeMonitorIdx);
            return 0;

        case WM_SYSKEYDOWN:
            if (wp == VK_RETURN && (lp & (1 << 29))) {
                ApplyFullscreenState(app, !app.isFullscreen, app.activeMonitorIdx);
                return 0;
            }
            break;

        case WM_KEYDOWN: {
            switch (wp) {
                case VK_SPACE:
                case VK_RIGHT:
                    app.renderer.NextScene(app.config.transitionSeconds);
                    app.cycleTimer = 0.0f;
                    app.deck.SyncFromConfig(app.renderer.GetActiveSceneIndex(), app.activeMonitorIdx, app.isFullscreen);
                    return 0;
                case VK_LEFT:
                    app.renderer.PrevScene(app.config.transitionSeconds);
                    app.cycleTimer = 0.0f;
                    app.deck.SyncFromConfig(app.renderer.GetActiveSceneIndex(), app.activeMonitorIdx, app.isFullscreen);
                    return 0;
                case 'R':
                    app.renderer.RandomScene(app.config.transitionSeconds);
                    app.cycleTimer = 0.0f;
                    app.deck.SyncFromConfig(app.renderer.GetActiveSceneIndex(), app.activeMonitorIdx, app.isFullscreen);
                    return 0;
                case 'L':
                    app.config.sceneLocked = !app.config.sceneLocked;
                    app.renderer.FlashHud(app.config.sceneLocked ? "SCENE LOCKED" : "AUTO-CYCLE UNLOCKED", 2.5f);
                    app.deck.SyncFromConfig(app.renderer.GetActiveSceneIndex(), app.activeMonitorIdx, app.isFullscreen);
                    return 0;
                case 'F':
                    ApplyFullscreenState(app, !app.isFullscreen, app.activeMonitorIdx);
                    return 0;
                case 'M': {
                    EnumerateMonitors(app.monitors);
                    app.deck.PopulateMonitors(app.monitors, app.activeMonitorIdx);
                    if (!app.monitors.empty()) {
                        int nextMon = (app.activeMonitorIdx + 1) % (int)app.monitors.size();
                        ApplyFullscreenState(app, app.isFullscreen || app.monitors[nextMon].is4K, nextMon);
                    }
                    return 0;
                }
                case 'C':
                case VK_TAB: {
                    bool show = !app.deck.IsVisible();
                    int primaryIdx = FindPrimaryMonitor(app.monitors);
                    const MonitorInfo* mon = (primaryIdx < (int)app.monitors.size()) ? &app.monitors[primaryIdx] : nullptr;
                    app.deck.Show(show, mon);
                    return 0;
                }
                case 'O': {
                    int nextOv = ((int)app.config.overlayMode + 1) % (int)OverlayMode::Count;
                    app.config.overlayMode = static_cast<OverlayMode>(nextOv);
                    static const char* kOvNames[] = { "4K OVERLAY: OFF", "4K OVERLAY: OSCILLOSCOPE", "4K OVERLAY: SPECTRUM", "4K OVERLAY: REACTOR RING" };
                    app.renderer.FlashHud(kOvNames[nextOv], 2.5f);
                    app.deck.SyncFromConfig(app.renderer.GetActiveSceneIndex(), app.activeMonitorIdx, app.isFullscreen);
                    SaveConfig(app.config, app.iniPath);
                    return 0;
                }
                case 'I':
                    app.config.showHud = true;
                    app.renderer.FlashHud("", 6.0f);
                    return 0;
                case '0':
                    app.config.scaleMode = ScaleMode::AutoDRS;
                    app.renderer.FlashHud("RENDER SCALE: AUTO DRS (60 FPS)", 2.5f);
                    app.deck.SyncFromConfig(app.renderer.GetActiveSceneIndex(), app.activeMonitorIdx, app.isFullscreen);
                    return 0;
                case '1':
                    app.config.scaleMode = ScaleMode::Scale50;
                    app.renderer.FlashHud("RENDER SCALE: 50% (1080P -> 4K)", 2.5f);
                    app.deck.SyncFromConfig(app.renderer.GetActiveSceneIndex(), app.activeMonitorIdx, app.isFullscreen);
                    return 0;
                case '2':
                    app.config.scaleMode = ScaleMode::Scale67;
                    app.renderer.FlashHud("RENDER SCALE: 67% (1440P SWEET SPOT)", 2.5f);
                    app.deck.SyncFromConfig(app.renderer.GetActiveSceneIndex(), app.activeMonitorIdx, app.isFullscreen);
                    return 0;
                case '3':
                    app.config.scaleMode = ScaleMode::Scale75;
                    app.renderer.FlashHud("RENDER SCALE: 75% (1620P -> 4K)", 2.5f);
                    app.deck.SyncFromConfig(app.renderer.GetActiveSceneIndex(), app.activeMonitorIdx, app.isFullscreen);
                    return 0;
                case '4':
                    app.config.scaleMode = ScaleMode::Scale100;
                    app.renderer.FlashHud("RENDER SCALE: 100% (NATIVE 4K)", 2.5f);
                    app.deck.SyncFromConfig(app.renderer.GetActiveSceneIndex(), app.activeMonitorIdx, app.isFullscreen);
                    return 0;
                case VK_OEM_PLUS:
                case VK_ADD:
                    app.config.sensitivity = std::clamp(app.config.sensitivity + 0.15f, 0.25f, 4.0f);
                    app.audio.SetSensitivity(app.config.sensitivity);
                    app.renderer.FlashHud("SENSITIVITY: " + std::to_string((int)(app.config.sensitivity * 100)) + "%", 2.0f);
                    app.deck.SyncFromConfig(app.renderer.GetActiveSceneIndex(), app.activeMonitorIdx, app.isFullscreen);
                    return 0;
                case VK_OEM_MINUS:
                case VK_SUBTRACT:
                    app.config.sensitivity = std::clamp(app.config.sensitivity - 0.15f, 0.25f, 4.0f);
                    app.audio.SetSensitivity(app.config.sensitivity);
                    app.renderer.FlashHud("SENSITIVITY: " + std::to_string((int)(app.config.sensitivity * 100)) + "%", 2.0f);
                    app.deck.SyncFromConfig(app.renderer.GetActiveSceneIndex(), app.activeMonitorIdx, app.isFullscreen);
                    return 0;
                case VK_F5:
                    app.renderer.ForceReloadAll();
                    SyncDeckSceneList(app);
                    return 0;
                case VK_ESCAPE:
                    if (app.isFullscreen) {
                        ApplyFullscreenState(app, false, app.activeMonitorIdx);
                    } else {
                        app.running = false;
                        PostQuitMessage(0);
                    }
                    return 0;
            }
            break;
        }

        case WM_CLOSE:
        case WM_DESTROY:
            app.running = false;
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int RunSelfVerify(const std::wstring& exeDir) {
    // Attach parent console so CLI runs see full verification output
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        FILE* fOut = nullptr;
        freopen_s(&fOut, "CONOUT$", "w", stdout);
        freopen_s(&fOut, "CONOUT$", "w", stderr);
    }

    std::ostringstream report;
    report << "=== FLUXDROP SELF-VERIFICATION SUITE ===\n";

    bool allPass = true;

    // 1. Test Audio DSP: 1024-pt FFT frequency accuracy + 120 BPM beat detector
    {
        AudioEngine dsp;
        dsp.SetSensitivity(1.2f);
        AudioSnapshot snap{};
        const float sr = 48000.0f;
        const int hop = 800; // 60 Hz frames
        std::vector<float> buf(hop);

        int beatsDetected = 0;
        float peakBass = 0.0f;
        float tGlobal = 0.0f;
        // Simulate 4 seconds of 120 BPM punchy kick + 440Hz synth
        for (int frame = 0; frame < 240; ++frame) {
            for (int n = 0; n < hop; ++n) {
                float t = tGlobal + (float)n / sr;
                float beatMod = std::fmod(t, 0.5f); // 120 BPM = every 0.5s
                float kickEnv = std::exp(-beatMod * 26.0f);
                float kickFreq = 52.0f + 95.0f * std::exp(-beatMod * 35.0f);
                float kick = std::sin(kTwoPi * kickFreq * beatMod) * kickEnv * 0.85f;
                float tone = std::sin(kTwoPi * 440.0f * t) * 0.12f;
                buf[n] = kick + tone;
            }
            tGlobal += (float)hop / sr;
            dsp.ProcessPcmForTest(buf.data(), buf.size(), sr, 1.0f / 60.0f, snap);
            if (snap.beatTriggered) ++beatsDetected;
            if (snap.bass > peakBass) peakBass = snap.bass;
        }

        bool dspOk = (beatsDetected >= 5 && beatsDetected <= 10 && peakBass > 0.45f && snap.bpm >= 100.0f && snap.bpm <= 140.0f);
        report << "Audio DSP (1024-pt FFT + 120 BPM Kick Onset): " << (dspOk ? "PASS" : "FAIL")
               << " (beats=" << beatsDetected << ", estBPM=" << (int)(snap.bpm + 0.5f)
               << ", peakBass=" << std::fixed << std::setprecision(2) << peakBass << ")\n";
        if (!dspOk) allPass = false;
    }

    // 2. Test Direct3D 11 Device + Core Shaders + All 14 HLSL Scenes + GPU Smoke Render
    {
        Renderer r;
        std::string gpuReport;
        bool gpuOk = r.InitializeHeadlessForVerify(exeDir + L"\\scenes", gpuReport);
        report << gpuReport;
        if (!gpuOk) allPass = false;
    }

    report << "=== OVERALL STATUS: " << (allPass ? "ALL CHECKS PASSED" : "FAILED") << " ===\n";

    std::string finalStr = report.str();
    std::cout << finalStr << std::flush;

    // Also write verify_report.txt so non-console invocation can inspect cleanly
    std::ofstream logOut(exeDir + L"\\build\\verify_report.txt");
    if (logOut) logOut << finalStr;

    return allPass ? 0 : 1;
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR cmdLine, int) {
    // Critical for crisp native 3840x2160 on 4K Samsung TV regardless of Windows DPI scaling
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    std::wstring exeDir = GetExeDirectory();
    if (cmdLine && std::wstring(cmdLine).find(L"--verify") != std::wstring::npos) {
        return RunSelfVerify(exeDir);
    }

    // Prevent display sleep / screensaver while visualizing on the 4K TV
    SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED);

    AppState app;
    gApp = &app;
    app.hInst = hInst;
    app.exeDir = exeDir;
    app.iniPath = exeDir + L"\\fluxdrop_settings.ini";
    LoadConfig(app.config, app.iniPath);

    EnumerateMonitors(app.monitors);
    int tvMonIdx = ChoosePreferredTvMonitor(app.monitors);
    int laptopMonIdx = FindPrimaryMonitor(app.monitors);
    bool hasExternalTv = (app.monitors.size() > 1);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = VisWndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = L"FluxDropVisualizerWindow";
    RegisterClassExW(&wc);

    int initW = 1120, initH = 630;
    int initX = CW_USEDEFAULT, initY = CW_USEDEFAULT;
    if (!app.monitors.empty()) {
        const auto& m = app.monitors[laptopMonIdx];
        initW = (std::min)(1120, (int)(m.width * 0.82f));
        initH = (std::min)(630, (int)(m.height * 0.82f));
        initX = m.rect.left + (m.width - initW) / 2;
        initY = m.rect.top + (m.height - initH) / 2;
    }

    app.visHwnd = CreateWindowExW(
        0, wc.lpszClassName, L"FluxDrop — 4K Audio Visualizer",
        WS_OVERLAPPEDWINDOW,
        initX, initY, initW, initH,
        nullptr, nullptr, hInst, nullptr);

    if (!app.visHwnd) return 1;

    BOOL dark = TRUE;
    DwmSetWindowAttribute(app.visHwnd, 20, &dark, sizeof(dark));

    ShowWindow(app.visHwnd, SW_SHOW);

    RECT cr{};
    GetClientRect(app.visHwnd, &cr);
    if (!app.renderer.Initialize(app.visHwnd, cr.right - cr.left, cr.bottom - cr.top, exeDir + L"\\scenes")) {
        MessageBoxW(app.visHwnd, L"Failed to initialize Direct3D 11 renderer.", L"FluxDrop Error", MB_ICONERROR);
        return 1;
    }

    app.audio.SetSensitivity(app.config.sensitivity);
    app.audio.Start();

    // Create Laptop Control Deck
    ControlCallbacks cbs;
    cbs.onSelectScene = [&](int idx) {
        app.renderer.SwitchToScene(idx, app.config.transitionSeconds);
        app.cycleTimer = 0.0f;
    };
    cbs.onPrevScene = [&]() {
        app.renderer.PrevScene(app.config.transitionSeconds);
        app.cycleTimer = 0.0f;
        app.deck.SyncFromConfig(app.renderer.GetActiveSceneIndex(), app.activeMonitorIdx, app.isFullscreen);
    };
    cbs.onNextScene = [&]() {
        app.renderer.NextScene(app.config.transitionSeconds);
        app.cycleTimer = 0.0f;
        app.deck.SyncFromConfig(app.renderer.GetActiveSceneIndex(), app.activeMonitorIdx, app.isFullscreen);
    };
    cbs.onRandomScene = [&]() {
        app.renderer.RandomScene(app.config.transitionSeconds);
        app.cycleTimer = 0.0f;
        app.deck.SyncFromConfig(app.renderer.GetActiveSceneIndex(), app.activeMonitorIdx, app.isFullscreen);
    };
    cbs.onReloadShaders = [&]() {
        app.renderer.ForceReloadAll();
        SyncDeckSceneList(app);
    };
    cbs.onSelectMonitor = [&](int idx) {
        bool goFull = app.isFullscreen || (idx < (int)app.monitors.size() && app.monitors[idx].is4K);
        ApplyFullscreenState(app, goFull, idx);
    };
    cbs.onToggleFullscreen = [&]() {
        ApplyFullscreenState(app, !app.isFullscreen, app.activeMonitorIdx);
    };
    cbs.onConfigChanged = [&]() {
        app.audio.SetSensitivity(app.config.sensitivity);
        SaveConfig(app.config, app.iniPath);
    };

    app.deck.Create(hInst, app.visHwnd, &app.config, std::move(cbs));
    SyncDeckSceneList(app);
    app.deck.PopulateMonitors(app.monitors, hasExternalTv ? tvMonIdx : laptopMonIdx);

    // Dual-screen magic: if 4K Samsung TV is connected, launch pure fullscreen on TV + Deck on laptop!
    if (hasExternalTv) {
        ApplyFullscreenState(app, true, tvMonIdx);
        app.deck.Show(true, &app.monitors[laptopMonIdx]);
    } else {
        app.activeMonitorIdx = laptopMonIdx;
        app.deck.SyncFromConfig(app.renderer.GetActiveSceneIndex(), app.activeMonitorIdx, false);
    }

    using Clock = std::chrono::steady_clock;
    auto prevTime = Clock::now();
    AudioSnapshot audioSnap{};
    RuntimeStats stats{};

    MSG msg{};
    while (app.running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                app.running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!app.running) break;

        auto now = Clock::now();
        float dt = std::chrono::duration<float>(now - prevTime).count();
        prevTime = now;
        dt = std::clamp(dt, 0.001f, 0.1f);

        app.audio.UpdateFrame(dt, audioSnap);

        // Auto-cycle or beat-triggered scene transitions
        if (!app.config.sceneLocked) {
            if (app.config.autoCycle) {
                app.cycleTimer += dt;
                if (app.cycleTimer >= app.config.autoCycleSeconds) {
                    app.cycleTimer = 0.0f;
                    app.renderer.NextScene(app.config.transitionSeconds);
                    app.deck.SyncFromConfig(app.renderer.GetActiveSceneIndex(), app.activeMonitorIdx, app.isFullscreen);
                }
            }
            if (app.config.beatAutoSwitch) {
                app.beatSwitchCooldown += dt;
                if (app.beatSwitchCooldown >= 14.0f && audioSnap.beatTriggered && audioSnap.bass > 0.9f) {
                    app.beatSwitchCooldown = 0.0f;
                    app.cycleTimer = 0.0f;
                    app.renderer.RandomScene(app.config.transitionSeconds * 0.75f);
                    app.deck.SyncFromConfig(app.renderer.GetActiveSceneIndex(), app.activeMonitorIdx, app.isFullscreen);
                }
            }
        }

        app.renderer.RenderFrame(dt, audioSnap, app.config, stats);

        app.telemetryTimer += dt;
        if (app.telemetryTimer >= 0.22f) {
            app.telemetryTimer = 0.0f;
            app.deck.UpdateTelemetry(stats);
        }
    }

    SaveConfig(app.config, app.iniPath);
    ShowCursor(TRUE);
    app.deck.Destroy();
    app.audio.Stop();
    app.renderer.Shutdown();
    SetThreadExecutionState(ES_CONTINUOUS);
    gApp = nullptr;
    return 0;
}

#include "control_deck.h"

#include <commctrl.h>
#include <dwmapi.h>
#include <sstream>
#include <iomanip>

namespace flux {

namespace {

enum ControlIds : int {
    ID_LIST_SCENES = 1001,
    ID_BTN_PREV,
    ID_BTN_NEXT,
    ID_BTN_RANDOM,
    ID_BTN_RELOAD,
    ID_COMBO_MONITOR,
    ID_BTN_FULLSCREEN,
    ID_COMBO_SCALE,
    ID_COMBO_OVERLAY,
    ID_SLIDER_SENS,
    ID_CHK_MASHUP,
    ID_COMBO_LAYERB,
    ID_COMBO_BLEND,
    ID_SLIDER_MIX,
    ID_CHK_AUTOCYCLE,
    ID_CHK_LOCK,
    ID_CHK_BEATSWITCH,
    ID_CHK_OLED,
    ID_CHK_HUD,
    ID_CHK_VSYNC
};

constexpr COLORREF kColBg = RGB(16, 20, 29);
constexpr COLORREF kColPanel = RGB(24, 30, 44);
constexpr COLORREF kColText = RGB(224, 236, 248);
constexpr COLORREF kColAccent = RGB(56, 212, 255);

} // namespace

ControlDeck::ControlDeck() = default;

ControlDeck::~ControlDeck() {
    Destroy();
}

bool ControlDeck::Create(HINSTANCE hInst, HWND ownerVisHwnd, AppConfig* cfg, ControlCallbacks cbs) {
    hInst_ = hInst;
    ownerHwnd_ = ownerVisHwnd;
    cfg_ = cfg;
    cbs_ = std::move(cbs);

    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_BAR_CLASSES | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    bgBrush_ = CreateSolidBrush(kColBg);
    panelBrush_ = CreateSolidBrush(kColPanel);
    fontUi_ = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                          OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    fontBold_ = CreateFontW(-15, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    fontMono_ = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProcStatic;
    wc.hInstance = hInst_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = bgBrush_;
    wc.lpszClassName = L"FluxDropControlDeckClass";
    RegisterClassExW(&wc);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rc{ 0, 0, 446, 706 };
    AdjustWindowRect(&rc, style, FALSE);

    hwnd_ = CreateWindowExW(
        0,
        wc.lpszClassName,
        L"FluxDrop — 4K Control Deck",
        style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        nullptr, nullptr, hInst_, this);

    if (!hwnd_) return false;

    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd_, 20, &dark, sizeof(dark));

    CreateControls();
    return true;
}

void ControlDeck::Destroy() {
    if (hwnd_) { DestroyWindow(hwnd_); hwnd_ = nullptr; }
    if (fontUi_) { DeleteObject(fontUi_); fontUi_ = nullptr; }
    if (fontBold_) { DeleteObject(fontBold_); fontBold_ = nullptr; }
    if (fontMono_) { DeleteObject(fontMono_); fontMono_ = nullptr; }
    if (bgBrush_) { DeleteObject(bgBrush_); bgBrush_ = nullptr; }
    if (panelBrush_) { DeleteObject(panelBrush_); panelBrush_ = nullptr; }
}

void ControlDeck::CreateControls() {
    auto addLabel = [&](const wchar_t* text, int x, int y, int w, int h, HFONT fnt = nullptr) -> HWND {
        HWND hWnd = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_LEFT,
                                    x, y, w, h, hwnd_, nullptr, hInst_, nullptr);
        SendMessageW(hWnd, WM_SETFONT, (WPARAM)(fnt ? fnt : fontUi_), TRUE);
        return hWnd;
    };
    auto addBtn = [&](const wchar_t* text, int id, int x, int y, int w, int h) -> HWND {
        HWND hWnd = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                    x, y, w, h, hwnd_, (HMENU)(intptr_t)id, hInst_, nullptr);
        SendMessageW(hWnd, WM_SETFONT, (WPARAM)fontUi_, TRUE);
        return hWnd;
    };
    auto addCheck = [&](const wchar_t* text, int id, int x, int y, int w, int h) -> HWND {
        HWND hWnd = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                    x, y, w, h, hwnd_, (HMENU)(intptr_t)id, hInst_, nullptr);
        SendMessageW(hWnd, WM_SETFONT, (WPARAM)fontUi_, TRUE);
        return hWnd;
    };

    int y = 10;
    addLabel(L"FLUXDROP  //  HLSL + SHADERTOY + MILKDROP + MASHUP", 14, y, 420, 20, fontBold_);
    y += 24;

    addLabel(L"Active Scene (Layer A) — drop .hlsl, .stoy/.glsl, or .milk files:", 14, y, 420, 16);
    y += 18;
    listScenes_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", nullptr,
                                  WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
                                  14, y, 418, 178, hwnd_, (HMENU)ID_LIST_SCENES, hInst_, nullptr);
    SendMessageW(listScenes_, WM_SETFONT, (WPARAM)fontMono_, TRUE);
    y += 184;

    addBtn(L"< Prev", ID_BTN_PREV, 14, y, 98, 26);
    addBtn(L"Next >", ID_BTN_NEXT, 118, y, 98, 26);
    addBtn(L"Random", ID_BTN_RANDOM, 222, y, 98, 26);
    addBtn(L"Reload F5", ID_BTN_RELOAD, 326, y, 106, 26);
    y += 34;

    // Plane9-style Dual-Scene Mashup Section
    chkMashup_ = addCheck(L"Plane9 Mashup Layer B (B)", ID_CHK_MASHUP, 14, y, 200, 20);
    addLabel(L"Blend Mode (V):", 226, y + 2, 110, 16);
    lblMixVal_ = addLabel(L"Mix 65%", 370, y + 2, 62, 16, fontMono_);
    y += 22;

    comboLayerB_ = CreateWindowExW(0, L"COMBOBOX", nullptr,
                                   WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                                   14, y, 204, 220, hwnd_, (HMENU)ID_COMBO_LAYERB, hInst_, nullptr);
    SendMessageW(comboLayerB_, WM_SETFONT, (WPARAM)fontUi_, TRUE);

    comboBlend_ = CreateWindowExW(0, L"COMBOBOX", nullptr,
                                  WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                  226, y, 206, 160, hwnd_, (HMENU)ID_COMBO_BLEND, hInst_, nullptr);
    SendMessageW(comboBlend_, WM_SETFONT, (WPARAM)fontUi_, TRUE);
    SendMessageW(comboBlend_, CB_ADDSTRING, 0, (LPARAM)L"Screen (Plane9 Glow)");
    SendMessageW(comboBlend_, CB_ADDSTRING, 0, (LPARAM)L"Additive (High Energy)");
    SendMessageW(comboBlend_, CB_ADDSTRING, 0, (LPARAM)L"Luma Key (Float Brights)");
    SendMessageW(comboBlend_, CB_ADDSTRING, 0, (LPARAM)L"Difference (Psychedelic)");
    SendMessageW(comboBlend_, CB_ADDSTRING, 0, (LPARAM)L"Beat Pulse (Bass Surge)");
    y += 28;

    sliderMix_ = CreateWindowExW(0, TRACKBAR_CLASSW, nullptr,
                                 WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS,
                                 10, y, 424, 22, hwnd_, (HMENU)ID_SLIDER_MIX, hInst_, nullptr);
    SendMessageW(sliderMix_, TBM_SETRANGE, TRUE, MAKELONG(10, 100));
    SendMessageW(sliderMix_, TBM_SETPOS, TRUE, 65);
    y += 28;

    // Target Display (4K Samsung TV / Laptop)
    addLabel(L"Target Display (4K Samsung TV / Laptop):", 14, y, 280, 16);
    y += 18;
    comboMonitor_ = CreateWindowExW(0, L"COMBOBOX", nullptr,
                                    WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                                    14, y, 292, 160, hwnd_, (HMENU)ID_COMBO_MONITOR, hInst_, nullptr);
    SendMessageW(comboMonitor_, WM_SETFONT, (WPARAM)fontUi_, TRUE);
    btnFullscreen_ = addBtn(L"Fullscreen (F)", ID_BTN_FULLSCREEN, 314, y - 1, 118, 25);
    y += 32;

    // Iris Xe Scale + Native 4K Overlay
    addLabel(L"Iris Xe Render Scale:", 14, y, 200, 16);
    addLabel(L"Native-4K Audio Overlay:", 226, y, 200, 16);
    y += 18;

    comboScale_ = CreateWindowExW(0, L"COMBOBOX", nullptr,
                                  WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                  14, y, 204, 160, hwnd_, (HMENU)ID_COMBO_SCALE, hInst_, nullptr);
    SendMessageW(comboScale_, WM_SETFONT, (WPARAM)fontUi_, TRUE);
    SendMessageW(comboScale_, CB_ADDSTRING, 0, (LPARAM)L"Auto DRS (Locked 60 FPS)");
    SendMessageW(comboScale_, CB_ADDSTRING, 0, (LPARAM)L"50% (1080p -> 4K)");
    SendMessageW(comboScale_, CB_ADDSTRING, 0, (LPARAM)L"67% (1440p Sweet Spot)");
    SendMessageW(comboScale_, CB_ADDSTRING, 0, (LPARAM)L"75% (1620p -> 4K)");
    SendMessageW(comboScale_, CB_ADDSTRING, 0, (LPARAM)L"100% (Native 4K)");

    comboOverlay_ = CreateWindowExW(0, L"COMBOBOX", nullptr,
                                    WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                    226, y, 206, 160, hwnd_, (HMENU)ID_COMBO_OVERLAY, hInst_, nullptr);
    SendMessageW(comboOverlay_, WM_SETFONT, (WPARAM)fontUi_, TRUE);
    SendMessageW(comboOverlay_, CB_ADDSTRING, 0, (LPARAM)L"Off (Pure Scene)");
    SendMessageW(comboOverlay_, CB_ADDSTRING, 0, (LPARAM)L"4K Oscilloscope");
    SendMessageW(comboOverlay_, CB_ADDSTRING, 0, (LPARAM)L"4K Mirror Spectrum");
    SendMessageW(comboOverlay_, CB_ADDSTRING, 0, (LPARAM)L"4K Beat Reactor Ring");
    y += 30;

    // Audio Sensitivity
    addLabel(L"Audio Sensitivity / Reactivity:", 14, y, 240, 16);
    lblSensVal_ = addLabel(L"1.15x", 374, y, 58, 16, fontMono_);
    y += 18;
    sliderSens_ = CreateWindowExW(0, TRACKBAR_CLASSW, nullptr,
                                  WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS,
                                  10, y, 424, 22, hwnd_, (HMENU)ID_SLIDER_SENS, hInst_, nullptr);
    SendMessageW(sliderSens_, TBM_SETRANGE, TRUE, MAKELONG(40, 300));
    SendMessageW(sliderSens_, TBM_SETPOS, TRUE, 115);
    y += 28;

    // Checkboxes
    chkAutoCycle_  = addCheck(L"Auto-Cycle (30s)", ID_CHK_AUTOCYCLE, 14, y, 200, 20);
    chkLock_       = addCheck(L"Lock Scene (L)", ID_CHK_LOCK, 226, y, 200, 20);
    y += 22;
    chkBeatSwitch_ = addCheck(L"Beat Drop Switch", ID_CHK_BEATSWITCH, 14, y, 200, 20);
    chkOled_       = addCheck(L"OLED/QLED Deep Black", ID_CHK_OLED, 226, y, 200, 20);
    y += 22;
    chkHud_        = addCheck(L"Auto-Fade TV HUD (I)", ID_CHK_HUD, 14, y, 200, 20);
    chkVsync_      = addCheck(L"VSync 60Hz Lock", ID_CHK_VSYNC, 226, y, 200, 20);
    y += 28;

    // Live Telemetry Box
    lblTelemetry_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"STATIC",
                                    L"Initializing telemetry...",
                                    WS_CHILD | WS_VISIBLE | SS_LEFT,
                                    14, y, 418, 82, hwnd_, nullptr, hInst_, nullptr);
    SendMessageW(lblTelemetry_, WM_SETFONT, (WPARAM)fontMono_, TRUE);
    y += 88;

    addLabel(L"Keys: Space=Next  B=Mashup  N=LayerB  V=Blend  M=TV  F=Full  O=4K Scope", 14, y, 422, 18);
}

void ControlDeck::Show(bool visible, const MonitorInfo* placeOnMonitor, bool floatOnTop) {
    if (!hwnd_) return;
    if (visible) {
        RECT wr{};
        GetWindowRect(hwnd_, &wr);
        int w = wr.right - wr.left;
        int h = wr.bottom - wr.top;
        HWND zOrder = floatOnTop ? HWND_TOPMOST : HWND_NOTOPMOST;
        UINT flags = SWP_NOSIZE | SWP_SHOWWINDOW;
        int x = wr.left, y = wr.top;
        if (placeOnMonitor) {
            x = placeOnMonitor->rect.left + ((placeOnMonitor->width - w) / 2);
            y = placeOnMonitor->rect.top + ((placeOnMonitor->height - h) / 2);
        } else {
            flags |= SWP_NOMOVE;
        }
        SetWindowPos(hwnd_, zOrder, x, y, 0, 0, flags);
        ShowWindow(hwnd_, SW_SHOW);
        SetForegroundWindow(hwnd_);
    } else {
        ShowWindow(hwnd_, SW_HIDE);
        if (ownerHwnd_) SetForegroundWindow(ownerHwnd_);
    }
}

bool ControlDeck::IsVisible() const {
    return hwnd_ && IsWindowVisible(hwnd_);
}

void ControlDeck::PopulateScenes(const std::vector<std::pair<std::string, std::string>>& scenes, int activeIndex, int layerIndex) {
    if (!listScenes_ || !comboLayerB_) return;
    updatingUi_ = true;
    SendMessageW(listScenes_, LB_RESETCONTENT, 0, 0);
    SendMessageW(comboLayerB_, CB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < scenes.size(); ++i) {
        std::ostringstream oss;
        oss << std::setw(2) << std::setfill('0') << (i + 1) << "  "
            << std::left << std::setw(22) << std::setfill(' ') << scenes[i].first
            << " [" << scenes[i].second << "]";
        std::wstring ws = Utf8ToWide(oss.str());
        SendMessageW(listScenes_, LB_ADDSTRING, 0, (LPARAM)ws.c_str());

        std::wstring shortLabel = Utf8ToWide(scenes[i].first + " [" + scenes[i].second + "]");
        SendMessageW(comboLayerB_, CB_ADDSTRING, 0, (LPARAM)shortLabel.c_str());
    }
    if (activeIndex >= 0 && activeIndex < (int)scenes.size()) {
        SendMessageW(listScenes_, LB_SETCURSEL, activeIndex, 0);
    }
    if (layerIndex >= 0 && layerIndex < (int)scenes.size()) {
        SendMessageW(comboLayerB_, CB_SETCURSEL, layerIndex, 0);
    }
    updatingUi_ = false;
}

void ControlDeck::PopulateMonitors(const std::vector<MonitorInfo>& monitors, int activeIndex) {
    if (!comboMonitor_) return;
    updatingUi_ = true;
    SendMessageW(comboMonitor_, CB_RESETCONTENT, 0, 0);
    for (const auto& m : monitors) {
        SendMessageW(comboMonitor_, CB_ADDSTRING, 0, (LPARAM)m.label.c_str());
    }
    if (activeIndex >= 0 && activeIndex < (int)monitors.size()) {
        SendMessageW(comboMonitor_, CB_SETCURSEL, activeIndex, 0);
    }
    updatingUi_ = false;
}

void ControlDeck::SyncFromConfig(int activeSceneIdx, int layerSceneIdx, int activeMonitorIdx, bool isFullscreen) {
    if (!hwnd_ || !cfg_) return;
    updatingUi_ = true;

    if (activeSceneIdx >= 0) SendMessageW(listScenes_, LB_SETCURSEL, activeSceneIdx, 0);
    if (layerSceneIdx >= 0) SendMessageW(comboLayerB_, CB_SETCURSEL, layerSceneIdx, 0);
    if (activeMonitorIdx >= 0) SendMessageW(comboMonitor_, CB_SETCURSEL, activeMonitorIdx, 0);

    SendMessageW(comboScale_, CB_SETCURSEL, (WPARAM)(int)cfg_->scaleMode, 0);
    SendMessageW(comboOverlay_, CB_SETCURSEL, (WPARAM)(int)cfg_->overlayMode, 0);
    SendMessageW(comboBlend_, CB_SETCURSEL, (WPARAM)(int)cfg_->mashupBlend, 0);

    SendMessageW(sliderSens_, TBM_SETPOS, TRUE, (LPARAM)(int)(cfg_->sensitivity * 100.0f + 0.5f));
    SendMessageW(sliderMix_, TBM_SETPOS, TRUE, (LPARAM)(int)(cfg_->mashupMix * 100.0f + 0.5f));

    std::wostringstream ss;
    ss << std::fixed << std::setprecision(2) << cfg_->sensitivity << L"x";
    SetWindowTextW(lblSensVal_, ss.str().c_str());

    std::wostringstream ms;
    ms << L"Mix " << (int)(cfg_->mashupMix * 100.0f + 0.5f) << L"%";
    SetWindowTextW(lblMixVal_, ms.str().c_str());

    SendMessageW(chkMashup_, BM_SETCHECK, cfg_->mashupEnabled ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkAutoCycle_, BM_SETCHECK, cfg_->autoCycle ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkLock_, BM_SETCHECK, cfg_->sceneLocked ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkBeatSwitch_, BM_SETCHECK, cfg_->beatAutoSwitch ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkOled_, BM_SETCHECK, cfg_->oledDeepBlack ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkHud_, BM_SETCHECK, cfg_->showHud ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkVsync_, BM_SETCHECK, cfg_->vsync ? BST_CHECKED : BST_UNCHECKED, 0);

    SetWindowTextW(btnFullscreen_, isFullscreen ? L"Windowed (F)" : L"Fullscreen (F)");
    updatingUi_ = false;
}

void ControlDeck::UpdateTelemetry(const RuntimeStats& stats) {
    if (!hwnd_ || !IsWindowVisible(hwnd_) || !lblTelemetry_) return;

    auto makeBar = [](float v) -> std::wstring {
        int n = std::clamp((int)(v * 7.0f), 0, 8);
        std::wstring s(8, L'.');
        for (int i = 0; i < n; ++i) s[i] = L'#';
        return s;
    };

    std::wstring dev = stats.audioDeviceName;
    if (dev.size() > 38) dev = dev.substr(0, 35) + L"...";

    std::wostringstream oss;
    oss << L" GPU : " << Utf8ToWide(stats.adapterName)
        << (stats.mashupEnabled ? L" [MASHUP ON]" : L"") << L"\r\n"
        << L" PERF: " << std::fixed << std::setprecision(1) << stats.fps << L" FPS ("
        << stats.frameMs << L"ms) | " << stats.internalWidth << L"x" << stats.internalHeight
        << L" -> " << stats.outputWidth << L"x" << stats.outputHeight << L"\r\n"
        << L" AUDIO: " << (stats.hasAudioSignal ? L"[LIVE] " : L"[IDLE] ") << dev << L"\r\n"
        << L" BPM:" << (int)(stats.bpm + 0.5f)
        << L" B[" << makeBar(stats.bass) << L"] M[" << makeBar(stats.mid) << L"] T[" << makeBar(stats.treb) << L"]";

    SetWindowTextW(lblTelemetry_, oss.str().c_str());
}

LRESULT CALLBACK ControlDeck::WndProcStatic(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    ControlDeck* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<ControlDeck*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<ControlDeck*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->WndProc(hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT ControlDeck::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN: {
            HDC hdc = (HDC)wp;
            HWND ctl = (HWND)lp;
            SetTextColor(hdc, (ctl == lblTelemetry_) ? kColAccent : kColText);
            SetBkColor(hdc, (ctl == lblTelemetry_) ? kColPanel : kColBg);
            return (LRESULT)((ctl == lblTelemetry_) ? panelBrush_ : bgBrush_);
        }
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLOREDIT: {
            HDC hdc = (HDC)wp;
            SetTextColor(hdc, kColText);
            SetBkColor(hdc, kColPanel);
            return (LRESULT)panelBrush_;
        }
        case WM_HSCROLL: {
            if (!updatingUi_ && cfg_) {
                if ((HWND)lp == sliderSens_) {
                    int pos = (int)SendMessageW(sliderSens_, TBM_GETPOS, 0, 0);
                    cfg_->sensitivity = (float)pos / 100.0f;
                    std::wostringstream ss;
                    ss << std::fixed << std::setprecision(2) << cfg_->sensitivity << L"x";
                    SetWindowTextW(lblSensVal_, ss.str().c_str());
                    if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                } else if ((HWND)lp == sliderMix_) {
                    int pos = (int)SendMessageW(sliderMix_, TBM_GETPOS, 0, 0);
                    cfg_->mashupMix = (float)pos / 100.0f;
                    std::wostringstream ms;
                    ms << L"Mix " << pos << L"%";
                    SetWindowTextW(lblMixVal_, ms.str().c_str());
                    if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                }
            }
            return 0;
        }
        case WM_COMMAND: {
            if (updatingUi_ || !cfg_) return 0;
            int id = LOWORD(wp);
            int code = HIWORD(wp);

            switch (id) {
                case ID_LIST_SCENES:
                    if (code == LBN_SELCHANGE) {
                        int sel = (int)SendMessageW(listScenes_, LB_GETCURSEL, 0, 0);
                        if (sel >= 0 && cbs_.onSelectScene) cbs_.onSelectScene(sel);
                    }
                    break;
                case ID_COMBO_LAYERB:
                    if (code == CBN_SELCHANGE) {
                        int sel = (int)SendMessageW(comboLayerB_, CB_GETCURSEL, 0, 0);
                        if (sel >= 0 && cbs_.onSelectLayerScene) cbs_.onSelectLayerScene(sel);
                    }
                    break;
                case ID_COMBO_BLEND:
                    if (code == CBN_SELCHANGE) {
                        int sel = (int)SendMessageW(comboBlend_, CB_GETCURSEL, 0, 0);
                        if (sel >= 0 && sel < (int)BlendMode::Count) {
                            cfg_->mashupBlend = static_cast<BlendMode>(sel);
                            if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                        }
                    }
                    break;
                case ID_CHK_MASHUP:
                    cfg_->mashupEnabled = (SendMessageW(chkMashup_, BM_GETCHECK, 0, 0) == BST_CHECKED);
                    if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                    break;
                case ID_BTN_PREV:   if (cbs_.onPrevScene) cbs_.onPrevScene(); break;
                case ID_BTN_NEXT:   if (cbs_.onNextScene) cbs_.onNextScene(); break;
                case ID_BTN_RANDOM: if (cbs_.onRandomScene) cbs_.onRandomScene(); break;
                case ID_BTN_RELOAD: if (cbs_.onReloadShaders) cbs_.onReloadShaders(); break;
                case ID_BTN_FULLSCREEN: if (cbs_.onToggleFullscreen) cbs_.onToggleFullscreen(); break;
                case ID_COMBO_MONITOR:
                    if (code == CBN_SELCHANGE) {
                        int sel = (int)SendMessageW(comboMonitor_, CB_GETCURSEL, 0, 0);
                        if (sel >= 0 && cbs_.onSelectMonitor) cbs_.onSelectMonitor(sel);
                    }
                    break;
                case ID_COMBO_SCALE:
                    if (code == CBN_SELCHANGE) {
                        int sel = (int)SendMessageW(comboScale_, CB_GETCURSEL, 0, 0);
                        if (sel >= 0 && sel <= 4) {
                            cfg_->scaleMode = static_cast<ScaleMode>(sel);
                            if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                        }
                    }
                    break;
                case ID_COMBO_OVERLAY:
                    if (code == CBN_SELCHANGE) {
                        int sel = (int)SendMessageW(comboOverlay_, CB_GETCURSEL, 0, 0);
                        if (sel >= 0 && sel < (int)OverlayMode::Count) {
                            cfg_->overlayMode = static_cast<OverlayMode>(sel);
                            if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                        }
                    }
                    break;
                case ID_CHK_AUTOCYCLE:
                    cfg_->autoCycle = (SendMessageW(chkAutoCycle_, BM_GETCHECK, 0, 0) == BST_CHECKED);
                    if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                    break;
                case ID_CHK_LOCK:
                    cfg_->sceneLocked = (SendMessageW(chkLock_, BM_GETCHECK, 0, 0) == BST_CHECKED);
                    if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                    break;
                case ID_CHK_BEATSWITCH:
                    cfg_->beatAutoSwitch = (SendMessageW(chkBeatSwitch_, BM_GETCHECK, 0, 0) == BST_CHECKED);
                    if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                    break;
                case ID_CHK_OLED:
                    cfg_->oledDeepBlack = (SendMessageW(chkOled_, BM_GETCHECK, 0, 0) == BST_CHECKED);
                    if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                    break;
                case ID_CHK_HUD:
                    cfg_->showHud = (SendMessageW(chkHud_, BM_GETCHECK, 0, 0) == BST_CHECKED);
                    if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                    break;
                case ID_CHK_VSYNC:
                    cfg_->vsync = (SendMessageW(chkVsync_, BM_GETCHECK, 0, 0) == BST_CHECKED);
                    if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                    break;
            }
            return 0;
        }
        case WM_CLOSE:
            ShowWindow(hwnd_, SW_HIDE);
            if (ownerHwnd_) SetForegroundWindow(ownerHwnd_);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace flux

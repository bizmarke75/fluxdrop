#include "control_deck.h"

#include <commctrl.h>
#include <dwmapi.h>
#include <sstream>
#include <iomanip>
#include <cctype>
#include <cstdlib>

namespace flux {

namespace {

enum ControlIds : int {
    ID_COMBO_FILTER = 1000,
    ID_EDIT_SEARCH,
    ID_LIST_SCENES,
    ID_BTN_PREV,
    ID_BTN_NEXT,
    ID_BTN_RANDOM,
    ID_BTN_MASHUP_RND,
    ID_BTN_RELOAD,
    ID_BTN_HELP,
    ID_COMBO_MONITOR,
    ID_BTN_FULLSCREEN,
    ID_COMBO_SCALE,
    ID_COMBO_OVERLAY,
    ID_SLIDER_SENS,
    ID_SLIDER_CALM,
    ID_CHK_MASHUP,
    ID_COMBO_LAYERB,
    ID_COMBO_BLEND,
    ID_SLIDER_MIX,
    ID_COMBO_PALETTE,
    ID_COMBO_SYMMETRY,
    ID_COMBO_SPRITEMODE,
    ID_COMBO_SPRITESTYLE,
    ID_BTN_SPRITEBURST,
    ID_COMBO_BGMODE,
    ID_COMBO_BGIMAGE,
    ID_SLIDER_BGOP,
    ID_CHK_BGWARP,
    ID_CHK_AUTOCYCLE,
    ID_CHK_LOCK,
    ID_CHK_BEATSWITCH,
    ID_CHK_OLED,
    ID_CHK_HUD,
    ID_CHK_NOWPLAYING,
    ID_CHK_VSYNC
};

constexpr COLORREF kColBg = RGB(16, 20, 29);
constexpr COLORREF kColPanel = RGB(24, 30, 44);
constexpr COLORREF kColText = RGB(224, 236, 248);
constexpr COLORREF kColAccent = RGB(56, 212, 255);

std::string ToLowerStr(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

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
    fontUi_ = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                          OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    fontBold_ = CreateFontW(-14, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    fontMono_ = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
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
    RECT rc{ 0, 0, 476, 738 };
    AdjustWindowRect(&rc, style, FALSE);

    hwnd_ = CreateWindowExW(
        0,
        wc.lpszClassName,
        L"FluxDrop v1.1 — 4K MilkDrop 3 Control Deck",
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

    int y = 8;
    addLabel(L"FLUXDROP v1.1  //  MILKDROP 3 + PLANE9 + SHADERTOY", 12, y, 360, 18, fontBold_);
    addBtn(L"? Help (F1)", ID_BTN_HELP, 380, y - 2, 84, 22);
    y += 22;

    lblSceneCount_ = addLabel(L"Library:", 12, y, 452, 15);
    y += 16;

    comboFilter_ = CreateWindowExW(0, L"COMBOBOX", nullptr,
                                   WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                   12, y, 162, 160, hwnd_, (HMENU)ID_COMBO_FILTER, hInst_, nullptr);
    SendMessageW(comboFilter_, WM_SETFONT, (WPARAM)fontUi_, TRUE);
    SendMessageW(comboFilter_, CB_ADDSTRING, 0, (LPARAM)L"All Engines");
    SendMessageW(comboFilter_, CB_ADDSTRING, 0, (LPARAM)L"Native HLSL (14)");
    SendMessageW(comboFilter_, CB_ADDSTRING, 0, (LPARAM)L"Shadertoy GLSL");
    SendMessageW(comboFilter_, CB_ADDSTRING, 0, (LPARAM)L"MilkDrop .milk");
    SendMessageW(comboFilter_, CB_ADDSTRING, 0, (LPARAM)L"MilkDrop 3 .milk2");
    SendMessageW(comboFilter_, CB_SETCURSEL, 0, 0);

    editSearch_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                  WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                  180, y, 284, 22, hwnd_, (HMENU)ID_EDIT_SEARCH, hInst_, nullptr);
    SendMessageW(editSearch_, WM_SETFONT, (WPARAM)fontUi_, TRUE);
    SendMessageW(editSearch_, EM_SETCUEBANNER, TRUE, (LPARAM)L"Search 10,000+ presets (vortex, 2077, geiss)...");
    y += 26;

    listScenes_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", nullptr,
                                  WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
                                  12, y, 452, 122, hwnd_, (HMENU)ID_LIST_SCENES, hInst_, nullptr);
    SendMessageW(listScenes_, WM_SETFONT, (WPARAM)fontMono_, TRUE);
    y += 126;

    addBtn(L"< Prev", ID_BTN_PREV, 12, y, 78, 24);
    addBtn(L"Next >", ID_BTN_NEXT, 94, y, 78, 24);
    addBtn(L"Random (R)", ID_BTN_RANDOM, 176, y, 88, 24);
    addBtn(L"Mashup (U)", ID_BTN_MASHUP_RND, 268, y, 96, 24);
    addBtn(L"Reload F5", ID_BTN_RELOAD, 368, y, 96, 24);
    y += 30;

    // Plane9 / MilkDrop 3 Dual-Scene Layer B
    chkMashup_ = addCheck(L"Mashup Layer B (B)", ID_CHK_MASHUP, 12, y, 165, 18);
    addLabel(L"Blend (V):", 236, y + 1, 70, 15);
    lblMixVal_ = addLabel(L"Mix 60%", 404, y + 1, 60, 15, fontMono_);
    y += 19;

    comboLayerB_ = CreateWindowExW(0, L"COMBOBOX", nullptr,
                                   WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                                   12, y, 218, 220, hwnd_, (HMENU)ID_COMBO_LAYERB, hInst_, nullptr);
    SendMessageW(comboLayerB_, WM_SETFONT, (WPARAM)fontUi_, TRUE);

    comboBlend_ = CreateWindowExW(0, L"COMBOBOX", nullptr,
                                  WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                  236, y, 228, 160, hwnd_, (HMENU)ID_COMBO_BLEND, hInst_, nullptr);
    SendMessageW(comboBlend_, WM_SETFONT, (WPARAM)fontUi_, TRUE);
    SendMessageW(comboBlend_, CB_ADDSTRING, 0, (LPARAM)L"Screen (Plane9 Glow)");
    SendMessageW(comboBlend_, CB_ADDSTRING, 0, (LPARAM)L"Additive (High Energy)");
    SendMessageW(comboBlend_, CB_ADDSTRING, 0, (LPARAM)L"Luma Key (Float Brights)");
    SendMessageW(comboBlend_, CB_ADDSTRING, 0, (LPARAM)L"Difference (Psychedelic)");
    SendMessageW(comboBlend_, CB_ADDSTRING, 0, (LPARAM)L"Beat Pulse (Bass Surge)");
    y += 25;

    sliderMix_ = CreateWindowExW(0, TRACKBAR_CLASSW, nullptr,
                                 WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS,
                                 8, y, 460, 20, hwnd_, (HMENU)ID_SLIDER_MIX, hInst_, nullptr);
    SendMessageW(sliderMix_, TBM_SETRANGE, TRUE, MAKELONG(10, 100));
    SendMessageW(sliderMix_, TBM_SETPOS, TRUE, 60);
    y += 24;

    // MilkDrop 3 Live FX: Palette (P) + Symmetry (Y)
    addLabel(L"Color Palette (P):", 12, y, 210, 15);
    addLabel(L"Symmetry / Kaleidoscope (Y):", 236, y, 220, 15);
    y += 16;

    comboPalette_ = CreateWindowExW(0, L"COMBOBOX", nullptr,
                                    WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                    12, y, 218, 160, hwnd_, (HMENU)ID_COMBO_PALETTE, hInst_, nullptr);
    SendMessageW(comboPalette_, WM_SETFONT, (WPARAM)fontUi_, TRUE);
    SendMessageW(comboPalette_, CB_ADDSTRING, 0, (LPARAM)L"Natural (Original)");
    SendMessageW(comboPalette_, CB_ADDSTRING, 0, (LPARAM)L"Deep Cyber (Cyan/Violet)");
    SendMessageW(comboPalette_, CB_ADDSTRING, 0, (LPARAM)L"Crimson Noir (OLED Ember)");
    SendMessageW(comboPalette_, CB_ADDSTRING, 0, (LPARAM)L"Solar Gold (Warm Amber)");
    SendMessageW(comboPalette_, CB_ADDSTRING, 0, (LPARAM)L"Emerald Void (Teal/Green)");
    SendMessageW(comboPalette_, CB_ADDSTRING, 0, (LPARAM)L"Monochrome Silver (Clean)");

    comboSymmetry_ = CreateWindowExW(0, L"COMBOBOX", nullptr,
                                     WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                     236, y, 228, 160, hwnd_, (HMENU)ID_COMBO_SYMMETRY, hInst_, nullptr);
    SendMessageW(comboSymmetry_, WM_SETFONT, (WPARAM)fontUi_, TRUE);
    SendMessageW(comboSymmetry_, CB_ADDSTRING, 0, (LPARAM)L"Off (Normal)");
    SendMessageW(comboSymmetry_, CB_ADDSTRING, 0, (LPARAM)L"Mirror Horizontal");
    SendMessageW(comboSymmetry_, CB_ADDSTRING, 0, (LPARAM)L"Quad Mirror (XY)");
    SendMessageW(comboSymmetry_, CB_ADDSTRING, 0, (LPARAM)L"6-Fold Kaleidoscope");
    SendMessageW(comboSymmetry_, CB_ADDSTRING, 0, (LPARAM)L"8-Fold Kaleidoscope");
    y += 27;

    // MilkDrop 3 Sprites (K / J)
    addLabel(L"MilkDrop 3 Sprites Mode (K):", 12, y, 210, 15);
    addLabel(L"Sprite Style / Custom PNGs (J):", 236, y, 220, 15);
    y += 16;

    comboSpriteMode_ = CreateWindowExW(0, L"COMBOBOX", nullptr,
                                       WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                       12, y, 218, 140, hwnd_, (HMENU)ID_COMBO_SPRITEMODE, hInst_, nullptr);
    SendMessageW(comboSpriteMode_, WM_SETFONT, (WPARAM)fontUi_, TRUE);
    SendMessageW(comboSpriteMode_, CB_ADDSTRING, 0, (LPARAM)L"Off");
    SendMessageW(comboSpriteMode_, CB_ADDSTRING, 0, (LPARAM)L"Feedback Burn-In (Trails)");
    SendMessageW(comboSpriteMode_, CB_ADDSTRING, 0, (LPARAM)L"Crisp 4K Float (Overlay)");

    comboSpriteStyle_ = CreateWindowExW(0, L"COMBOBOX", nullptr,
                                        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                                        236, y, 166, 180, hwnd_, (HMENU)ID_COMBO_SPRITESTYLE, hInst_, nullptr);
    SendMessageW(comboSpriteStyle_, WM_SETFONT, (WPARAM)fontUi_, TRUE);
    addBtn(L"Burst!", ID_BTN_SPRITEBURST, 406, y - 1, 58, 23);
    y += 27;

    // Background Portrait / Texture Layer (textures/)
    addLabel(L"BG Portrait Mode (G):", 12, y, 160, 15);
    chkBgWarp_ = addCheck(L"Bass Warp", ID_CHK_BGWARP, 146, y - 1, 82, 17);
    addLabel(L"Image in textures\\ (W):", 236, y, 160, 15);
    lblBgOpVal_ = addLabel(L"45%", 428, y, 36, 15, fontMono_);
    y += 16;

    comboBgMode_ = CreateWindowExW(0, L"COMBOBOX", nullptr,
                                   WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                   12, y, 150, 150, hwnd_, (HMENU)ID_COMBO_BGMODE, hInst_, nullptr);
    SendMessageW(comboBgMode_, WM_SETFONT, (WPARAM)fontUi_, TRUE);
    SendMessageW(comboBgMode_, CB_ADDSTRING, 0, (LPARAM)L"Off");
    SendMessageW(comboBgMode_, CB_ADDSTRING, 0, (LPARAM)L"Behind Scene");
    SendMessageW(comboBgMode_, CB_ADDSTRING, 0, (LPARAM)L"MilkDrop Warp");
    SendMessageW(comboBgMode_, CB_ADDSTRING, 0, (LPARAM)L"Ghost OLED");

    comboBgImage_ = CreateWindowExW(0, L"COMBOBOX", nullptr,
                                    WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                                    168, y, 170, 180, hwnd_, (HMENU)ID_COMBO_BGIMAGE, hInst_, nullptr);
    SendMessageW(comboBgImage_, WM_SETFONT, (WPARAM)fontUi_, TRUE);

    sliderBgOp_ = CreateWindowExW(0, TRACKBAR_CLASSW, nullptr,
                                  WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS,
                                  340, y + 1, 126, 20, hwnd_, (HMENU)ID_SLIDER_BGOP, hInst_, nullptr);
    SendMessageW(sliderBgOp_, TBM_SETRANGE, TRUE, MAKELONG(10, 100));
    SendMessageW(sliderBgOp_, TBM_SETPOS, TRUE, 45);
    y += 27;

    // Target Display + Scale + 4K Overlay
    addLabel(L"Target Display (4K Samsung TV / Laptop):", 12, y, 300, 15);
    y += 16;
    comboMonitor_ = CreateWindowExW(0, L"COMBOBOX", nullptr,
                                    WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                                    12, y, 332, 160, hwnd_, (HMENU)ID_COMBO_MONITOR, hInst_, nullptr);
    SendMessageW(comboMonitor_, WM_SETFONT, (WPARAM)fontUi_, TRUE);
    btnFullscreen_ = addBtn(L"Fullscreen (F)", ID_BTN_FULLSCREEN, 350, y - 1, 114, 23);
    y += 27;

    addLabel(L"Iris Xe Render Scale:", 12, y, 210, 15);
    addLabel(L"Native-4K Scope Overlay (O):", 236, y, 220, 15);
    y += 16;

    comboScale_ = CreateWindowExW(0, L"COMBOBOX", nullptr,
                                  WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                  12, y, 218, 160, hwnd_, (HMENU)ID_COMBO_SCALE, hInst_, nullptr);
    SendMessageW(comboScale_, WM_SETFONT, (WPARAM)fontUi_, TRUE);
    SendMessageW(comboScale_, CB_ADDSTRING, 0, (LPARAM)L"Auto DRS (Locked 60 FPS)");
    SendMessageW(comboScale_, CB_ADDSTRING, 0, (LPARAM)L"50% (1080p -> 4K)");
    SendMessageW(comboScale_, CB_ADDSTRING, 0, (LPARAM)L"67% (1440p Sweet Spot)");
    SendMessageW(comboScale_, CB_ADDSTRING, 0, (LPARAM)L"75% (1620p -> 4K)");
    SendMessageW(comboScale_, CB_ADDSTRING, 0, (LPARAM)L"100% (Native 4K)");

    comboOverlay_ = CreateWindowExW(0, L"COMBOBOX", nullptr,
                                    WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                    236, y, 228, 160, hwnd_, (HMENU)ID_COMBO_OVERLAY, hInst_, nullptr);
    SendMessageW(comboOverlay_, WM_SETFONT, (WPARAM)fontUi_, TRUE);
    SendMessageW(comboOverlay_, CB_ADDSTRING, 0, (LPARAM)L"Off (Clean Pure Scene)");
    SendMessageW(comboOverlay_, CB_ADDSTRING, 0, (LPARAM)L"4K Oscilloscope");
    SendMessageW(comboOverlay_, CB_ADDSTRING, 0, (LPARAM)L"4K Mirror Spectrum");
    SendMessageW(comboOverlay_, CB_ADDSTRING, 0, (LPARAM)L"4K Beat Reactor Ring");
    y += 27;

    // Dual Side-by-Side Sliders: Audio Sensitivity + Trail Calmness
    addLabel(L"Audio Sensitivity:", 12, y, 140, 15);
    lblSensVal_ = addLabel(L"1.25x", 180, y, 48, 15, fontMono_);
    addLabel(L"Trail Calmness (Clean -> Trippy):", 236, y, 180, 15);
    lblCalmVal_ = addLabel(L"88%", 426, y, 38, 15, fontMono_);
    y += 16;

    sliderSens_ = CreateWindowExW(0, TRACKBAR_CLASSW, nullptr,
                                  WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS,
                                  8, y, 224, 20, hwnd_, (HMENU)ID_SLIDER_SENS, hInst_, nullptr);
    SendMessageW(sliderSens_, TBM_SETRANGE, TRUE, MAKELONG(40, 300));
    SendMessageW(sliderSens_, TBM_SETPOS, TRUE, 125);

    sliderCalm_ = CreateWindowExW(0, TRACKBAR_CLASSW, nullptr,
                                  WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS,
                                  232, y, 234, 20, hwnd_, (HMENU)ID_SLIDER_CALM, hInst_, nullptr);
    SendMessageW(sliderCalm_, TBM_SETRANGE, TRUE, MAKELONG(60, 100));
    SendMessageW(sliderCalm_, TBM_SETPOS, TRUE, 88);
    y += 24;

    // Checkboxes (compact 3-column layout)
    chkAutoCycle_  = addCheck(L"Auto-Cycle", ID_CHK_AUTOCYCLE, 12, y, 144, 18);
    chkLock_       = addCheck(L"Lock (L)", ID_CHK_LOCK, 162, y, 144, 18);
    chkBeatSwitch_ = addCheck(L"Beat Switch", ID_CHK_BEATSWITCH, 314, y, 150, 18);
    y += 20;
    chkOled_       = addCheck(L"OLED Black", ID_CHK_OLED, 12, y, 144, 18);
    chkHud_        = addCheck(L"TV HUD (I)", ID_CHK_HUD, 162, y, 144, 18);
    chkNowPlaying_ = addCheck(L"Track Toast", ID_CHK_NOWPLAYING, 314, y, 150, 18);
    y += 20;
    chkVsync_      = addCheck(L"VSync 60Hz Lock", ID_CHK_VSYNC, 12, y, 180, 18);
    y += 24;

    // Live Telemetry Box
    lblTelemetry_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"STATIC",
                                    L"Initializing telemetry...",
                                    WS_CHILD | WS_VISIBLE | SS_LEFT,
                                    12, y, 452, 76, hwnd_, nullptr, hInst_, nullptr);
    SendMessageW(lblTelemetry_, WM_SETFONT, (WPARAM)fontMono_, TRUE);
    y += 80;

    addLabel(L"Keys: Space=Next  G/W=BG Portrait  K/J=Sprites  P=Palette  Y=Mirror  F1=Help", 12, y, 456, 16);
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
    allScenes_.clear();
    allScenes_.reserve(scenes.size());
    for (int i = 0; i < (int)scenes.size(); ++i) {
        SceneEntry e;
        e.globalIndex = i;
        e.name = scenes[i].first;
        e.nameLower = ToLowerStr(scenes[i].first);
        e.category = scenes[i].second;
        allScenes_.push_back(std::move(e));
    }
    lastActiveScene_ = activeIndex;
    lastLayerScene_ = layerIndex;
    ApplySceneFilter(activeIndex, layerIndex);
}

void ControlDeck::PopulateSpriteStyles(const std::vector<std::string>& styleNames, int activeStyle) {
    if (!comboSpriteStyle_) return;
    updatingUi_ = true;
    SendMessageW(comboSpriteStyle_, CB_RESETCONTENT, 0, 0);
    for (const auto& s : styleNames) {
        std::wstring ws = Utf8ToWide(s);
        SendMessageW(comboSpriteStyle_, CB_ADDSTRING, 0, (LPARAM)ws.c_str());
    }
    if (activeStyle >= 0 && activeStyle < (int)styleNames.size()) {
        SendMessageW(comboSpriteStyle_, CB_SETCURSEL, activeStyle, 0);
    }
    updatingUi_ = false;
}

void ControlDeck::PopulateBgTextures(const std::vector<std::string>& texNames, int activeTex) {
    if (!comboBgImage_) return;
    updatingUi_ = true;
    SendMessageW(comboBgImage_, CB_RESETCONTENT, 0, 0);
    if (texNames.empty()) {
        SendMessageW(comboBgImage_, CB_ADDSTRING, 0, (LPARAM)L"(Drop in textures\\ + F5)");
        SendMessageW(comboBgImage_, CB_SETCURSEL, 0, 0);
    } else {
        for (const auto& s : texNames) {
            std::wstring ws = Utf8ToWide(s);
            SendMessageW(comboBgImage_, CB_ADDSTRING, 0, (LPARAM)ws.c_str());
        }
        int sel = std::clamp(activeTex, 0, (int)texNames.size() - 1);
        SendMessageW(comboBgImage_, CB_SETCURSEL, sel, 0);
    }
    updatingUi_ = false;
}

void ControlDeck::ApplySceneFilter(int activeSceneIdx, int layerSceneIdx) {
    if (!listScenes_ || !comboLayerB_) return;
    updatingUi_ = true;

    int catFilter = (int)SendMessageW(comboFilter_, CB_GETCURSEL, 0, 0);
    wchar_t qBuf[128]{};
    GetWindowTextW(editSearch_, qBuf, 128);
    std::string query = ToLowerStr(WideToUtf8(qBuf));

    constexpr int kMaxListItems = 400;
    filteredIndices_.clear();
    int totalMatched = 0;

    for (const auto& e : allScenes_) {
        bool catOk = true;
        if (catFilter == 1) catOk = (e.category == "FEEDBACK" || e.category == "3D" || e.category == "SCENE");
        else if (catFilter == 2) catOk = (e.category == "SHADERTOY");
        else if (catFilter == 3) catOk = (e.category == "MILK");
        else if (catFilter == 4) catOk = (e.category == "MILK2");
        if (!catOk) continue;

        if (!query.empty() && e.nameLower.find(query) == std::string::npos) continue;

        ++totalMatched;
        if ((int)filteredIndices_.size() < kMaxListItems) {
            filteredIndices_.push_back(e.globalIndex);
        }
    }

    SendMessageW(listScenes_, WM_SETREDRAW, FALSE, 0);
    SendMessageW(listScenes_, LB_RESETCONTENT, 0, 0);

    int activeListRow = -1;
    for (int row = 0; row < (int)filteredIndices_.size(); ++row) {
        int gIdx = filteredIndices_[row];
        const auto& e = allScenes_[gIdx];
        std::string shortName = e.name;
        if (shortName.size() > 36) shortName = shortName.substr(0, 35) + "~";
        std::ostringstream oss;
        oss << std::left << std::setw(37) << std::setfill(' ') << shortName
            << " [" << e.category << "]";
        std::wstring ws = Utf8ToWide(oss.str());
        SendMessageW(listScenes_, LB_ADDSTRING, 0, (LPARAM)ws.c_str());
        if (gIdx == activeSceneIdx) activeListRow = row;
    }
    if (activeListRow >= 0) SendMessageW(listScenes_, LB_SETCURSEL, activeListRow, 0);
    SendMessageW(listScenes_, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(listScenes_, nullptr, TRUE);

    std::wostringstream hdr;
    if (totalMatched > kMaxListItems) {
        hdr << L"Library: " << totalMatched << L" matches (showing top " << kMaxListItems << L" — type to search):";
    } else {
        hdr << L"Library: " << totalMatched << L" of " << allScenes_.size() << L" scenes & presets:";
    }
    SetWindowTextW(lblSceneCount_, hdr.str().c_str());

    SendMessageW(comboLayerB_, WM_SETREDRAW, FALSE, 0);
    SendMessageW(comboLayerB_, CB_RESETCONTENT, 0, 0);
    layerComboIndices_.clear();

    auto addLayerItem = [&](int gIdx) {
        if (gIdx < 0 || gIdx >= (int)allScenes_.size()) return;
        for (int existing : layerComboIndices_) if (existing == gIdx) return;
        layerComboIndices_.push_back(gIdx);
        const auto& e = allScenes_[gIdx];
        std::wstring lbl = Utf8ToWide(e.name + " [" + e.category + "]");
        SendMessageW(comboLayerB_, CB_ADDSTRING, 0, (LPARAM)lbl.c_str());
    };

    if (layerSceneIdx >= 0) addLayerItem(layerSceneIdx);
    int builtinCap = (std::min)((int)allScenes_.size(), 23);
    for (int i = 0; i < builtinCap; ++i) addLayerItem(i);
    int extraCap = (std::min)((int)filteredIndices_.size(), 60);
    for (int i = 0; i < extraCap; ++i) addLayerItem(filteredIndices_[i]);

    int layerSel = 0;
    for (int i = 0; i < (int)layerComboIndices_.size(); ++i) {
        if (layerComboIndices_[i] == layerSceneIdx) { layerSel = i; break; }
    }
    SendMessageW(comboLayerB_, CB_SETCURSEL, layerSel, 0);
    SendMessageW(comboLayerB_, WM_SETREDRAW, TRUE, 0);

    updatingUi_ = false;
}

void ControlDeck::PopulateMonitors(const std::vector<MonitorInfo>& monitors, int activeIndex) {
    if (!comboMonitor_) return;
    updatingUi_ = true;
    SendMessageW(comboMonitor_, CB_RESETCONTENT, 0, 0);
    for (const auto& m : monitors) SendMessageW(comboMonitor_, CB_ADDSTRING, 0, (LPARAM)m.label.c_str());
    if (activeIndex >= 0 && activeIndex < (int)monitors.size()) {
        SendMessageW(comboMonitor_, CB_SETCURSEL, activeIndex, 0);
    }
    updatingUi_ = false;
}

void ControlDeck::SyncFromConfig(int activeSceneIdx, int layerSceneIdx, int activeMonitorIdx, bool isFullscreen) {
    if (!hwnd_ || !cfg_) return;
    updatingUi_ = true;
    lastActiveScene_ = activeSceneIdx;
    lastLayerScene_ = layerSceneIdx;

    int listSel = -1;
    for (int row = 0; row < (int)filteredIndices_.size(); ++row) {
        if (filteredIndices_[row] == activeSceneIdx) { listSel = row; break; }
    }
    if (listSel >= 0) SendMessageW(listScenes_, LB_SETCURSEL, listSel, 0);

    int layerSel = -1;
    for (int i = 0; i < (int)layerComboIndices_.size(); ++i) {
        if (layerComboIndices_[i] == layerSceneIdx) { layerSel = i; break; }
    }
    if (layerSel >= 0) SendMessageW(comboLayerB_, CB_SETCURSEL, layerSel, 0);

    if (activeMonitorIdx >= 0) SendMessageW(comboMonitor_, CB_SETCURSEL, activeMonitorIdx, 0);

    SendMessageW(comboScale_, CB_SETCURSEL, (WPARAM)(int)cfg_->scaleMode, 0);
    SendMessageW(comboOverlay_, CB_SETCURSEL, (WPARAM)(int)cfg_->overlayMode, 0);
    SendMessageW(comboBlend_, CB_SETCURSEL, (WPARAM)(int)cfg_->mashupBlend, 0);
    SendMessageW(comboPalette_, CB_SETCURSEL, (WPARAM)(int)cfg_->paletteMode, 0);
    SendMessageW(comboSymmetry_, CB_SETCURSEL, (WPARAM)(int)cfg_->symmetryMode, 0);
    SendMessageW(comboSpriteMode_, CB_SETCURSEL, (WPARAM)(int)cfg_->spriteMode, 0);
    SendMessageW(comboSpriteStyle_, CB_SETCURSEL, (WPARAM)cfg_->spriteStyle, 0);
    SendMessageW(comboBgMode_, CB_SETCURSEL, (WPARAM)(int)cfg_->bgTexMode, 0);
    SendMessageW(comboBgImage_, CB_SETCURSEL, (WPARAM)cfg_->bgTexIndex, 0);
    SendMessageW(sliderBgOp_, TBM_SETPOS, TRUE, (LPARAM)(int)(cfg_->bgTexOpacity * 100.0f + 0.5f));
    SendMessageW(chkBgWarp_, BM_SETCHECK, cfg_->bgTexBassWarp ? BST_CHECKED : BST_UNCHECKED, 0);
    {
        std::wostringstream bs;
        bs << (int)(cfg_->bgTexOpacity * 100.0f + 0.5f) << L"%";
        SetWindowTextW(lblBgOpVal_, bs.str().c_str());
    }

    SendMessageW(sliderSens_, TBM_SETPOS, TRUE, (LPARAM)(int)(cfg_->sensitivity * 100.0f + 0.5f));
    SendMessageW(sliderCalm_, TBM_SETPOS, TRUE, (LPARAM)(int)(cfg_->trailCalmness * 100.0f + 0.5f));
    SendMessageW(sliderMix_, TBM_SETPOS, TRUE, (LPARAM)(int)(cfg_->mashupMix * 100.0f + 0.5f));

    std::wostringstream ss;
    ss << std::fixed << std::setprecision(2) << cfg_->sensitivity << L"x";
    SetWindowTextW(lblSensVal_, ss.str().c_str());

    std::wostringstream cs;
    cs << (int)(cfg_->trailCalmness * 100.0f + 0.5f) << L"%";
    SetWindowTextW(lblCalmVal_, cs.str().c_str());

    std::wostringstream ms;
    ms << L"Mix " << (int)(cfg_->mashupMix * 100.0f + 0.5f) << L"%";
    SetWindowTextW(lblMixVal_, ms.str().c_str());

    SendMessageW(chkMashup_, BM_SETCHECK, cfg_->mashupEnabled ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkAutoCycle_, BM_SETCHECK, cfg_->autoCycle ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkLock_, BM_SETCHECK, cfg_->sceneLocked ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkBeatSwitch_, BM_SETCHECK, cfg_->beatAutoSwitch ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkOled_, BM_SETCHECK, cfg_->oledDeepBlack ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkHud_, BM_SETCHECK, cfg_->showHud ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkNowPlaying_, BM_SETCHECK, cfg_->showNowPlaying ? BST_CHECKED : BST_UNCHECKED, 0);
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
    if (dev.size() > 40) dev = dev.substr(0, 37) + L"...";
    std::string np = stats.nowPlaying;
    if (np.size() > 44) np = np.substr(0, 41) + "...";

    std::wostringstream oss;
    oss << L" GPU  : " << Utf8ToWide(stats.adapterName)
        << (stats.mashupEnabled ? L" [MASHUP]" : L"") << L"\r\n"
        << L" PERF : " << std::fixed << std::setprecision(1) << stats.fps << L" FPS ("
        << stats.frameMs << L"ms) | " << stats.internalWidth << L"x" << stats.internalHeight
        << L" -> " << stats.outputWidth << L"x" << stats.outputHeight << L"\r\n"
        << L" AUDIO: " << (stats.hasAudioSignal ? L"[LIVE] " : L"[IDLE] ")
        << (np.empty() ? dev : Utf8ToWide(np)) << L"\r\n"
        << L" BPM:" << (int)(stats.bpm + 0.5f)
        << L"  B[" << makeBar(stats.bass) << L"] M[" << makeBar(stats.mid) << L"] T[" << makeBar(stats.treb) << L"]";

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
                } else if ((HWND)lp == sliderCalm_) {
                    int pos = (int)SendMessageW(sliderCalm_, TBM_GETPOS, 0, 0);
                    cfg_->trailCalmness = (float)pos / 100.0f;
                    std::wostringstream cs;
                    cs << pos << L"%";
                    SetWindowTextW(lblCalmVal_, cs.str().c_str());
                    if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                } else if ((HWND)lp == sliderMix_) {
                    int pos = (int)SendMessageW(sliderMix_, TBM_GETPOS, 0, 0);
                    cfg_->mashupMix = (float)pos / 100.0f;
                    std::wostringstream ms;
                    ms << L"Mix " << pos << L"%";
                    SetWindowTextW(lblMixVal_, ms.str().c_str());
                    if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                } else if ((HWND)lp == sliderBgOp_) {
                    int pos = (int)SendMessageW(sliderBgOp_, TBM_GETPOS, 0, 0);
                    cfg_->bgTexOpacity = (float)pos / 100.0f;
                    std::wostringstream bs;
                    bs << pos << L"%";
                    SetWindowTextW(lblBgOpVal_, bs.str().c_str());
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
                case ID_COMBO_FILTER:
                    if (code == CBN_SELCHANGE) ApplySceneFilter(lastActiveScene_, lastLayerScene_);
                    break;
                case ID_EDIT_SEARCH:
                    if (code == EN_CHANGE) ApplySceneFilter(lastActiveScene_, lastLayerScene_);
                    break;
                case ID_LIST_SCENES:
                    if (code == LBN_SELCHANGE) {
                        int sel = (int)SendMessageW(listScenes_, LB_GETCURSEL, 0, 0);
                        if (sel >= 0 && sel < (int)filteredIndices_.size() && cbs_.onSelectScene) {
                            cbs_.onSelectScene(filteredIndices_[sel]);
                        }
                    }
                    break;
                case ID_COMBO_LAYERB:
                    if (code == CBN_SELCHANGE) {
                        int sel = (int)SendMessageW(comboLayerB_, CB_GETCURSEL, 0, 0);
                        if (sel >= 0 && sel < (int)layerComboIndices_.size() && cbs_.onSelectLayerScene) {
                            cbs_.onSelectLayerScene(layerComboIndices_[sel]);
                        }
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
                case ID_COMBO_PALETTE:
                    if (code == CBN_SELCHANGE) {
                        int sel = (int)SendMessageW(comboPalette_, CB_GETCURSEL, 0, 0);
                        if (sel >= 0 && sel < (int)PaletteMode::Count) {
                            cfg_->paletteMode = static_cast<PaletteMode>(sel);
                            if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                        }
                    }
                    break;
                case ID_COMBO_SYMMETRY:
                    if (code == CBN_SELCHANGE) {
                        int sel = (int)SendMessageW(comboSymmetry_, CB_GETCURSEL, 0, 0);
                        if (sel >= 0 && sel < (int)SymmetryMode::Count) {
                            cfg_->symmetryMode = static_cast<SymmetryMode>(sel);
                            if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                        }
                    }
                    break;
                case ID_COMBO_SPRITEMODE:
                    if (code == CBN_SELCHANGE) {
                        int sel = (int)SendMessageW(comboSpriteMode_, CB_GETCURSEL, 0, 0);
                        if (sel >= 0 && sel < (int)SpriteMode::Count) {
                            cfg_->spriteMode = static_cast<SpriteMode>(sel);
                            if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                        }
                    }
                    break;
                case ID_COMBO_SPRITESTYLE:
                    if (code == CBN_SELCHANGE) {
                        int sel = (int)SendMessageW(comboSpriteStyle_, CB_GETCURSEL, 0, 0);
                        if (sel >= 0) {
                            cfg_->spriteStyle = sel;
                            if (cfg_->spriteMode == SpriteMode::Off) cfg_->spriteMode = SpriteMode::FeedbackBurnIn;
                            if (cbs_.onSpriteBurst) cbs_.onSpriteBurst();
                            if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                        }
                    }
                    break;
                case ID_BTN_SPRITEBURST:
                    if (cfg_->spriteMode == SpriteMode::Off) cfg_->spriteMode = SpriteMode::FeedbackBurnIn;
                    if (cbs_.onSpriteBurst) cbs_.onSpriteBurst();
                    if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                    break;
                case ID_COMBO_BGMODE:
                    if (code == CBN_SELCHANGE) {
                        int sel = (int)SendMessageW(comboBgMode_, CB_GETCURSEL, 0, 0);
                        if (sel >= 0 && sel < (int)BgTexMode::Count) {
                            cfg_->bgTexMode = static_cast<BgTexMode>(sel);
                            if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                        }
                    }
                    break;
                case ID_COMBO_BGIMAGE:
                    if (code == CBN_SELCHANGE) {
                        int sel = (int)SendMessageW(comboBgImage_, CB_GETCURSEL, 0, 0);
                        if (sel >= 0) {
                            cfg_->bgTexIndex = sel;
                            if (cfg_->bgTexMode == BgTexMode::Off) cfg_->bgTexMode = BgTexMode::MilkWarpScreen;
                            if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                        }
                    }
                    break;
                case ID_CHK_BGWARP:
                    cfg_->bgTexBassWarp = (SendMessageW(chkBgWarp_, BM_GETCHECK, 0, 0) == BST_CHECKED);
                    if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                    break;
                case ID_CHK_MASHUP:
                    cfg_->mashupEnabled = (SendMessageW(chkMashup_, BM_GETCHECK, 0, 0) == BST_CHECKED);
                    if (cbs_.onConfigChanged) cbs_.onConfigChanged();
                    break;
                case ID_BTN_PREV:   if (cbs_.onPrevScene) cbs_.onPrevScene(); break;
                case ID_BTN_NEXT:   if (cbs_.onNextScene) cbs_.onNextScene(); break;
                case ID_BTN_RANDOM:
                    if (!filteredIndices_.empty() && filteredIndices_.size() < allScenes_.size() && cbs_.onSelectScene) {
                        int pick = filteredIndices_[std::rand() % filteredIndices_.size()];
                        cbs_.onSelectScene(pick);
                    } else if (cbs_.onRandomScene) {
                        cbs_.onRandomScene();
                    }
                    break;
                case ID_BTN_MASHUP_RND: if (cbs_.onRandomMashup) cbs_.onRandomMashup(); break;
                case ID_BTN_RELOAD: if (cbs_.onReloadShaders) cbs_.onReloadShaders(); break;
                case ID_BTN_HELP:   if (cbs_.onShowHelp) cbs_.onShowHelp(); break;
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
                case ID_CHK_NOWPLAYING:
                    cfg_->showNowPlaying = (SendMessageW(chkNowPlaying_, BM_GETCHECK, 0, 0) == BST_CHECKED);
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

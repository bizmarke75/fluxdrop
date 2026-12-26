#pragma once

#include "common.h"
#include <functional>

namespace flux {

struct ControlCallbacks {
    std::function<void(int)> onSelectScene;
    std::function<void(int)> onSelectLayerScene;
    std::function<void()> onPrevScene;
    std::function<void()> onNextScene;
    std::function<void()> onRandomScene;
    std::function<void()> onRandomMashup;
    std::function<void()> onReloadShaders;
    std::function<void(int)> onSelectMonitor;
    std::function<void()> onToggleFullscreen;
    std::function<void()> onSpriteBurst;
    std::function<void()> onShowHelp;
    std::function<void()> onConfigChanged;
};

class ControlDeck {
public:
    ControlDeck();
    ~ControlDeck();

    bool Create(HINSTANCE hInst, HWND ownerVisHwnd, AppConfig* cfg, ControlCallbacks cbs);
    void Destroy();

    void Show(bool visible, const MonitorInfo* placeOnMonitor = nullptr, bool floatOnTop = false);
    bool IsVisible() const;
    HWND GetHwnd() const { return hwnd_; }

    void PopulateScenes(const std::vector<std::pair<std::string, std::string>>& scenes, int activeIndex, int layerIndex);
    void PopulateSpriteStyles(const std::vector<std::string>& styleNames, int activeStyle);
    void PopulateBgTextures(const std::vector<std::string>& texNames, int activeTex);
    void PopulateMonitors(const std::vector<MonitorInfo>& monitors, int activeIndex);
    void SyncFromConfig(int activeSceneIdx, int layerSceneIdx, int activeMonitorIdx, bool isFullscreen);
    void UpdateTelemetry(const RuntimeStats& stats);

private:
    struct SceneEntry {
        int globalIndex = 0;
        std::string name;
        std::string nameLower;
        std::string category;
    };

    static LRESULT CALLBACK WndProcStatic(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    void CreateControls();
    void ApplySceneFilter(int activeSceneIdx, int layerSceneIdx);

    HWND hwnd_ = nullptr;
    HWND ownerHwnd_ = nullptr;
    HINSTANCE hInst_ = nullptr;
    AppConfig* cfg_ = nullptr;
    ControlCallbacks cbs_;

    HFONT fontUi_ = nullptr;
    HFONT fontBold_ = nullptr;
    HFONT fontMono_ = nullptr;
    HBRUSH bgBrush_ = nullptr;
    HBRUSH panelBrush_ = nullptr;

    HWND lblSceneCount_ = nullptr;
    HWND comboFilter_ = nullptr;
    HWND editSearch_ = nullptr;
    HWND listScenes_ = nullptr;
    HWND comboMonitor_ = nullptr;
    HWND btnFullscreen_ = nullptr;
    HWND comboScale_ = nullptr;
    HWND comboOverlay_ = nullptr;
    HWND sliderSens_ = nullptr;
    HWND lblSensVal_ = nullptr;
    HWND sliderCalm_ = nullptr;
    HWND lblCalmVal_ = nullptr;

    // Plane9 / MilkDrop 3 Mashup Controls
    HWND chkMashup_ = nullptr;
    HWND comboLayerB_ = nullptr;
    HWND comboBlend_ = nullptr;
    HWND sliderMix_ = nullptr;
    HWND lblMixVal_ = nullptr;

    // MilkDrop 3 Live FX & Sprites
    HWND comboPalette_ = nullptr;
    HWND comboSymmetry_ = nullptr;
    HWND comboSpriteMode_ = nullptr;
    HWND comboSpriteStyle_ = nullptr;

    // Background Image / Portrait Layer (textures/)
    HWND comboBgMode_ = nullptr;
    HWND comboBgImage_ = nullptr;
    HWND sliderBgOp_ = nullptr;
    HWND lblBgOpVal_ = nullptr;
    HWND chkBgWarp_ = nullptr;

    HWND chkAutoCycle_ = nullptr;
    HWND chkLock_ = nullptr;
    HWND chkBeatSwitch_ = nullptr;
    HWND chkOled_ = nullptr;
    HWND chkHud_ = nullptr;
    HWND chkNowPlaying_ = nullptr;
    HWND chkVsync_ = nullptr;

    HWND lblTelemetry_ = nullptr;

    std::vector<SceneEntry> allScenes_;
    std::vector<int> filteredIndices_;
    std::vector<int> layerComboIndices_;
    int lastActiveScene_ = 0;
    int lastLayerScene_ = 1;
    bool updatingUi_ = false;
};

} // namespace flux

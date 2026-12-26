#pragma once

#include "common.h"
#include "milk_engine.h"
#include "sprite_engine.h"
#include <d3d11.h>
#include <dxgi1_5.h>
#include <wrl/client.h>
#include <memory>

namespace flux {

using Microsoft::WRL::ComPtr;

struct SceneGpu {
    SceneMeta meta;
    ComPtr<ID3D11PixelShader> ps;
    std::shared_ptr<MilkPreset> milkPreset;
    std::shared_ptr<MilkPreset> milkPresetB; // Used for .milk2 MilkDrop 3 double-presets
    BlendMode milk2Blend = BlendMode::Screen;
    std::string lastError;
    bool valid = false;
};

class Renderer {
public:
    Renderer();
    ~Renderer();

    bool Initialize(HWND hwnd, int width, int height, const std::wstring& rootDir);
    bool InitializeHeadlessForVerify(const std::wstring& rootDir, std::string& outReport);
    void Shutdown();

    void Resize(int width, int height);
    void RenderFrame(float dt, const AudioSnapshot& audio, const AppConfig& cfg, RuntimeStats& outStats);

    // Scene management (Native HLSL + Shadertoy .stoy/.glsl + MilkDrop .milk & .milk2)
    int LoadAllScenes();
    void CheckHotReload(float dt);
    void ForceReloadAll();

    int GetSceneCount() const { return (int)scenes_.size(); }
    int GetActiveSceneIndex() const { return activeScene_; }
    int GetLayerSceneIndex() const { return layerScene_; }
    const SceneGpu* GetScene(int index) const;

    void SwitchToScene(int index, float transitionSeconds);
    void NextScene(float transitionSeconds);
    void PrevScene(float transitionSeconds);
    void RandomScene(float transitionSeconds);

    // Plane9 / MilkDrop 3 Dual-Scene Layering & 1-Click Random Mashup
    void SetLayerScene(int index);
    void NextLayerScene();
    void TriggerRandomMashup(AppConfig& cfg);

    // MilkDrop 3 Sprites
    int GetSpriteStyleCount() const { return sprites_.GetStyleCount(); }
    std::string GetSpriteStyleName(int idx) const { return sprites_.GetStyleName(idx); }
    void TriggerSpriteBurst(int styleIndex, const AudioSnapshot& audio) { sprites_.TriggerBurst(styleIndex, audio); }

    // Full-Screen Background Image / Portrait Layer (textures/)
    int ReloadBgTextures();
    int GetBgTexCount() const { return (int)bgTextures_.size(); }
    std::string GetBgTexName(int idx) const;

    void FlashHud(const std::string& message = "", float seconds = 3.2f);
    void ToggleHelpOverlay();
    void SetHelpOverlayVisible(bool visible);
    bool IsHelpOverlayVisible() const { return helpOverlayVisible_; }
    std::string GetAdapterName() const { return adapterName_; }
    std::string GetLastShaderError() const { return lastShaderError_; }

private:
    struct alignas(16) FrameCB {
        float uRes[4];
        float uTime[4];
        float uBands[4];
        float uAtt[4];
        float uBeat[4];
        float uExtra[4];
    };

    struct alignas(16) CompositeCB {
        float uOutRes[4];   // outW, outH, 1/outW, 1/outH
        float uInRes[4];    // inW, inH, 1/inW, 1/inH
        float uParams[4];   // x=transitionT, y=transitionMode, z=sharpenStrength, w=oledDeepBlack
        float uOverlay[4];  // x=overlayMode, y=time, z=beat, w=vol
        float uBands[4];    // bass, mid, treb, centroid
        float uMashup[4];   // x=enabled, y=blendMode, z=mixAmount, w=0
        float uFx[4];       // x=paletteMode, y=symmetryMode, z=trailCalmness, w=0
        float uBgTex[4];    // x=mode, y=opacity, z=bassWarp(0/1), w=imgAspect
    };

    struct BgTextureEntry {
        std::wstring path;
        std::string name;
    };

    struct alignas(16) HudCB {
        float uRect[4];
        float uColor[4];
    };

    struct PingPong {
        ComPtr<ID3D11Texture2D> tex[2];
        ComPtr<ID3D11RenderTargetView> rtv[2];
        ComPtr<ID3D11ShaderResourceView> srv[2];
        int width = 0;
        int height = 0;
        int current = 0;

        void Reset() {
            for (int i = 0; i < 2; ++i) {
                tex[i].Reset();
                rtv[i].Reset();
                srv[i].Reset();
            }
            width = height = 0;
            current = 0;
        }
    };

    bool CreateDeviceAndSwapChain(HWND hwnd, int width, int height, bool headless);
    bool CreateCoreShadersAndResources();
    bool CreateBackBufferViews();
    bool InitPingPong(PingPong& pp, int w, int h);
    bool CreateInternalTargets(int inW, int inH);
    bool EnsureLayerTargets();
    void ClearPingPong(PingPong& pp);

    bool CompileShaderFromMemory(const char* source, const char* sourceName, const char* entry,
                                 const char* target, ID3DInclude* includeHandler,
                                 ComPtr<ID3DBlob>& outBlob, std::string& outErr);
    bool CompileSceneEntry(SceneGpu& scene);
    bool EnsureMilkLoaded(int sceneIndex);
    void ParseHlslMetadata(const std::wstring& path, SceneMeta& meta);
    void ScanDirectoryFiles(const std::wstring& dir, const std::wstring& ext, std::vector<std::wstring>& outFiles, bool recurse);

    void UpdateAudioTexture(const AudioSnapshot& audio);
    void UpdateDynamicScale(float dt, const AppConfig& cfg);
    void RenderScenePass(SceneGpu& scene, PingPong& target, float dt, float sceneTime,
                         float trailCalmness, const AudioSnapshot& audio, MilkPreset* overrideMilk = nullptr);
    void RenderHud(const RuntimeStats& stats, const AppConfig& cfg, float alpha);
    void DrawHudTextToBuffer(const std::string& line1, const std::string& line2, float bass, float mid, float treb, float beat);
    void BuildHelpOverlayTexture();
    void RenderHelpOverlay();
    bool EnsureBgTextureLoaded(int bgIndex);

    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> ctx_;
    ComPtr<IDXGISwapChain1> swapChain_;
    ComPtr<ID3D11RenderTargetView> backBufferRtv_;

    ComPtr<ID3D11VertexShader> fullscreenVs_;
    ComPtr<ID3D11PixelShader> compositePs_;
    ComPtr<ID3D11PixelShader> hudPs_;
    ComPtr<ID3D11PixelShader> milkCorePs_;

    ComPtr<ID3D11SamplerState> samplerClamp_;
    ComPtr<ID3D11SamplerState> samplerWrap_;
    ComPtr<ID3D11BlendState> alphaBlend_;

    ComPtr<ID3D11Buffer> frameCb_;
    ComPtr<ID3D11Buffer> compositeCb_;
    ComPtr<ID3D11Buffer> hudCb_;
    ComPtr<ID3D11Buffer> milkCb_;

    ComPtr<ID3D11Texture2D> audioTex_;
    ComPtr<ID3D11ShaderResourceView> audioSrv_;

    static constexpr int kHudW = 580;
    static constexpr int kHudH = 56;
    ComPtr<ID3D11Texture2D> hudTex_;
    ComPtr<ID3D11ShaderResourceView> hudSrv_;
    std::vector<uint32_t> hudPixels_;

    // MilkDrop / BeatDrop style translucent on-screen Help Overlay (F1 / H)
    static constexpr int kHelpW = 760;
    static constexpr int kHelpH = 408;
    ComPtr<ID3D11Texture2D> helpTex_;
    ComPtr<ID3D11ShaderResourceView> helpSrv_;
    bool helpOverlayVisible_ = false;
    bool helpTexBuilt_ = false;

    PingPong slotA_;
    PingPong slotB_;
    PingPong slotLayer_;

    SpriteEngine sprites_;
    std::vector<BgTextureEntry> bgTextures_;
    int loadedBgIdx_ = -1;
    ComPtr<ID3D11Texture2D> loadedBgTex_;
    ComPtr<ID3D11ShaderResourceView> loadedBgSrv_;
    int loadedBgW_ = 1;
    int loadedBgH_ = 1;
    ComPtr<ID3D11ShaderResourceView> fallbackBlackSrv_;

    std::wstring rootDir_;
    std::wstring scenesDir_;
    std::wstring shadertoyDir_;
    std::wstring presetsDir_;
    std::wstring spritesDir_;
    std::wstring texturesDir_;

    std::vector<SceneGpu> scenes_;
    std::vector<int> milkLruCache_;
    int activeScene_ = 0;
    int nextScene_ = -1;
    int layerScene_ = 1;
    bool transitioning_ = false;
    float transitionElapsed_ = 0.0f;
    float transitionDuration_ = 2.2f;
    int transitionMode_ = 0;

    int outWidth_ = 1280;
    int outHeight_ = 720;
    int inWidth_ = 1280;
    int inHeight_ = 720;
    float currentScale_ = 0.67f;
    bool allowTearing_ = false;
    bool headless_ = false;

    float totalTime_ = 0.0f;
    float beatTime_ = 0.0f;
    float sceneTimeA_ = 0.0f;
    float sceneTimeB_ = 0.0f;
    float sceneTimeLayer_ = 0.0f;
    float frameIndex_ = 0.0f;
    float hotReloadTimer_ = 0.0f;

    float emaFrameMs_ = 16.6f;
    int drsSlowFrames_ = 0;
    int drsFastFrames_ = 0;
    float drsCooldown_ = 0.0f;

    float hudTimer_ = 4.0f;
    std::string hudBanner_;
    std::string adapterName_ = "Direct3D 11 GPU";
    std::string lastShaderError_;
};

} // namespace flux

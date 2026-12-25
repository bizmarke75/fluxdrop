#pragma once

#include "common.h"
#include <d3d11.h>
#include <dxgi1_5.h>
#include <wrl/client.h>

namespace flux {

using Microsoft::WRL::ComPtr;

struct SceneGpu {
    SceneMeta meta;
    ComPtr<ID3D11PixelShader> ps;
    std::string lastError;
    bool valid = false;
};

class Renderer {
public:
    Renderer();
    ~Renderer();

    bool Initialize(HWND hwnd, int width, int height, const std::wstring& scenesDir);
    bool InitializeHeadlessForVerify(const std::wstring& scenesDir, std::string& outReport);
    void Shutdown();

    void Resize(int width, int height);
    void RenderFrame(float dt, const AudioSnapshot& audio, const AppConfig& cfg, RuntimeStats& outStats);

    // Scene management
    int LoadAllScenes();
    void CheckHotReload(float dt);
    void ForceReloadAll();

    int GetSceneCount() const { return (int)scenes_.size(); }
    int GetActiveSceneIndex() const { return activeScene_; }
    const SceneGpu* GetScene(int index) const;

    void SwitchToScene(int index, float transitionSeconds);
    void NextScene(float transitionSeconds);
    void PrevScene(float transitionSeconds);
    void RandomScene(float transitionSeconds);

    void FlashHud(const std::string& message = "", float seconds = 3.2f);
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
    };

    struct alignas(16) HudCB {
        float uRect[4];     // x, y, w, h in NDC or pixels
        float uColor[4];    // r, g, b, alpha
    };

    struct PingPong {
        ComPtr<ID3D11Texture2D> tex[2];
        ComPtr<ID3D11RenderTargetView> rtv[2];
        ComPtr<ID3D11ShaderResourceView> srv[2];
        int current = 0;

        void Reset() {
            for (int i = 0; i < 2; ++i) {
                tex[i].Reset();
                rtv[i].Reset();
                srv[i].Reset();
            }
            current = 0;
        }
    };

    bool CreateDeviceAndSwapChain(HWND hwnd, int width, int height, bool headless);
    bool CreateCoreShadersAndResources();
    bool CreateBackBufferViews();
    bool CreateInternalTargets(int inW, int inH);
    void ClearPingPong(PingPong& pp);

    bool CompileShaderFromMemory(const char* source, const char* entry, const char* target, ComPtr<ID3DBlob>& outBlob, std::string& outErr);
    bool CompileSceneFile(SceneGpu& scene);
    void ParseSceneMetadata(const std::wstring& path, SceneMeta& meta);

    void UpdateAudioTexture(const AudioSnapshot& audio);
    void UpdateDynamicScale(float dt, const AppConfig& cfg);
    void RenderScenePass(SceneGpu& scene, PingPong& target, float dt, float sceneTime, const AudioSnapshot& audio);
    void RenderHud(const RuntimeStats& stats, const AppConfig& cfg, float alpha);
    void DrawHudTextToBuffer(const std::string& line1, const std::string& line2, float bass, float mid, float treb, float beat);

    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> ctx_;
    ComPtr<IDXGISwapChain1> swapChain_;
    ComPtr<ID3D11RenderTargetView> backBufferRtv_;

    ComPtr<ID3D11VertexShader> fullscreenVs_;
    ComPtr<ID3D11PixelShader> compositePs_;
    ComPtr<ID3D11PixelShader> hudPs_;

    ComPtr<ID3D11SamplerState> samplerClamp_;
    ComPtr<ID3D11SamplerState> samplerWrap_;
    ComPtr<ID3D11BlendState> alphaBlend_;

    ComPtr<ID3D11Buffer> frameCb_;
    ComPtr<ID3D11Buffer> compositeCb_;
    ComPtr<ID3D11Buffer> hudCb_;

    ComPtr<ID3D11Texture2D> audioTex_;
    ComPtr<ID3D11ShaderResourceView> audioSrv_;

    // Tiny CPU-rendered crisp HUD texture (512x64 RGBA8)
    static constexpr int kHudW = 512;
    static constexpr int kHudH = 56;
    ComPtr<ID3D11Texture2D> hudTex_;
    ComPtr<ID3D11ShaderResourceView> hudSrv_;
    std::vector<uint32_t> hudPixels_;

    PingPong slotA_;
    PingPong slotB_;

    std::wstring scenesDir_;
    std::vector<SceneGpu> scenes_;
    int activeScene_ = 0;
    int nextScene_ = -1;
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
    float frameIndex_ = 0.0f;
    float hotReloadTimer_ = 0.0f;

    // DRS / Telemetry smoothing
    float emaFrameMs_ = 16.6f;
    int drsSlowFrames_ = 0;
    int drsFastFrames_ = 0;
    float drsCooldown_ = 0.0f;

    // Auto-fading HUD state
    float hudTimer_ = 4.0f;
    std::string hudBanner_;
    std::string adapterName_ = "Direct3D 11 GPU";
    std::string lastShaderError_;
};

} // namespace flux

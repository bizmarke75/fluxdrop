#pragma once

#include "common.h"
#include <d3d11.h>
#include <wrl/client.h>

namespace flux {

using Microsoft::WRL::ComPtr;

struct CustomSpriteEntry {
    std::wstring path;
    std::string name;
};

class SpriteEngine {
public:
    SpriteEngine();
    ~SpriteEngine();

    bool Initialize(ID3D11Device* device, const std::wstring& spritesDir);
    void Shutdown();
    int ReloadCustomSprites();

    int GetStyleCount() const { return 6 + (int)customSprites_.size(); }
    std::string GetStyleName(int styleIndex) const;
    bool VerifyFirstCustomSprite();

    void TriggerBurst(int styleIndex, const AudioSnapshot& audio);
    void Update(float dt, const AudioSnapshot& audio, const AppConfig& cfg);
    void Render(ID3D11DeviceContext* ctx, ID3D11VertexShader* fullscreenVs,
                ID3D11SamplerState* linearClamp, int targetW, int targetH,
                const AudioSnapshot& audio, const AppConfig& cfg);

private:
    static constexpr int kMaxSprites = 10;

    struct ActiveSprite {
        bool alive = false;
        float x = 0.5f, y = 0.5f;
        float vx = 0.0f, vy = 0.0f;
        float size = 0.16f;
        float targetSize = 0.24f;
        float angle = 0.0f;
        float spin = 0.0f;
        float age = 0.0f;
        float life = 2.6f;
        float hue = 0.55f;
        int style = 0;
    };

    struct alignas(16) SpriteCB {
        float uRes[4];
        float uAudio[4];
        float uCountMode[4];
        float uPosSize[kMaxSprites][4];
        float uColorInfo[kMaxSprites][4];
        float uKindInfo[kMaxSprites][4];
    };

    bool EnsureCustomSpriteLoaded(int customIndex);
    void SpawnOne(int styleIndex, const AudioSnapshot& audio, bool centerBurst);

    ID3D11Device* device_ = nullptr;
    std::wstring spritesDir_;

    ComPtr<ID3D11PixelShader> spritePs_;
    ComPtr<ID3D11Buffer> spriteCb_;
    ComPtr<ID3D11BlendState> additiveBlend_;
    ComPtr<ID3D11ShaderResourceView> fallbackWhiteSrv_;

    // Lazy metadata list + only 1 active custom sprite texture in VRAM at a time!
    std::vector<CustomSpriteEntry> customSprites_;
    int loadedCustomIdx_ = -1;
    ComPtr<ID3D11Texture2D> loadedCustomTex_;
    ComPtr<ID3D11ShaderResourceView> loadedCustomSrv_;

    std::array<ActiveSprite, kMaxSprites> pool_{};
    float time_ = 0.0f;
    float spawnCooldown_ = 0.0f;
    float idleSpawnTimer_ = 0.0f;
};

} // namespace flux

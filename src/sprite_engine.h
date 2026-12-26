#pragma once

#include "common.h"
#include <d3d11.h>
#include <wrl/client.h>

namespace flux {

using Microsoft::WRL::ComPtr;

struct CustomSpriteTex {
    std::wstring path;
    std::string name;
    ComPtr<ID3D11Texture2D> tex;
    ComPtr<ID3D11ShaderResourceView> srv;
    int width = 0;
    int height = 0;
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

    // Trigger a manual MilkDrop 3 beat-burst sprite spawn (hotkey J or beat drop)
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
        int style = 0; // 0..5 procedural, 6+ custom PNG
    };

    struct alignas(16) SpriteCB {
        float uRes[4];           // w, h, aspect, time
        float uAudio[4];         // bass, mid, treb, beat
        float uCountMode[4];     // x=count, y=useCustomTex(0/1), z=intensity, w=0
        float uPosSize[kMaxSprites][4];  // x, y, size, angle
        float uColorInfo[kMaxSprites][4]; // r, g, b, alpha
        float uKindInfo[kMaxSprites][4];  // x=procKind(0..5), y=ageNorm, z=0, w=0
    };

    bool LoadImageWic(const std::wstring& path, CustomSpriteTex& outTex);
    void SpawnOne(int styleIndex, const AudioSnapshot& audio, bool centerBurst);

    ID3D11Device* device_ = nullptr;
    std::wstring spritesDir_;

    ComPtr<ID3D11PixelShader> spritePs_;
    ComPtr<ID3D11Buffer> spriteCb_;
    ComPtr<ID3D11BlendState> additiveBlend_;
    ComPtr<ID3D11ShaderResourceView> fallbackWhiteSrv_;

    std::vector<CustomSpriteTex> customSprites_;
    std::array<ActiveSprite, kMaxSprites> pool_{};
    float time_ = 0.0f;
    float spawnCooldown_ = 0.0f;
    float idleSpawnTimer_ = 0.0f;
};

} // namespace flux

#include "sprite_engine.h"

#include <d3dcompiler.h>
#include <wincodec.h>
#include <cstring>
#include <cstdlib>
#include <algorithm>

namespace flux {

namespace {

const char* kSpritePS = R"(
cbuffer cbSprite : register(b0) {
    float4 uRes;       // w, h, aspect, time
    float4 uAudio;     // bass, mid, treb, beat
    float4 uCountMode; // x=count, y=useCustomTex, z=intensity, w=0
    float4 uPosSize[10];
    float4 uColorInfo[10];
    float4 uKindInfo[10];
};

Texture2D tSpriteTex : register(t0);
SamplerState sLinear : register(s0);

struct PSIn {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

float2x2 rot2(float a) {
    float s = sin(a), c = cos(a);
    return float2x2(c, -s, s, c);
}

float sdHex(float2 p, float r) {
    const float3 k = float3(-0.866025404, 0.5, 0.577350269);
    p = abs(p);
    p -= 2.0 * min(dot(k.xy, p), 0.0) * k.xy;
    p -= float2(clamp(p.x, -k.z * r, k.z * r), r);
    return length(p) * sign(p.y);
}

float evalProceduralSprite(float2 lp, int kind, float ageNorm) {
    float r = length(lp);
    if (r > 1.25) return 0.0;

    if (kind == 0) {
        float ringR = 0.25 + ageNorm * 0.65;
        float d = abs(r - ringR);
        return smoothstep(0.055, 0.008, d) + exp(-d * 16.0) * 0.45;
    } else if (kind == 1) {
        float d = abs(sdHex(lp, 0.62));
        float d2 = abs(sdHex(lp, 0.36));
        return smoothstep(0.048, 0.008, d) + smoothstep(0.036, 0.006, d2) * 0.65 + exp(-d * 14.0) * 0.35;
    } else if (kind == 2) {
        float2 ap = abs(lp);
        float h = exp(-ap.y * 22.0) * exp(-ap.x * 2.5);
        float v = exp(-ap.x * 22.0) * exp(-ap.y * 2.5);
        return saturate((h + v) * 0.95 + exp(-r * 7.5) * 0.85);
    } else if (kind == 3) {
        float d = abs((abs(lp.x) + abs(lp.y)) - 0.72);
        float inner = abs((abs(lp.x) + abs(lp.y)) - 0.42);
        return smoothstep(0.05, 0.008, d) + smoothstep(0.038, 0.006, inner) * 0.6 + exp(-d * 14.0) * 0.3;
    } else if (kind == 4) {
        return smoothstep(0.75, 0.20, r) * 0.55 + smoothstep(0.08, 0.0, abs(r - 0.62)) * 0.45;
    } else {
        float ring = smoothstep(0.035, 0.006, abs(r - 0.58));
        float2 ap = abs(lp);
        float ticks = (smoothstep(0.025, 0.005, ap.x) * step(0.35, ap.y) * step(ap.y, 0.82))
                    + (smoothstep(0.025, 0.005, ap.y) * step(0.35, ap.x) * step(ap.x, 0.82));
        return saturate(ring + ticks * 0.9);
    }
}

float4 main(PSIn i) : SV_TARGET {
    int count = (int)(uCountMode.x + 0.5);
    if (count <= 0) discard;

    float aspect = uRes.z;
    bool useTex = (uCountMode.y > 0.5);
    float3 acc = 0.0;
    float maxA = 0.0;

    for (int k = 0; k < 10; ++k) {
        if (k >= count) break;
        float4 ps = uPosSize[k];
        float4 ci = uColorInfo[k];
        if (ci.a <= 0.005 || ps.z <= 0.002) continue;

        float2 d = i.uv - ps.xy;
        d.x *= aspect;
        if (dot(d, d) > ps.z * ps.z * 2.2) continue;

        float2 lp = mul(rot2(ps.w), d) / max(ps.z, 0.001);

        if (useTex) {
            float2 tuv = lp * 0.5 + 0.5;
            if (tuv.x >= 0.0 && tuv.x <= 1.0 && tuv.y >= 0.0 && tuv.y <= 1.0) {
                float4 texel = tSpriteTex.SampleLevel(sLinear, tuv, 0);
                // Soft edge mask so rectangular JPGs blend smoothly without harsh boxes
                float edgeVig = smoothstep(1.0, 0.72, max(abs(lp.x), abs(lp.y)));
                float a = texel.a * ci.a * edgeVig;
                float3 tinted = texel.rgb * lerp(float3(1.0, 1.0, 1.0), ci.rgb * 1.2, 0.22);
                acc += tinted * a;
                maxA = max(maxA, a);
            }
        } else {
            int kind = (int)(uKindInfo[k].x + 0.5);
            float ageNorm = uKindInfo[k].y;
            float mask = evalProceduralSprite(lp, kind, ageNorm);
            if (mask > 0.002) {
                float a = saturate(mask * ci.a);
                acc += ci.rgb * a;
                maxA = max(maxA, a);
            }
        }
    }

    if (maxA <= 0.002) discard;
    return float4(min(acc * uCountMode.z, 2.5), saturate(maxA));
}
)";

float Rand01() { return (float)(std::rand() % 10000) / 10000.0f; }

void HsvToRgb(float h, float s, float v, float& r, float& g, float& b) {
    h = std::fmod(std::fabs(h), 1.0f) * 6.0f;
    int i = (int)h;
    float f = h - (float)i;
    float p = v * (1.0f - s);
    float q = v * (1.0f - s * f);
    float t = v * (1.0f - s * (1.0f - f));
    switch (i % 6) {
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        default: r = v; g = p; b = q; break;
    }
}

// Safe WIC image decoder: assumes COM is already initialized on main thread, and caps size at 1024px for sprites!
bool DecodeWicImageToD3D(ID3D11Device* device, const std::wstring& path, UINT maxDim,
                         ComPtr<ID3D11Texture2D>& outTex, ComPtr<ID3D11ShaderResourceView>& outSrv) {
    if (!device) return false;

    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)))) {
        return false;
    }

    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                                  WICDecodeMetadataCacheOnDemand, &decoder))) {
        return false;
    }

    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, &frame))) return false;

    UINT w = 0, h = 0;
    if (FAILED(frame->GetSize(&w, &h)) || w == 0 || h == 0) return false;

    ComPtr<IWICBitmapSource> source = frame;

    // Downscale huge images cleanly on CPU via WIC scaler to keep Iris Xe VRAM tiny!
    if (w > maxDim || h > maxDim) {
        float scale = (float)maxDim / (float)(std::max)(w, h);
        UINT nw = (std::max)(1u, (UINT)(w * scale));
        UINT nh = (std::max)(1u, (UINT)(h * scale));
        ComPtr<IWICBitmapScaler> scaler;
        if (SUCCEEDED(factory->CreateBitmapScaler(&scaler)) &&
            SUCCEEDED(scaler->Initialize(frame.Get(), nw, nh, WICBitmapInterpolationModeFant))) {
            source = scaler;
            w = nw;
            h = nh;
        }
    }

    ComPtr<IWICFormatConverter> converter;
    if (FAILED(factory->CreateFormatConverter(&converter))) return false;
    if (FAILED(converter->Initialize(source.Get(), GUID_WICPixelFormat32bppRGBA,
                                     WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
        return false;
    }

    std::vector<uint8_t> pixels((size_t)w * (size_t)h * 4);
    if (FAILED(converter->CopyPixels(nullptr, w * 4, (UINT)pixels.size(), pixels.data()))) {
        return false;
    }

    D3D11_TEXTURE2D_DESC td{};
    td.Width = w; td.Height = h; td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA init{ pixels.data(), w * 4, 0 };

    ComPtr<ID3D11Texture2D> tex;
    ComPtr<ID3D11ShaderResourceView> srv;
    if (FAILED(device->CreateTexture2D(&td, &init, &tex))) return false;
    if (FAILED(device->CreateShaderResourceView(tex.Get(), nullptr, &srv))) return false;

    outTex = tex;
    outSrv = srv;
    return true;
}

} // namespace

SpriteEngine::SpriteEngine() = default;

SpriteEngine::~SpriteEngine() {
    Shutdown();
}

bool SpriteEngine::Initialize(ID3D11Device* device, const std::wstring& spritesDir) {
    device_ = device;
    spritesDir_ = spritesDir;
    if (!device_) return false;

    ComPtr<ID3DBlob> blob, errBlob;
    HRESULT hr = D3DCompile(kSpritePS, std::strlen(kSpritePS), "sprite_ps.hlsl", nullptr, nullptr,
                            "main", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &blob, &errBlob);
    if (FAILED(hr) || !blob) return false;
    if (FAILED(device_->CreatePixelShader(blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, &spritePs_))) return false;

    D3D11_BUFFER_DESC cbd{};
    cbd.ByteWidth = sizeof(SpriteCB);
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(device_->CreateBuffer(&cbd, nullptr, &spriteCb_))) return false;

    D3D11_BLEND_DESC bd{};
    bd.RenderTarget[0].BlendEnable = TRUE;
    bd.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
    bd.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
    bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
    bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(device_->CreateBlendState(&bd, &additiveBlend_))) return false;

    uint32_t whitePx = 0xFFFFFFFF;
    D3D11_TEXTURE2D_DESC td{};
    td.Width = 1; td.Height = 1; td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA init{ &whitePx, 4, 0 };
    ComPtr<ID3D11Texture2D> whiteTex;
    if (SUCCEEDED(device_->CreateTexture2D(&td, &init, &whiteTex))) {
        device_->CreateShaderResourceView(whiteTex.Get(), nullptr, &fallbackWhiteSrv_);
    }

    ReloadCustomSprites();
    return true;
}

void SpriteEngine::Shutdown() {
    loadedCustomSrv_.Reset();
    loadedCustomTex_.Reset();
    loadedCustomIdx_ = -1;
    customSprites_.clear();
    fallbackWhiteSrv_.Reset();
    additiveBlend_.Reset();
    spriteCb_.Reset();
    spritePs_.Reset();
    device_ = nullptr;
}

int SpriteEngine::ReloadCustomSprites() {
    loadedCustomSrv_.Reset();
    loadedCustomTex_.Reset();
    loadedCustomIdx_ = -1;
    customSprites_.clear();
    if (spritesDir_.empty()) return 0;

    // Instant filename-only scan (0 bytes VRAM until selected!) — includes .jfif too!
    static const wchar_t* kExts[] = { L"\\*.png", L"\\*.jpg", L"\\*.jpeg", L"\\*.jfif", L"\\*.bmp" };
    for (const wchar_t* pat : kExts) {
        WIN32_FIND_DATAW ffd{};
        HANDLE hFind = FindFirstFileW((spritesDir_ + pat).c_str(), &ffd);
        if (hFind == INVALID_HANDLE_VALUE) continue;
        do {
            if (!(ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                CustomSpriteEntry entry;
                entry.path = spritesDir_ + L"\\" + ffd.cFileName;
                entry.name = WideToUtf8(ffd.cFileName);
                size_t dot = entry.name.rfind('.');
                if (dot != std::string::npos) entry.name = entry.name.substr(0, dot);
                customSprites_.push_back(std::move(entry));
            }
        } while (FindNextFileW(hFind, &ffd));
        FindClose(hFind);
    }

    std::sort(customSprites_.begin(), customSprites_.end(),
              [](const CustomSpriteEntry& a, const CustomSpriteEntry& b) { return a.name < b.name; });
    return (int)customSprites_.size();
}

bool SpriteEngine::EnsureCustomSpriteLoaded(int customIndex) {
    if (customIndex < 0 || customIndex >= (int)customSprites_.size()) return false;
    if (loadedCustomIdx_ == customIndex && loadedCustomSrv_) return true;

    loadedCustomSrv_.Reset();
    loadedCustomTex_.Reset();
    loadedCustomIdx_ = -1;

    if (DecodeWicImageToD3D(device_, customSprites_[customIndex].path, 1024, loadedCustomTex_, loadedCustomSrv_)) {
        loadedCustomIdx_ = customIndex;
        return true;
    }
    return false;
}

bool SpriteEngine::VerifyFirstCustomSprite() {
    if (customSprites_.empty()) return true;
    return EnsureCustomSpriteLoaded(0);
}

std::string SpriteEngine::GetStyleName(int styleIndex) const {
    static const char* kProcNames[] = {
        "Beat Pulse Rings",
        "Cyber Hexagons",
        "Starburst Sparks",
        "Prism Diamonds",
        "Neon Bokeh Orbs",
        "Kinetic Crosshairs"
    };
    if (styleIndex >= 0 && styleIndex < 6) return kProcNames[styleIndex];
    int cIdx = styleIndex - 6;
    if (cIdx >= 0 && cIdx < (int)customSprites_.size()) {
        return "IMG: " + customSprites_[cIdx].name;
    }
    return kProcNames[0];
}

void SpriteEngine::SpawnOne(int styleIndex, const AudioSnapshot& audio, bool centerBurst) {
    int slot = 0;
    float maxAge = -1.0f;
    for (int i = 0; i < kMaxSprites; ++i) {
        if (!pool_[i].alive) { slot = i; break; }
        if (pool_[i].age > maxAge) { maxAge = pool_[i].age; slot = i; }
    }

    ActiveSprite& sp = pool_[slot];
    sp.alive = true;
    sp.age = 0.0f;
    sp.life = 2.0f + Rand01() * 2.2f;
    sp.style = styleIndex;

    if (centerBurst || styleIndex >= 6) {
        sp.x = 0.5f + (Rand01() - 0.5f) * 0.28f;
        sp.y = 0.5f + (Rand01() - 0.5f) * 0.22f;
    } else {
        sp.x = 0.16f + Rand01() * 0.68f;
        sp.y = 0.16f + Rand01() * 0.68f;
    }

    float ang = Rand01() * kTwoPi;
    float speed = 0.025f + Rand01() * 0.05f + audio.bass * 0.03f;
    sp.vx = std::cos(ang) * speed;
    sp.vy = std::sin(ang) * speed;
    sp.size = (styleIndex >= 6) ? (0.14f + audio.bass * 0.06f) : (0.08f + Rand01() * 0.10f + audio.bass * 0.06f);
    sp.targetSize = sp.size * (1.25f + audio.beat * 0.45f);
    sp.angle = Rand01() * kTwoPi;
    sp.spin = (Rand01() - 0.5f) * 1.4f;
    sp.hue = std::fmod(time_ * 0.06f + audio.centroid * 0.45f + Rand01() * 0.25f, 1.0f);
}

void SpriteEngine::TriggerBurst(int styleIndex, const AudioSnapshot& audio) {
    int count = (styleIndex >= 6) ? 1 : 3;
    for (int i = 0; i < count; ++i) SpawnOne(styleIndex, audio, true);
}

void SpriteEngine::Update(float dt, const AudioSnapshot& audio, const AppConfig& cfg) {
    time_ += dt;
    if (cfg.spriteMode == SpriteMode::Off) return;

    int style = std::clamp(cfg.spriteStyle, 0, (std::max)(0, GetStyleCount() - 1));
    spawnCooldown_ = (std::max)(0.0f, spawnCooldown_ - dt);
    idleSpawnTimer_ += dt;

    if (audio.beatTriggered && spawnCooldown_ <= 0.0f) {
        SpawnOne(style, audio, false);
        spawnCooldown_ = (style >= 6) ? 1.15f : 0.34f;
        idleSpawnTimer_ = 0.0f;
    } else if (idleSpawnTimer_ >= 1.65f) {
        SpawnOne(style, audio, false);
        idleSpawnTimer_ = 0.0f;
    }

    for (auto& sp : pool_) {
        if (!sp.alive) continue;
        sp.age += dt;
        if (sp.age >= sp.life) { sp.alive = false; continue; }
        sp.x += sp.vx * dt;
        sp.y += sp.vy * dt;
        sp.angle += sp.spin * dt * (0.6f + audio.mid * 0.9f);
        sp.size += (sp.targetSize - sp.size) * (1.0f - std::exp(-dt * 2.5f));
    }
}

void SpriteEngine::Render(ID3D11DeviceContext* ctx, ID3D11VertexShader* fullscreenVs,
                          ID3D11SamplerState* linearClamp, int targetW, int targetH,
                          const AudioSnapshot& audio, const AppConfig& cfg) {
    if (!ctx || !spritePs_ || !spriteCb_ || cfg.spriteMode == SpriteMode::Off) return;

    int style = std::clamp(cfg.spriteStyle, 0, (std::max)(0, GetStyleCount() - 1));
    bool useCustomTex = false;
    if (style >= 6) {
        useCustomTex = EnsureCustomSpriteLoaded(style - 6);
    }

    SpriteCB cb{};
    cb.uRes[0] = (float)targetW;
    cb.uRes[1] = (float)targetH;
    cb.uRes[2] = (float)targetW / (float)(std::max)(1, targetH);
    cb.uRes[3] = time_;

    cb.uAudio[0] = audio.bass;
    cb.uAudio[1] = audio.mid;
    cb.uAudio[2] = audio.treb;
    cb.uAudio[3] = audio.beat;

    int count = 0;
    for (const auto& sp : pool_) {
        if (!sp.alive || count >= kMaxSprites) continue;
        float tNorm = std::clamp(sp.age / sp.life, 0.0f, 1.0f);
        float env = std::sin(tNorm * kPi);
        float pulseSize = sp.size * (1.0f + audio.bass * 0.22f + audio.beat * 0.18f);

        cb.uPosSize[count][0] = sp.x;
        cb.uPosSize[count][1] = sp.y;
        cb.uPosSize[count][2] = pulseSize;
        cb.uPosSize[count][3] = sp.angle;

        float r = 1.0f, g = 1.0f, b = 1.0f;
        HsvToRgb(sp.hue, 0.78f, 1.0f, r, g, b);
        cb.uColorInfo[count][0] = r;
        cb.uColorInfo[count][1] = g;
        cb.uColorInfo[count][2] = b;
        float baseAlpha = (cfg.spriteMode == SpriteMode::FeedbackBurnIn) ? 0.55f : 0.85f;
        cb.uColorInfo[count][3] = env * baseAlpha;

        cb.uKindInfo[count][0] = (float)(style < 6 ? style : 0);
        cb.uKindInfo[count][1] = tNorm;
        ++count;
    }

    if (count == 0) return;

    cb.uCountMode[0] = (float)count;
    cb.uCountMode[1] = useCustomTex ? 1.0f : 0.0f;
    cb.uCountMode[2] = (cfg.spriteMode == SpriteMode::FeedbackBurnIn) ? 0.85f : 1.05f;

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx->Map(spriteCb_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, &cb, sizeof(SpriteCB));
        ctx->Unmap(spriteCb_.Get(), 0);
    }

    const float blendFactor[4] = { 0, 0, 0, 0 };
    ctx->OMSetBlendState(additiveBlend_.Get(), blendFactor, 0xFFFFFFFF);
    ctx->VSSetShader(fullscreenVs, nullptr, 0);
    ctx->PSSetShader(spritePs_.Get(), nullptr, 0);

    ID3D11Buffer* cbs[1] = { spriteCb_.Get() };
    ctx->PSSetConstantBuffers(0, 1, cbs);

    ID3D11ShaderResourceView* srv[1] = {
        (useCustomTex && loadedCustomSrv_) ? loadedCustomSrv_.Get() : fallbackWhiteSrv_.Get()
    };
    ctx->PSSetShaderResources(0, 1, srv);
    ctx->PSSetSamplers(0, 1, &linearClamp);
    ctx->Draw(3, 0);

    ctx->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
}

} // namespace flux

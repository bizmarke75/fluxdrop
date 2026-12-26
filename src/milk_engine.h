#pragma once

#include "common.h"
#include <unordered_map>
#include <memory>

namespace flux {

struct MilkExprNode;

struct MilkStatement {
    std::string targetVar;
    std::shared_ptr<MilkExprNode> expr;
};

struct MilkShape {
    bool enabled = false;
    int sides = 4;
    bool additive = false;
    bool thickOutline = false;
    float x = 0.5f;
    float y = 0.5f;
    float rad = 0.1f;
    float ang = 0.0f;
    float r = 1.0f, g = 0.0f, b = 0.0f, a = 1.0f;
    float r2 = 0.0f, g2 = 1.0f, b2 = 0.0f, a2 = 0.0f;
    std::vector<MilkStatement> perFrameStmts;
};

struct MilkCustomWave {
    bool enabled = false;
    bool spectrum = false;
    bool additive = false;
    float scaling = 1.0f;
    float r = 0.4f, g = 0.85f, b = 1.0f, a = 0.85f;
    std::vector<MilkStatement> perFrameStmts;
};

// GPU constant buffer (b1) passed to _milkdrop_core.hlsl
struct alignas(16) MilkGpuParams {
    float motion[4];        // x=zoom, y=rot, z=dx, w=dy
    float center[4];        // x=cx, y=cy, z=sx, w=sy
    float warp[4];          // x=warp, y=warpSpeed, z=warpScale, w=decay
    float echo[4];          // x=echoZoom, y=echoAlpha, z=echoOrient, w=gammaAdj
    float waveCol[4];       // r, g, b, a
    float waveCfg[4];       // x=waveMode, y=waveScale, z=waveX, w=waveY
    float flags[4];         // x=waveMystery, y=darkenCenter, z=solarize, w=invert
    float borderO[4];       // outer border r, g, b, size*alpha
    float borderI[4];       // inner border r, g, b, size*alpha
    float shapePos[4][4];   // [i]: x, y, rad, ang
    float shapeCol[4][4];   // [i]: r, g, b, a
    float shapeCol2[4][4];  // [i]: r2, g2, b2, sides
    float cWaveCol[4][4];   // [i]: r, g, b, a (enabled if a > 0.01)
    float cWaveCfg[4][4];   // [i]: spectrum(0/1), scaling, phaseOffset, yOffset
};

struct MilkPreset {
    std::wstring path;
    std::string filename;
    std::string name;
    FILETIME lastWriteTime = {};

    float fDecay = 0.945f;
    float fGammaAdj = 1.8f;
    float fVideoEchoZoom = 1.02f;
    float fVideoEchoAlpha = 0.0f;
    int nVideoEchoOrientation = 0;

    int nWaveMode = 0;
    float fWaveAlpha = 0.85f;
    float fWaveScale = 1.0f;
    float fWaveParam = 0.0f;
    float waveR = 0.5f, waveG = 0.8f, waveB = 1.0f;
    float waveX = 0.5f, waveY = 0.5f;

    float zoom = 1.0f;
    float rot = 0.0f;
    float cx = 0.5f, cy = 0.5f;
    float dx = 0.0f, dy = 0.0f;
    float sx = 1.0f, sy = 1.0f;
    float warp = 0.08f;
    float fWarpAnimSpeed = 1.0f;
    float fWarpScale = 1.33f;

    bool bDarkenCenter = false;
    bool bSolarize = false;
    bool bInvert = false;
    bool bBrighten = false;
    bool bDarken = false;
    bool hasCustomShaders = false; // True if preset contained DX9 warp_/comp_ HLSL

    float obSize = 0.01f, obR = 0.0f, obG = 0.0f, obB = 0.0f, obA = 0.0f;
    float ibSize = 0.01f, ibR = 0.25f, ibG = 0.25f, ibB = 0.25f, ibA = 0.0f;

    std::array<MilkShape, 4> shapes{};
    std::array<MilkCustomWave, 4> customWaves{};

    std::vector<MilkStatement> initStmts;
    std::vector<MilkStatement> perFrameStmts;

    std::unordered_map<std::string, float> vars;
    bool initialized = false;
};

class MilkEngine {
public:
    static bool LoadPresetFile(const std::wstring& path, MilkPreset& outPreset, std::string& outErr);
    // Loads MilkDrop 3 double-preset (.milk2) into Layer A + Layer B presets + blend mode
    static bool LoadMilk2File(const std::wstring& path, MilkPreset& outA, MilkPreset& outB,
                              BlendMode& outBlend, std::string& outErr);
    static void ResetPresetState(MilkPreset& preset);
    static void EvaluateFrame(MilkPreset& preset, float time, float fps, float frame,
                              float trailCalmness, const AudioSnapshot& audio, MilkGpuParams& outGpu);
};

} // namespace flux

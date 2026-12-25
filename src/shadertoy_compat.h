#pragma once

#include "common.h"

namespace flux {

class ShadertoyCompat {
public:
    // Reads a Shadertoy GLSL (.stoy / .glsl) file and transpiles it at load time
    // into native DirectX 11 HLSL (ps_5_0) that includes "_shadertoy.hlsli".
    static bool TranspileFileToHlsl(const std::wstring& path, std::string& outHlsl, SceneMeta& outMeta, std::string& outErr);
};

} // namespace flux

// FluxDrop Shadertoy Compatibility Layer (Zero runtime overhead - compiles directly to ps_5_0)
// Maps standard Shadertoy uniforms (iResolution, iTime, iChannel0 audio, iChannel1 feedback) to FluxDrop

#include "_common.hlsli"

typedef float2 vec2;
typedef float3 vec3;
typedef float4 vec4;
typedef int2 ivec2;
typedef int3 ivec3;
typedef int4 ivec4;
typedef float2x2 mat2;
typedef float3x3 mat3;
typedef float4x4 mat4;

#define iResolution float3(uRes.x, uRes.y, 1.0)
#define iTime uTime.x
#define iTimeDelta uTime.y
#define iFrame ((int)uTime.w)
#define iMouse float4(0.0, 0.0, 0.0, 0.0)
#define iChannel0 tAudio
#define iChannel1 tPrev
#define iAudio float4(uBands.x, uBands.y, uBands.z, uBeat.x)

// GLSL-compatible math helpers
float  fract(float x)  { return frac(x); }
float2 fract(float2 x) { return frac(x); }
float3 fract(float3 x) { return frac(x); }
float4 fract(float4 x) { return frac(x); }

float  mix(float a, float b, float t)    { return lerp(a, b, t); }
float2 mix(float2 a, float2 b, float t)  { return lerp(a, b, t); }
float3 mix(float3 a, float3 b, float t)  { return lerp(a, b, t); }
float4 mix(float4 a, float4 b, float t)  { return lerp(a, b, t); }
float2 mix(float2 a, float2 b, float2 t) { return lerp(a, b, t); }
float3 mix(float3 a, float3 b, float3 t) { return lerp(a, b, t); }
float4 mix(float4 a, float4 b, float4 t) { return lerp(a, b, t); }

float  mod(float x, float y)   { return x - y * floor(x / y); }
float2 mod(float2 x, float y)  { return x - y * floor(x / y); }
float2 mod(float2 x, float2 y) { return x - y * floor(x / y); }
float3 mod(float3 x, float y)  { return x - y * floor(x / y); }
float3 mod(float3 x, float3 y) { return x - y * floor(x / y); }

float  inversesqrt(float x)  { return rsqrt(x); }
float2 inversesqrt(float2 x) { return rsqrt(x); }
float3 inversesqrt(float3 x) { return rsqrt(x); }

float stAtan(float y, float x) { return atan2(y, x); }
float stAtan(float x)          { return atan(x); }

// Shadertoy iChannel0 (512x2 audio) & iChannel1 (feedback) samplers
float4 stSample(Texture2D tex, float2 uv) {
    return tex.SampleLevel(sLinearClamp, float2(saturate(uv.x), saturate(uv.y)), 0);
}

float4 stTexelFetch(Texture2D tex, int2 coord, int lod) {
    // Audio texture row 0 = spectrum (0..1), row 1 = waveform (-1..1 -> remapped 0..1 like Shadertoy!)
    float v = tex.Load(int3(clamp(coord.x, 0, 511), clamp(coord.y, 0, 1), lod)).r;
    if (coord.y == 1) v = v * 0.5 + 0.5;
    return float4(v, v, v, 1.0);
}

// Single-scalar vector constructors for GLSL compatibility
float2 _v2(float s) { return float2(s, s); }
float3 _v3(float s) { return float3(s, s, s); }
float4 _v4(float s) { return float4(s, s, s, s); }

// FluxDrop Shared HLSL Scene Header (Shader Model 5.0)
// Included automatically by scenes/*.hlsl

cbuffer cbFrame : register(b0) {
    float4 uRes;   // x=width, y=height, z=1/width, w=1/height
    float4 uTime;  // x=time, y=dt, z=beatTime (audio-warped clock), w=frameIndex
    float4 uBands; // x=bass, y=mid, z=treb, w=vol
    float4 uAtt;   // x=bass_att, y=mid_att, z=treb_att, w=vol_att
    float4 uBeat;  // x=beat (0..1 pulse), y=beatPhase (0..1), z=bpm, w=centroid (0..1)
    float4 uExtra; // x=sceneTime, y=seed, z=transitionAlpha, w=decay
};

Texture2D tPrev  : register(t0); // Previous frame 16-bit HDR feedback buffer
Texture2D tAudio : register(t1); // 512x2 R32_FLOAT (row 0 = log spectrum, row 1 = waveform)

SamplerState sLinearClamp : register(s0);
SamplerState sLinearWrap  : register(s1);

struct PSInput {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

static const float PI  = 3.14159265359;
static const float TAU = 6.28318530718;

// Audio sampling helpers
float spec(float x) {
    return tAudio.SampleLevel(sLinearClamp, float2(saturate(x), 0.25), 0).r;
}

float wave(float x) {
    return tAudio.SampleLevel(sLinearClamp, float2(saturate(x), 0.75), 0).r;
}

float specSmooth(float x) {
    float a = spec(x - 0.008);
    float b = spec(x);
    float c = spec(x + 0.008);
    return a * 0.25 + b * 0.5 + c * 0.25;
}

// Coordinate & transform helpers
float2 aspectUV(float2 uv) {
    float2 p = uv * 2.0 - 1.0;
    p.x *= uRes.x * uRes.w;
    return p;
}

float2 unaspectUV(float2 p) {
    p.x *= uRes.y * uRes.z;
    return p * 0.5 + 0.5;
}

float2x2 rot2(float a) {
    float s = sin(a), c = cos(a);
    return float2x2(c, -s, s, c);
}

// Color helpers
float3 palette(float t, float3 a, float3 b, float3 c, float3 d) {
    return saturate(a + b * cos(TAU * (c * t + d)));
}

float3 hsv2rgb(float3 c) {
    float3 p = abs(frac(c.xxx + float3(1.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0);
    return c.z * lerp(float3(1.0, 1.0, 1.0), saturate(p - 1.0), c.y);
}

// Fast procedural noise
float hash21(float2 p) {
    p = frac(p * float2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return frac(p.x * p.y);
}

float2 hash22(float2 p) {
    float3 p3 = frac(float3(p.xyx) * float3(0.1031, 0.1030, 0.0973));
    p3 += dot(p3, p3.yzx + 33.33);
    return frac((p3.xx + p3.yz) * p3.zy);
}

float noise2(float2 p) {
    float2 i = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + float2(1.0, 0.0));
    float c = hash21(i + float2(0.0, 1.0));
    float d = hash21(i + float2(1.0, 1.0));
    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

float fbm(float2 p) {
    float v = 0.0;
    float amp = 0.5;
    float2x2 m = float2x2(0.80, 0.60, -0.60, 0.80);
    for (int i = 0; i < 4; ++i) {
        v += amp * noise2(p);
        p = mul(m, p) * 2.03 + 13.7;
        amp *= 0.5;
    }
    return v;
}

// MilkDrop-style chromatic feedback tap
float3 samplePrevChromatic(float2 uv, float shift) {
    float2 dir = uv - 0.5;
    float r = tPrev.SampleLevel(sLinearClamp, uv + dir * shift, 0).r;
    float g = tPrev.SampleLevel(sLinearClamp, uv, 0).g;
    float b = tPrev.SampleLevel(sLinearClamp, uv - dir * shift, 0).b;
    return float3(r, g, b);
}

// Crisp anti-aliased line / glow helpers
float glowLine(float d, float width, float intensity) {
    return intensity * width / (abs(d) + width);
}

float sdHex(float2 p, float r) {
    const float3 k = float3(-0.866025404, 0.5, 0.577350269);
    p = abs(p);
    p -= 2.0 * min(dot(k.xy, p), 0.0) * k.xy;
    p -= float2(clamp(p.x, -k.z * r, k.z * r), r);
    return length(p) * sign(p.y);
}

float sdBox(float2 p, float2 b) {
    float2 d = abs(p) - b;
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
}

// @name Spiral Nebula
// @category FEEDBACK
// @accent Cosmic Galaxy Trails
// @decay 0.95

#include "_common.hlsli"

float4 main(PSInput i) : SV_TARGET {
    float2 p = aspectUV(i.uv);
    float r = length(p);
    float a = atan2(p.y, p.x);

    float t = uTime.x;
    float bt = uTime.z;
    float bass = uBands.x;
    float mid = uBands.y;
    float treb = uBands.z;
    float beat = uBeat.x;

    // Logarithmic spiral feedback rotation
    float spin = 0.018 + bass * 0.016 + beat * 0.022;
    float zoom = 0.976 - bass * 0.012;
    float2 wp = mul(rot2(spin / (0.45 + r)), p * zoom);
    float3 prev = samplePrevChromatic(unaspectUV(wp), 0.004 + treb * 0.005);
    float3 col = prev * 0.935;

    // 3-arm logarithmic spiral galaxy emitter
    float arms = 3.0;
    float spiral = sin(a * arms + log(r + 0.06) * 7.5 - bt * 2.2);
    float sBand = spec(saturate(r * 0.72));
    float armGlow = pow(saturate(spiral * 0.5 + 0.5), 6.0) * smoothstep(1.35, 0.05, r);

    float3 nebulaCol = palette(r * 0.85 - t * 0.06 + sBand * 0.3,
                               float3(0.45, 0.35, 0.65),
                               float3(0.50, 0.45, 0.45),
                               float3(1.0, 0.85, 1.0),
                               float3(0.55, 0.20, 0.80));

    col += armGlow * nebulaCol * (0.28 + sBand * 0.95 + bass * 0.4);

    // Orbiting star-burst knots along the arms
    for (int k = 0; k < 5; ++k) {
        float fk = (float)k;
        float ka = bt * (0.65 + fk * 0.14) + fk * 1.256;
        float kr = 0.18 + fk * 0.13 + spec(fk * 0.18 + 0.05) * 0.16;
        float2 starPos = float2(cos(ka), sin(ka)) * kr;
        float d = length(p - starPos);
        float3 sc = hsv2rgb(float3(frac(t * 0.07 + fk * 0.19), 0.75, 1.0));
        col += glowLine(d, 0.009 + beat * 0.006, 0.55 + treb * 0.7) * sc;
    }

    // Core singularity pulse
    col += glowLine(r, 0.02 + bass * 0.025, 0.5 + beat * 0.8) * float3(0.8, 0.92, 1.3);

    return float4(min(col, 4.0), 1.0);
}

// @name BeatDrop Fractal
// @category FEEDBACK
// @accent Audio-Orbiting Julia Trap
// @decay 0.88

#include "_common.hlsli"

float4 main(PSInput i) : SV_TARGET {
    float2 p = aspectUV(i.uv);
    float t = uTime.x;
    float bt = uTime.z;
    float bass = uBands.x;
    float mid = uBands.y;
    float treb = uBands.z;
    float beat = uBeat.x;

    // Feedback warp beneath the fractal for luminous liquid trails
    float2 fp = mul(rot2(0.008 * sin(t * 0.3)), p * (0.98 - bass * 0.01));
    float3 prev = samplePrevChromatic(unaspectUV(fp), 0.0035 + beat * 0.005);

    // Smoothly orbiting Julia seed pulsed by audio bands
    float zoom = 1.28 - 0.18 * sin(t * 0.23) - bass * 0.10;
    float2 z = mul(rot2(t * 0.12), p * zoom);
    float2 c = float2(
        -0.745 + 0.12 * cos(bt * 0.28) + bass * 0.045,
         0.186 + 0.11 * sin(bt * 0.23) - mid * 0.04
    );

    float minTrap = 1e6;
    float crossTrap = 1e6;
    float iterSmooth = 0.0;
    const int kMaxIter = 34;

    for (int k = 0; k < kMaxIter; ++k) {
        z = float2(z.x * z.x - z.y * z.y, 2.0 * z.x * z.y) + c;
        float r2 = dot(z, z);
        minTrap = min(minTrap, abs(length(z) - (0.6 + beat * 0.2)));
        crossTrap = min(crossTrap, min(abs(z.x), abs(z.y)));
        if (r2 > 16.0) {
            iterSmooth = (float)k - log2(log2(r2)) + 2.0;
            break;
        }
        iterSmooth = (float)k;
    }

    float normIter = iterSmooth / (float)kMaxIter;
    float s = spec(saturate(normIter * 0.9));

    float3 fCol = palette(normIter * 1.4 + t * 0.07 + s * 0.3,
                          float3(0.42, 0.38, 0.55),
                          float3(0.52, 0.48, 0.45),
                          float3(1.0, 1.0, 0.9),
                          float3(0.05, 0.30, 0.65));

    float trapGlow = exp(-minTrap * 9.0) * (0.65 + bass * 0.8 + beat * 0.7)
                   + exp(-crossTrap * 16.0) * (0.35 + treb * 0.9);

    float3 col = fCol * (pow(normIter, 1.4) * 0.85 + trapGlow * 0.95);
    col = max(col, prev * 0.82);

    return float4(min(col, 4.0), 1.0);
}

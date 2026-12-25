// @name Crimson Signal
// @category FEEDBACK
// @accent Dark OLED Ember & Obsidian
// @decay 0.93

#include "_common.hlsli"

float4 main(PSInput i) : SV_TARGET {
    float2 uv = i.uv;
    float2 p = aspectUV(uv);
    float r = length(p);
    float a = atan2(p.y, p.x);

    float t = uTime.x;
    float bt = uTime.z;
    float bass = uBands.x;
    float mid = uBands.y;
    float treb = uBands.z;
    float beat = uBeat.x;

    // Aggressive radial blast feedback with industrial glitch jitter on heavy hits
    float glitch = step(0.65, beat) * (hash21(float2(floor(p.y * 28.0), floor(t * 24.0))) - 0.5) * 0.025;
    float2 wp = mul(rot2(0.008 * sin(t * 0.6)), p * (0.962 - bass * 0.022 - beat * 0.018));
    wp.x += glitch;

    float3 prev = samplePrevChromatic(unaspectUV(wp), 0.006 + beat * 0.010);
    // Keep deep obsidian blacks for Samsung OLED/QLED contrast
    float3 col = max(prev * 0.905 - 0.004, 0.0);

    // Dual razor-sharp oscilloscope blades (Crimson + Molten Amber)
    float wv = wave(uv.x);
    float bladeTop = abs(p.y - (0.06 + abs(wv) * (0.35 + bass * 0.25)));
    float bladeBot = abs(p.y + (0.06 + abs(wv) * (0.35 + bass * 0.25)));

    float3 crimson = float3(1.35, 0.09, 0.16);
    float3 ember   = float3(1.45, 0.48, 0.06);
    float3 bone    = float3(1.10, 0.96, 0.90);

    col += glowLine(bladeTop, 0.005, 0.95 + bass * 0.8) * crimson;
    col += glowLine(bladeBot, 0.005, 0.85 + mid * 0.7) * ember;

    // Industrial diamond shockwave on beat
    float diamond = abs((abs(p.x) + abs(p.y)) - (0.35 + beat * 0.45 + bass * 0.15));
    col += glowLine(diamond, 0.005, 0.55 + beat * 1.45) * lerp(crimson, bone, beat * 0.6);

    // Subtle radial scan arcs driven by high-frequency spectrum
    float s = spec(abs(a) / PI * 0.9);
    float scanRing = abs(r - (0.58 + s * 0.22));
    float dash = smoothstep(0.2, 0.8, sin(a * 24.0 + bt * 1.5));
    col += glowLine(scanRing, 0.004, 0.4 + treb * 0.9) * dash * ember;

    col *= smoothstep(2.05, 0.3, r);
    return float4(min(col, 4.0), 1.0);
}

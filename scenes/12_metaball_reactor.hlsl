// @name Plasma Orbs
// @category 3D
// @accent Liquid Mercury Metaball Field
// @decay 0.70

#include "_common.hlsli"

float4 main(PSInput i) : SV_TARGET {
    float2 p = aspectUV(i.uv);
    float t = uTime.x;
    float bt = uTime.z;
    float bass = uBands.x;
    float mid = uBands.y;
    float treb = uBands.z;
    float beat = uBeat.x;

    // 7 audio-driven metaball blobs with analytic field gradient for fake 3D specular shading
    float field = 0.0;
    float2 grad = 0.0;
    float3 colorAccum = 0.0;

    for (int k = 0; k < 7; ++k) {
        float fk = (float)k;
        float sp = spec(0.05 + fk * 0.12);
        float ang = bt * (0.45 + fk * 0.09) + fk * 1.7;
        float rad = (0.35 + 0.25 * sin(t * (0.5 + fk * 0.13) + fk)) * (1.0 - beat * 0.18);
        float2 center = float2(cos(ang) * 1.25, sin(ang * 1.18)) * rad;
        float radius = 0.11 + sp * 0.11 + (k == 0 ? bass * 0.08 : 0.0);

        float2 d = p - center;
        float r2 = dot(d, d) + 0.008;
        float contrib = (radius * radius) / r2;
        field += contrib;
        grad -= (2.0 * radius * radius * d) / (r2 * r2);

        float3 orbCol = hsv2rgb(float3(frac(t * 0.04 + fk * 0.14 + uBeat.w * 0.2), 0.82, 1.0));
        colorAccum += orbCol * contrib;
    }

    colorAccum /= max(field, 0.001);

    // 3D liquid surface shading from analytic metaball potential
    float3 col = float3(0.006, 0.008, 0.016);
    float iso = 0.92;
    if (field > iso * 0.45) {
        float3 n = normalize(float3(grad * 0.28, 1.4));
        float3 light1 = normalize(float3(0.7, 0.8, 0.9));
        float3 light2 = normalize(float3(-0.8, -0.5, 0.6));
        float spec1 = pow(saturate(dot(n, normalize(light1 + float3(0,0,1)))), 28.0);
        float spec2 = pow(saturate(dot(n, normalize(light2 + float3(0,0,1)))), 18.0);
        float fresnel = pow(1.0 - saturate(n.z), 2.5);

        float mask = smoothstep(iso - 0.12, iso + 0.08, field);
        float rimGlow = exp(-abs(field - iso) * 5.0);

        float3 body = colorAccum * (0.35 + saturate(dot(n, light1)) * 0.7)
                    + fresnel * (colorAccum + 0.4) * (1.1 + beat * 0.8)
                    + spec1 * float3(1.3, 1.3, 1.4)
                    + spec2 * float3(0.4, 0.9, 1.4) * (0.5 + treb);

        col = lerp(col, body, mask);
        col += rimGlow * colorAccum * (0.45 + bass * 0.55);
    }

    // Soft electric aura in surrounding field
    col += colorAccum * saturate(field * 0.22) * (0.22 + mid * 0.35);

    float3 prev = tPrev.SampleLevel(sLinearClamp, i.uv, 0).rgb;
    col = max(col, prev * 0.65);

    return float4(min(col, 4.0), 1.0);
}

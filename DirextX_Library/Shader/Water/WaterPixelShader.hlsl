#include "../Helper/ShaderHelper.hlsli"
#include "../Shadow/ShadowSample.hlsli"
#include "WaterCommon.hlsli"

ScenePSOutput main(VSOutput input) : SV_TARGET
{
    // 地面の影の描画(SetGroundShadow)のとき。通常のシェーダーと同じく、先頭で返す
    if (IsGroundShadowInstance(input))
    {
        return GroundShadowOutput();
    }

    float3 worldPos = input.worldPosition.xyz;
    float3 V = normalize(cameraPos - worldPos);

    // ---- 法線 : 波の傾きを、ピクセルごとに計算し直す(頂点が少なくてもなめらか) ----
    float h;
    float2 grad;
    EvalWaves(worldPos.xz, h, grad);
    float3 N = normalize(float3(-grad.x, 1.0f, -grad.y));

    // 細かいさざ波 : 動くノイズの傾きを、法線に足す
    float2 rp = worldPos.xz * rippleScale;
    float t = waterTime * waveSpeed * 0.05f;
    float2 uv1 = rp + float2(t, t * 0.6f);
    float2 uv2 = rp * 1.7f + float2(-t * 0.8f, t);
    const float e = 0.15f;

    float n0 = FractalNoise(uv1) + FractalNoise(uv2);
    float nx = FractalNoise(uv1 + float2(e, 0.0f)) + FractalNoise(uv2 + float2(e, 0.0f));
    float nz = FractalNoise(uv1 + float2(0.0f, e)) + FractalNoise(uv2 + float2(0.0f, e));
    float2 ripple = float2(nx - n0, nz - n0) / e;
    N = normalize(N + float3(-ripple.x, 0.0f, -ripple.y) * rippleStrength);

    // ---- 色 ----
    float NdotV = saturate(dot(N, V));
    float fresnel = 0.02f + 0.98f * pow(1.0f - NdotV, fresnelPower); // 斜めから見るほど、反射が強い

    // 水の色 : 真上から見ると浅い色、斜めから見ると深い色。波の山は少し明るく
    float crest = saturate(h / max(waveHeight, 0.0001f) * 0.5f + 0.5f);
    float3 body = lerp(shallowColor, deepColor, saturate(1.0f - NdotV));
    body += shallowColor * crest * 0.25f;

    // 空の反射(空の色を、地平線に向かって明るくしただけのもの)
    float3 R = reflect(-V, N);
    float3 horizon = lerp(skyColor, float3(1.0f, 1.0f, 1.0f), 0.5f);
    float3 reflection = lerp(horizon, skyColor, saturate(R.y)) * reflectionStrength;

    // ---- ライト ----
    float shadowTerm = CalculateShadow(input.shadowPosition, 0.001f);

    float3 lit = float3(0.0f, 0.0f, 0.0f);
    float3 spec = float3(0.0f, 0.0f, 0.0f);
    uint count = min(lightCount, MAX_LIGHT_COUNT);

    [loop]
    for (uint i = 0; i < count; ++i)
    {
        float3 L;
        float3 lightCol = LightCalculation(lights[i], worldPos, L);

        float ndl = saturate(dot(N, L));
        float3 H = normalize(L + V);
        float s = pow(saturate(dot(N, H)), max(specularPower, 1.0f)) * ((ndl > 0.0f) ? 1.0f : 0.0f);

        // 影は、ディレクショナルライトにだけ掛ける(Grass と同じ)
        float k = (lights[i].lightType == LIGHT_TYPE_DIRECTIONAL) ? shadowTerm : 1.0f;
        lit += lightCol * ndl * k;
        spec += lightCol * s * k;
    }

    float3 lighting = ambientColor * ambientIntensity + lit;

    float3 color = body * lighting;
    color = lerp(color, reflection, saturate(fresnel));
    color += spec * waterSpecularStrength;

    // ---- 泡 : 波の山の先端に、ノイズで途切れさせて出す ----
    float foamNoise = FractalNoise(worldPos.xz * 0.05f + waterTime * 0.03f);
    float foam = saturate(smoothstep(1.0f - foamAmount, 1.0f, crest) * foamNoise * 1.5f) * step(0.0001f, foamAmount);
    color = lerp(color, lighting, foam);

    // 斜めから見るほど、泡があるほど、不透明に
    float alpha = saturate(lerp(opacity, 1.0f, fresnel) + foam);

    // ハイライトだけを光らせる(しきい値はブルームの側で掛かる)
    return MakeSceneOutput(float4(color, alpha), spec * waterSpecularStrength * enableBloom * bloomIntensity);
}

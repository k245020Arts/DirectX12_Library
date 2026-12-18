#include "../Helper/ShaderHelper.hlsli"
#include "../Shadow/ShadowSample.hlsli"
#include "WaterCommon.hlsli"
#include "WaterSplash.hlsli"

ScenePSOutput main(VSOutput input) : SV_TARGET
{
    if (IsGroundShadowInstance(input))
    {
        return GroundShadowOutput();
    }

    float3 worldPos = input.worldPosition.xyz;
    float3 view = normalize(cameraPos - worldPos);
    
    float3 mainColor = SampleMain(input.uv);
    
    //法線 : 波の傾きをピクセルごとに計算をし直す
    float height;
    float2 grad;
    EvalWaves(worldPos.xz, height, grad);
    // 水しぶき : 傾きを法線に足す(高さは頂点シェーダーで動かしてある)
    float splashH;
    float2 splashGrad;
    float splashFoamValue;
    EvalSplashes(worldPos.xz, waterTime, splashH, splashGrad, splashFoamValue);

    float3 normal = normalize(float3(-(grad.x + splashGrad.x), 1.0f, -(grad.y + splashGrad.y)));
    
    //法線の計算 : 細かいノイズの動きを法線に足す
    float2 rp = worldPos.xz * rippleScale;
    float t = waterTime * waveSpeed * 0.05f;
    float2 uv1 = rp + float2(t, t * 0.6f);
    float2 uv2 = rp * 1.7f + float2(-t * 0.8f, t);
    const float e = 0.15f;
    
    //ノイズの傾きを求める
    float n0 = FractalNoise(uv1) + FractalNoise(uv2);
    float nx = FractalNoise(uv1 + float2(e, 0.0f)) + FractalNoise(uv2 + float2(e, 0.0f));
    float nz = FractalNoise(uv1 + float2(0.0f, e)) + FractalNoise(uv2 + float2(0.0f,e));
    float2 ripple = float2(nx - n0, nz - n0) / e;
    
    normal = normalize(normal + float3(-ripple.x, 0.0f, -ripple.y) * rippleStrength);

    //色の決定
    float dotV = saturate(dot(normal, view));   
    float fresnel = 0.02f + 0.98f * pow(1.0f - dotV, fresnelPower); //斜めから見るほど反射が強い
    
    //水の色 : 真上から見ると浅い色、斜めから見ると深い色。
    float crest = saturate(height / max(waveHeight, 0.0001f) * 0.5f + 0.5f);
    float3 body = lerp(shallowColor, deepColor, saturate(1.0f - dotV));
    body += shallowColor * crest * 0.25f;
    
    //空の反射
    float3 ref = reflect(-view, normal);
    float3 horizon = lerp(skyColor, float3(1.0f, 1.0f, 1.0f), 0.5f);
    float3 reflection = lerp(horizon, skyColor, saturate(ref.y)) * reflectionStrength;
    
    //ライト
    float shadow = CalculateShadow(input.shadowPosition, 0.0001f);
    
    float3 lit = float3(0.0f, 0.0f, 0.0f);
    
    float3 speclar = float3(0.0f, 0.0f, 0.0f);
    uint count = min(lightCount, MAX_LIGHT_COUNT);
    
    [loop]
    for (uint i = 0; i < count; ++i)
    {
        float3 outLight;
        float3 lightCol = LightCalculation(lights[i], worldPos, outLight);

        float ndl = saturate(dot(normal, outLight));
        float3 halfVec = normalize(outLight + view);
        float s = pow(saturate(dot(normal, halfVec)), max(specularPower, 1.0f)) * ((ndl > 0.0f) ? 1.0f : 0.0f);

        // 影は、ディレクショナルライトにだけ掛ける
        float k = (lights[i].lightType == LIGHT_TYPE_DIRECTIONAL) ? shadow : 1.0f;
        lit += lightCol * ndl * k;
        speclar += lightCol * s * k;
    }
    
    float3 lighting = ambientColor * ambientIntensity + lit;
    
    float3 color = body * lighting * mainColor;
    color = lerp(color, reflection, saturate(fresnel));
    color += speclar * glintStrength;
    
    //泡、ノイズで再現
    float foamNoise = FractalNoise(worldPos.xz * 0.05f + waterTime * 0.03f);
    float foam = saturate(smoothstep(1.0f - foamAmount, 1.0f, crest) * foamNoise * 1.5f) * step(0.0001f, foamAmount);
    // 水しぶきの泡 : ノイズで、ふちを途切れさせる
    float splashNoise = FractalNoise(worldPos.xz * 0.1f);
    foam = saturate(foam + splashFoamValue * (0.5f + 0.5f * splashNoise));
    
    color = lerp(color, lighting, foam);

    // 斜めから見るほど、泡があるほど、不透明に
    float alpha = saturate(lerp(opacity, 1.0f, fresnel) + foam);

    // ハイライトだけを光らせる(しきい値はブルームの側で掛かる)
    return MakeSceneOutput(float4(color, alpha), speclar * glintStrength * enableBloom * bloomIntensity);
    
}
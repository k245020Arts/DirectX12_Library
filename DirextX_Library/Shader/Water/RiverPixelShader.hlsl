#include "../Helper/ShaderHelper.hlsli"
#include "../Shadow/ShadowSample.hlsli"
#include "RiverCommon.hlsli"
#include "WaterSplash.hlsli"

ScenePSOutput main(VSOutput input) : SV_TARGET
{
    // 地面の影の描画(SetGroundShadow)のとき。通常のシェーダーと同じく、先頭で返す
    if (IsGroundShadowInstance(input))
    {
        return GroundShadowOutput();
    }

    float3 worldPos = input.worldPosition.xyz;
    float3 view = normalize(cameraPos - worldPos);

    float3 mainColor = SampleMain(input.uv);
    
    //流れに沿った座標と、直角な座標
    float2 fd = FlowDirection();
    float2 fp = float2(-fd.y, fd.x);

    float along = dot(worldPos.xz, fd);
    float across = dot(worldPos.xz, fp);
    
    float h = input.normal.w;
    float3 waveN = normalize(input.normal.xyz);
    
    float splashH;
    float2 splashGrad;
    float splashFoamValue;
    EvalSplashes(worldPos.xz, riverTime,splashH, splashGrad, splashFoamValue);
    
    float3 N = normalize(waveN + float3(-splashGrad.x, 0.0f, -splashGrad.y) * waveN.y);
    
    const float epos = 2.0f;
    float r0 = RippleHeight(along, across);
    float rA = RippleHeight(along + epos, across);
    float rC = RippleHeight(along, across + epos);
    
    float2 g = float2(rA - r0, rC - r0) / (epos * rippleScale);
    float2 rippleGrad = fd * g.x + fp * g.y;
    N = normalize(N + float3(-rippleGrad.x, 0.0f, -rippleGrad.y) * rippleStrength);
    
    float bank = 1.0f;
    if(useBankUV > 0.5f)
    {
        bank = saturate(min(input.uv.x, 1.0f - input.uv.x) / max(bankWidth, 0.0001f));
    }

    float ndotV = saturate(dot(N, view));
    
    float fresnel = 0.02f + 0.98f * pow(1.0f - ndotV, fresnelPower);
    
    float depthT = saturate(1.0f - ndotV) * bank;
    
    float3 body = lerp(shallowColor, deepColor, depthT);
    
    float t = riverTime * flowSpeed;
    float caustic = FractalNoise(float2((along - t * 0.5f) / (streakStretch * 0.5f), across) * rippleScale * 2.5f);
    
    caustic = pow(saturate(caustic), 3.0f);
    
    body += shallowColor * caustic * 0.35f * ndotV * (1.5f - bank * 0.5f);
    
    //空の反射
    float3 ref = reflect(-view, N);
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

        float ndl = saturate(dot(N, outLight));
        float3 halfVec = normalize(outLight + view);
        float s = pow(saturate(dot(N, halfVec)), max(specularPower, 1.0f)) * ((ndl > 0.0f) ? 1.0f : 0.0f);

        // 影は、ディレクショナルライトにだけ掛ける
        float k = (lights[i].lightType == LIGHT_TYPE_DIRECTIONAL) ? shadow : 1.0f;
        lit += lightCol * ndl * k;
        speclar += lightCol * s * k;
    }
    
    float3 lighting = ambientColor * ambientIntensity + lit;
    
    float3 color = body * lighting;
    color = lerp(color, reflection, saturate(fresnel));
    color += speclar * glintStrength;
    
    //泡、ノイズで再現
    float streak = FractalNoise(float2((along - t * 0.8f) / (streakStretch * 3.0f) , across) * rippleScale * 1.3f);
    float th = lerp(0.9f, 0.55f, saturate(foamAmount));
    float foam = smoothstep(th, th + 0.1f, streak) * step(0.00001f, foamAmount);
    
    //波の山の先端も白く
    float crest = saturate(h / max(waveHeight, 0.00001f) * 0.5f + 0.5f);
    foam += smoothstep(0.85f, 1.0f, crest) * 0.3f * foamAmount;
    
    if(useBankUV > 0.5f)
    {
        float edge = 1.0f - bank;
        foam += edge * edge * (0.5f + 0.5f * streak);
    }
    
    float splashNoise = FractalNoise(worldPos.xz * 0.1f);
    foam += splashFoamValue * (0.5 + 0.5f * splashNoise);
    
    foam = saturate(foam);
    
    color = lerp(color, lighting, foam);
    // 斜めから見るほど、泡があるほど、不透明に
    float alpha = saturate(lerp(opacity, 1.0f, fresnel) + foam);

    // ハイライトだけを光らせる(しきい値はブルームの側で掛かる)
    return MakeSceneOutput(float4(color, alpha), speclar * glintStrength * enableBloom * bloomIntensity);
    
    
}

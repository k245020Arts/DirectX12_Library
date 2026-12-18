#include "../Helper/ShaderHelper.hlsli"
#include "../Light/Light.hlsli"
#include "../Shadow/ShadowSample.hlsli"

SamplerState shadowSampler : register(s1);

SamplerState normalSmp : register(s3); // ノーマルマップのサンプラー
Texture2D _normalTex : register(t2); // ノーマルマップのテクスチャ

ScenePSOutput BasicPS_FBX(VSOutput input) : SV_TARGET
{
    ScenePSOutput output;
    output.color = float4(0, 0, 0, 1);
    output.bloom = float4(0, 0, 0, 0);

    float3 mainColor = SampleMain(input.uv);
    
    output.color = float4(mainColor, 0.0f);
    output.bloom = float4(mainColor * enableBloom * bloomIntensity, 1.0f);
    
    return output;
}
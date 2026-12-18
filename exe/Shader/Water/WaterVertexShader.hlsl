#include "../Helper/ShaderHelper.hlsli"
#include "WaterCommon.hlsli"
#include "WaterSplash.hlsli"

VSOutput main(ModelVSInput input,uint instNo : SV_InstanceID)
{
    VSOutput output = (VSOutput) 0;
    
    //インスタングシング描画用設定
    float4x4 worldMatrix = ResolveWorld(input);
    uint shadowNo = ResolveShadowNo(input, instNo);
    
    float4 worldPos = mul(worldMatrix, float4(input.pos, 1.0f));
    
    float h;
    float2 grad;
    EvalWaves(worldPos.xz, h, grad);

    // 水しぶき(高さだけをここで動かす)
    float splashH;
    float2 splashGrad;
    float splashFoamValue;
    EvalSplashes(worldPos.xz, waterTime,splashH, splashGrad, splashFoamValue);
    h += splashH;
    grad += splashGrad;

    worldPos.y += h;
    
    float4 shadowPos = worldPos;
    if(shadowNo == 1)
    {
        shadowPos = mul(shadow, worldPos);
    }
    float4 viewPos = mul(View, shadowPos);
    output.svpos = mul(Proj, viewPos);
    output.uv = input.uv;
    float3 normal = normalize(float3(-grad.x, 1.0f, -grad.y));
    output.normal = float4(normal, 0.0f);
    output.instNo = shadowNo;
    output.shadowPosition = mul(lightViewProjection, worldPos);
    output.worldPosition = worldPos;
    
    return output;

}
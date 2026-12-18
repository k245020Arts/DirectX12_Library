#include "../Helper/ShaderHelper.hlsli"
#include "RiverCommon.hlsli"
#include "WaterSplash.hlsli"

VSOutput main(ModelVSInput input, uint instNo : SV_InstanceID)
{
    VSOutput output = (VSOutput) 0;
    
    //インスタングシング描画用設定
    float4x4 worldMatrix = ResolveWorld(input);
    uint shadowNo = ResolveShadowNo(input, instNo);
    
    float4 worldPos = mul(worldMatrix, float4(input.pos, 1.0f));
    float2 p0 = worldPos.xz;
    
    float3 waveOffset;
    float3 waveNormal;
    EvalGerstner(p0,waveOffset,waveNormal);
    
    //水しぶきの設定

    float splashHeight;
    float2 splashGrad;
    float splashFoamValue;
    EvalSplashes(p0, riverTime, splashHeight, splashGrad, splashFoamValue);
    
    worldPos.xyz += waveOffset;
    worldPos.y += splashHeight;
    
    float4 shadowPos = worldPos;
    if (shadowNo == 1)
    {
        shadowPos = mul(shadow, worldPos);
    }
    float4 viewPos = mul(View, shadowPos);
    output.svpos = mul(Proj, viewPos);
    output.uv = input.uv;
    float3 normal = float4(waveNormal,waveOffset.y); //wに波の高さを入れる(ピクセルシェーダーで、山の先端の泡に使う)
    output.normal = float4(normal, 0.0f);
    output.instNo = shadowNo;
    output.shadowPosition = mul(lightViewProjection, worldPos);
    output.worldPosition = worldPos;
    
    return output;

}

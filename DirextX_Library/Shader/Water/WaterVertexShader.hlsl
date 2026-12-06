#include "../Helper/ShaderHelper.hlsli"
#include "WaterCommon.hlsli"

// 水面の頂点シェーダー。平面のモデル(頂点が細かく分かれているほど、波がなめらかに見える)に使う
VSOutput main(ModelVSInput input, uint instNo : SV_InstanceID)
{
    VSOutput output = (VSOutput) 0;

    // インスタンシングのときは、インスタンスごとのワールド行列(そうでなければ b0 の World)
    float4x4 W = ResolveWorld(input);
    uint shadowNo = ResolveShadowNo(input, instNo);

    float4 worldPos = mul(W, float4(input.pos, 1.0f));

    // 波で、水面を上下させる
    float h;
    float2 grad;
    EvalWaves(worldPos.xz, h, grad);
    worldPos.y += h;

    float4 shadowPos = worldPos;
    if (shadowNo == 1)
    {
        shadowPos = mul(shadow, worldPos);
    }
    float4 viewPos = mul(View, shadowPos);

    output.svpos = mul(Proj, viewPos);
    output.color = input.color;
    output.uv = input.uv;
    output.normal = float4(normalize(float3(-grad.x, 1.0f, -grad.y)), 0.0f);
    output.instNo = shadowNo;
    output.shadowPosition = mul(lightViewProjection, worldPos);
    output.worldPosition = worldPos;

    return output;
}

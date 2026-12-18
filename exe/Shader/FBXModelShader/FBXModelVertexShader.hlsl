#include "../2DBaseShader/BasicShaderHeader.hlsli"

SamplerState heightSmp : register(s4); // ハイトマップサンプラー
Texture2D _heightTex : register(t3); // ハイトマップテクスチャ

#define BONE_MAX 1024

cbuffer BoneBuffer : register(b2)
{
    matrix bones[BONE_MAX];
};

VSOutput BasicVS_FBX(ModelVSInput input, uint instNo : SV_InstanceID)
{
    VSOutput output = (VSOutput) 0;
    
    // ハイトマップから高さをサンプリング (グレースケール想定)
    float height = _heightTex.SampleLevel(heightSmp, input.uv, 0).r;

    float displacement = (height - 0.5f) * heightStrength;

    float3 pos = input.pos.xyz;
    float3 heightEffect = lerp(float3(0, 0, 0), input.normal * displacement, enableHeight);
    pos += heightEffect;

    float4 localPos = float4(pos, 1.0f);
    float4 bonePos =
    mul(bones[input.boneno[0]], localPos) * input.weights[0] +
    mul(bones[input.boneno[1]], localPos) * input.weights[1] +
    mul(bones[input.boneno[2]], localPos) * input.weights[2] +
    mul(bones[input.boneno[3]], localPos) * input.weights[3];

    //ボーンを持たないメッシュ(ウェイト合計0)は頂点が消えるのでフォールバック
    float wsum = input.weights[0] + input.weights[1] + input.weights[2] + input.weights[3];

    //法線も同様に変換
    float3 skinNormal =
    mul((float3x3) bones[input.boneno[0]], input.normal) * input.weights[0] +
    mul((float3x3) bones[input.boneno[1]], input.normal) * input.weights[1] +
    mul((float3x3) bones[input.boneno[2]], input.normal) * input.weights[2] +
    mul((float3x3) bones[input.boneno[3]], input.normal) * input.weights[3];
    
    float3 skinTangent =
        mul((float3x3) bones[input.boneno[0]], input.tangent.xyz) * input.weights[0] +
        mul((float3x3) bones[input.boneno[1]], input.tangent.xyz) * input.weights[1] +
        mul((float3x3) bones[input.boneno[2]], input.tangent.xyz) * input.weights[2] +
        mul((float3x3) bones[input.boneno[3]], input.tangent.xyz) * input.weights[3];
    
    if (wsum < 0.001f)
    {
        bonePos = localPos;
        skinNormal = input.normal;
        skinTangent = input.tangent.xyz;
    }
        
    //float4 bonePos = float4(input.pos, 1.0f);
    
    // インスタンシングのときは、インスタンスごとのワールド行列と影フラグ(そうでなければ、b0 の World と SV_InstanceID)
    float4x4 W = ResolveWorld(input);
    uint shadowNo = ResolveShadowNo(input, instNo);

    float4 worldPos = mul(W, bonePos);
    float4 shadowPos = worldPos;
    if (shadowNo == 1)
    {
       shadowPos = mul(shadow, worldPos);
    }
    float4 viewPos = mul(View, shadowPos);
    float4 projPos = mul(Proj, viewPos);

    float4 normal = float4(input.normal.xyz,0.0);
    
    output.svpos = projPos;
    output.color = input.color;
    output.uv = input.uv;
    
    float3 n = normalize(mul((float4x3) W, skinNormal).xyz);
    output.normal = float4(n, 0.0f);
    output.instNo = shadowNo;
    float3 wTangent = normalize(mul((float3x3) W, skinTangent));
    output.worldTangent = float4(wTangent, 0.0f);
    
    // 従法線（Bitangent / Binormal）を外積で計算
    float3 wBinormal = cross(output.normal.xyz, wTangent.xyz) * input.tangent.w;
    output.worldBinormal = wBinormal;
    // ライトカメラから見た座標
    output.shadowPosition = mul(lightViewProjection, worldPos);
    output.worldPosition = worldPos;
    
    return output;
}
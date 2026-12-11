#include "../2DBaseShader/BasicShaderHeader.hlsli"
#include "BillboardCommon.hlsli"

VSOutput TexVsMain(VSInput input)
{
    VSOutput output = (VSOutput) 0; // アウトプット構造体を定義する

    // インスタンシングのときは、インスタンスごとのワールド行列と影フラグ(そうでなければ、b0 の World と SV_InstanceID)
    float4x4 W = ResolveWorld_NoModel(input);
    float3 worldPosition;
    
#if defined(BILLBOARD_Y) || defined(BILLBOARD_ALL)
    // userData : x = 画面内の回転 / yz = UV のずらし量(スプライトシート)
    float3 userData = ResolveUserData_NoModel(input);
    worldPosition = GetBillboardPosition(input.pos, W, userData.x);
#else
    worldPosition = mul(W, float4(input.pos, 1.0f)).xyz;
#endif

    float4 worldPos = float4(worldPosition, 1.0f);
    float4 viewPos = mul(View, worldPos); // ビュー座標に変換
    float4 projPos = mul(Proj, viewPos); // 投影変換

    output.svpos = projPos; // 投影変換された座標をピクセルシェーダーに渡す
    output.color = input.color; // 頂点色をそのままピクセルシェーダーに渡す
    
   // UVの値を書き換え
    // input.uv の 0.0～1.0 を、uvRectで指定した範囲に変換する(0.4～0.7の場合、0.4を0.0にして0.7を1.0にするようにする)
    //画像のUVを四角形ポリゴンのUVに対応させるため(画像のUV座標0.4を左上に出したい、だから四角形の左上である0.0に値を変える必要がある)
    output.uv.x = uvRect.x + input.uv.x * uvRect.z;
    output.uv.y = uvRect.y + input.uv.y * uvRect.w;

#ifdef INSTANCED
    output.color *= input.instColor;
#endif
#if defined(BILLBOARD_Y) || defined(BILLBOARD_ALL)
    output.uv += userData.yz;
#endif

    return output;
};
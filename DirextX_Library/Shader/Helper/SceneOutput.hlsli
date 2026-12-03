#ifndef SHADER_HELPER_SCENE_OUTPUT
#define SHADER_HELPER_SCENE_OUTPUT

#include "../2DBaseShader/BasicShaderHeader.hlsli"

// ============================================================================
//  3D形状・FBXModel の出力(ScenePSOutput = 通常の描画 + ブルーム)
// ============================================================================

// color を描画し、ブルームには何も書かない(後ろにある光るものを隠す。通常の 3D シェーダーと同じ)
ScenePSOutput MakeSceneOutput(float4 color)
{
    ScenePSOutput output;
    output.color = color;
    output.bloom = float4(0.0f, 0.0f, 0.0f, 0.0f);
    return output;
}

// color を描画し、bloom の色を光らせる(FBXModel の通常のシェーダーと同じ書き方)
ScenePSOutput MakeSceneOutput(float4 color, float3 bloom)
{
    ScenePSOutput output;
    output.color = color;
    output.bloom = float4(bloom, 1.0f);
    return output;
}

// 地面の影の描画(SetGroundShadow など。インスタンス番号が 1)かどうか。
// 通常のシェーダーは、このとき真っ黒を出す。カスタムシェーダーも、先頭でこれを判定して返すこと
bool IsGroundShadowInstance(VSOutput input)
{
    return input.instNo == 1;
}

ScenePSOutput GroundShadowOutput()
{
    return MakeSceneOutput(float4(0.0f, 0.0f, 0.0f, 1.0f));
}

#endif

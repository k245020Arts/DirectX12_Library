#ifndef SHADER_HELPER_MAIN_TEXTURE
#define SHADER_HELPER_MAIN_TEXTURE

#include "../2DBaseShader/BasicShaderHeader.hlsli"

Texture2D<float4> MainTex : register(t0);
SamplerState MainSampler : register(s0);

// メインテクスチャを、uv の位置で読む
float4 SampleMain(float2 uv)
{
    return MainTex.Sample(MainSampler, uv);
}

// 1テクセルの UV での大きさ(画像のサイズから求める)。アウトラインなど、ピクセル単位の処理に使う
float2 MainTexelSize()
{
    uint w, h;
    MainTex.GetDimensions(w, h);
    return 1.0f / float2(w, h);
}

#endif

#include "2DBaseShader/BasicShaderHeader.hlsli"
Texture2D MainTex : register(t0);
SamplerState MainSampler : register(s0);

cbuffer TTime : register(b8)
{
    float time;
    float speed;
};

float4 main(VSOutput output) : SV_TARGET
{
    float2 uv = output.uv + time * speed;
    
    float4 sampling = MainTex.Sample(MainSampler, uv);
    
	return sampling;
}
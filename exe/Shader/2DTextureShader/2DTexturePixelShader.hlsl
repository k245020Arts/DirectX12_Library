#include "../Helper/ShaderHelper.hlsli"

float4 TexPsMain(VSOutput input) : SV_TARGET
{
    float4 color = SampleMain(input.uv) * input.color;
    
    //‰æ‘œ‚Ì“§–¾‚È•”•ª‚Í•`‰æ‚µ‚È‚¢
    clip(color.a - 0.001f);
    return color;
}
#include "../Helper/ShaderHelper.hlsli"

float4 TexPsMain(VSOutput input) : SV_TARGET
{
    ScenePSOutput output;
    
    float4 color = SampleMain(input.uv) * input.color;
    
    //‰æ‘œ‚Ì“§–¾‚È•”•ª‚Í•`‰æ‚µ‚È‚¢
    clip(color.a - 0.001f);
    
    output.color = color;
    output.bloom = color * 1.0f * 1.0f;
    return color;
}
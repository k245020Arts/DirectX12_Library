#include "../Helper/ShaderHelper.hlsli"
#include "BillboardCommon.hlsli"

ScenePSOutput BillboardPsMain(VSOutput input)
{
    float4 color = SampleMain(input.uv) * input.color;

    // 画像の透明な部分は描画しない
    clip(color.a - 0.001f);

    if (billboardBlendType > 1.5f)
    {
        color.rgb = lerp(float3(1.0f, 1.0f, 1.0f), color.rgb, saturate(color.a));
    }
    else if (billboardBlendType > 0.5f)
    {
        color.rgb *= color.a;
    }

    // Bloom を使わないパイプラインでは、bloom は書き込まれない
    ScenePSOutput output;
    output.color = color;
    output.bloom = float4(color.rgb * billboardBloomIntensity, color.a);
    return output;
}

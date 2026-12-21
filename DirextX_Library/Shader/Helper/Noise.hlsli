#ifndef SHADER_HELPER_NOISE
#define SHADER_HELPER_NOISE

// ============================================================================
//  ノイズ(画像を使わず、計算だけで作る)
// ============================================================================

// 2D の座標から 0~1 の乱数
float Hash21(float2 p)
{
    p = frac(p * float2(123.34f, 456.21f));
    p += dot(p, p + 45.32f);
    return frac(p.x * p.y);
}

// なめらかに変化するノイズ。値は 0~1。p を大きくするほど、模様が細かくなる
float ValueNoise(float2 p)
{
    float2 i = floor(p);
    float2 f = frac(p);

    float a = Hash21(i);
    float b = Hash21(i + float2(1.0f, 0.0f));
    float c = Hash21(i + float2(0.0f, 1.0f));
    float d = Hash21(i + float2(1.0f, 1.0f));

    float2 u = f * f * (3.0f - 2.0f * f);
    return lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
}

// ValueNoise を、細かさを変えて4回重ねたもの。雲のような模様になる。値は 0~1
float FractalNoise(float2 p)
{
    float value = 0.0f;
    float amplitude = 0.5f;

    [unroll]
    for (int i = 0; i < 4; i++)
    {
        value += amplitude * ValueNoise(p);
        p *= 2.0f;
        amplitude *= 0.5f;
    }
    return value / 0.9375f; // 0.5 + 0.25 + 0.125 + 0.0625 で割って、0~1 にそろえる
}

// 半透明ディザ抜き用（網目が目立ちにくい均一な散らばり）
float InterleavedGradientNoise(float2 pixelPos)
{
    float3 magic = float3(0.06711056f, 0.00583715f, 52.9829189f);
    return frac(magic.z * frac(dot(pixelPos, magic.xy)));
}

#endif

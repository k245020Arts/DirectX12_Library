#ifndef SHADER_HELPER_COLOR_UTIL
#define SHADER_HELPER_COLOR_UTIL

// ============================================================================
//  色の加工
// ============================================================================

// 明るさ(人の目に合わせた重み付け)
float Luminance(float3 c)
{
    return dot(c, float3(0.2126f, 0.7152f, 0.0722f));
}

// グレースケール。amount が 0 で元の色、1 で完全な白黒
float3 Grayscale(float3 c, float amount)
{
    return lerp(c, Luminance(c).xxx, saturate(amount));
}

// RGB から HSV(色相 0~1、彩度 0~1、明度)へ
float3 RGBToHSV(float3 c)
{
    float4 K = float4(0.0f, -1.0f / 3.0f, 2.0f / 3.0f, -1.0f);
    float4 p = lerp(float4(c.bg, K.wz), float4(c.gb, K.xy), step(c.b, c.g));
    float4 q = lerp(float4(p.xyw, c.r), float4(c.r, p.yzx), step(p.x, c.r));
    float d = q.x - min(q.w, q.y);
    float e = 1.0e-10f;
    return float3(abs(q.z + (q.w - q.y) / (6.0f * d + e)), d / (q.x + e), q.x);
}

// HSV から RGB へ
float3 HSVToRGB(float3 c)
{
    float4 K = float4(1.0f, 2.0f / 3.0f, 1.0f / 3.0f, 3.0f);
    float3 p = abs(frac(c.xxx + K.xyz) * 6.0f - K.www);
    return c.z * lerp(K.xxx, saturate(p - K.xxx), c.y);
}

// 色相をずらす。shift は 0~1 で一周(1 で元に戻る)。灰色や白は、色相がないので変わらない
float3 HueShift(float3 c, float shift)
{
    float3 hsv = RGBToHSV(c);
    hsv.x = frac(hsv.x + shift);
    return HSVToRGB(hsv);
}

#endif

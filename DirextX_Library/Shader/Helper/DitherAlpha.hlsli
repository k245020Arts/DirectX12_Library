#ifndef SHADER_HELPER_DITHER
#define SHADER_HELPER_DITHER

void DitherPixelAlpha(float2 _posXY, float _alpha)
{
    // スクリーン座標から 4x4 のインデックスを算出
    int2 pixelPos = int2(_posXY) % 4;
    float threshold = InterleavedGradientNoise(_posXY);

    //完全不透明の時に穴が開かないようにする
    threshold *= 0.9999f;
    // 不透明度が閾値以下ならピクセルを破棄
    clip(_alpha - threshold);
}

#endif